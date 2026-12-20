# FAQ

## Files show negative sizes (about -2 GB) on System 7 / AFP 2.x clients

**Symptom.** In the Finder's list view, small files show sizes like `-2.096.608`
(a 17-byte file) or `-2.043.360` (a 1681-byte file) instead of a few KB.

**Cause.** The client picks an allocation block size from the volume size:
at most 65535 blocks, block size rounded up to a multiple of 512 bytes. When
that block size reaches 32768 (`0x8000`, the sign bit of a 16-bit number), its
arithmetic goes negative. The last total that works is 63 * 512 * 65535 =
2,113,896,960 bytes (2015.97 MB). We found this by bisecting `volsizelimit:`
on System 7.1: 2015 MB works, 2016 MB shows negative sizes. Older afpd
reported 2 GB (`0x7fffffff`) as both free and total space to AFP clients
before 2.2, which is above the limit. The server itself sends the correct file
lengths; the afpd log shows them (`Data fork len: 17 (sent 0x00000011)`). The
wrong numbers fit `size * 32 - 2097152`: 32 is the 32 KB block size in KB.

**Fix.** afpd in this fork caps the reported volume size for AFP before 2.2 at
2,113,896,960 bytes, so nothing needs configuring. With an older build, add
`volsizelimit:` (in MB, 2015 or less) to the volume line in `AppleVolumes.default`
or `AppleVolumes.system`:

    /home/shared "Shared" volsizelimit:2000

A limit does not restrict what can be stored; it only changes the free/total
numbers the client sees. Reconnect the client afterwards.

## Copying many files fails with "not enough space" on the volume

Probably related: such a client is told the volume has about 2 GB free, so a
batch of more than that looks too big. Copying in smaller batches works. Not
verified separately yet.

## Where do the daemons log?

To syslog, facility `daemon`, tagged with the program name and PID (for
example `grep afpd /var/log/syslog`, or `journalctl -t afpd` with systemd). To
write a file instead, give the server line in `afpd.conf` the option
`-setuplog "default log_info /path/to/file"`. A log type logs to either syslog
or a file, not both; use the `default` type.

## How do I get debug output from afpd?

Add `-setuplog "default log_debug"` to the server line in `afpd.conf` (syslog)
and restart. Debug lines from the session process after login are logged too.
For a foreground run: use `/dev/tty` as the file, stop the service, and start
`afpd -d`. `-setuplog` is read only from `afpd.conf`, not from the command
line. Remove the option again afterwards, because `log_debug` is very chatty.

## Logging in from a System 7 Mac says "an AppleTalk system error occurred"

Fixed in this fork (afpd answered every command after login with an error;
the missing case was restored in `etc/afpd/auth.c`). If you see it with an
older build, upgrade.

## What does the modification time of an `.AppleDouble/<file>` mean?

It means "the header or the resource fork of this file was last written". It
is not copied from the data file, and afpd does not read it: the dates the Mac
sees are stored inside the header. Any header write moves it, including a
rename, a Finder-info change, and the CNID the server stores in the header
the first time a client looks at a new file. So a copy's sidecar is always
newer than the copy's data file after the first browse.

Resource-fork-only files (applications) have an empty data file; editing their
resources changes only the sidecar, so a host-side backup must look at the
sidecar's mtime as well as the data file's (or use ctime). We tried matching
the sidecar's time to the data file's on copy; it did not last and was
reverted.
