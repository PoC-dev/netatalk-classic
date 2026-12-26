# Netatalk-classic

Netatalk-classic is an implementation of the AppleTalk Protocol Suite for Linux
and NetBSD.

It started as a fork from Netatalk 2.2.6, was maintained by Christopher Kobayashi <software+github@disavowed.jp>, and was stripped from most TCP/IP based code. This release is found here: https://github.com/rdmark/netatalk-classic. It was set to read-only in 2025.

Patrik Schindler <poc@pocnet.net> took over in December 2026 with the initial goal, and licensing unchanged.

> **Note:** NetBSD testing hasn't been done since the takeover.

## Why?

Netatalk-2.2.6 had TCP/IP support roughly welded in, creating an unreasonable amount of code complexity and the associated code maintenance nightmare thereby.

Netatalk-classic is an attempt at creating a codebase that effectively and securely fulfills a single purpose: file/printer sharing with classic Macintoshes (Macinti? I'm unsure about the plural here.) — with only AppleTalk as protocol. TCP/IP based AFP transport has been ripped out, as well as CUPS — being an annoying dependency.

> **Note:** This is **not** the official Netatalk with TCP/IP support as found on Github: https://github.com/Netatalk/netatalk

## How?

### Manual compile

- Execute `./bootstrap` in the top directory. You'll need automake, autoconf, and libtool (at least) on top of a working toolchain.
- `./configure [options]`. NetBSD users will probably want `--prefix=/usr/pkg`.
- `make; make install`.
- For now, use whichever init files your distribution uses for netatalk-2.2.x. In the future, working systemd unit files will be installed if the build framework detects `/usr/lib/systemd/system`.

### Debian package

For convenience, the needed plumbing to generate a monolithic *netatalk-classic* Debian package is provided, including the SysV-init script, and accompanying defaults-file.

#### Replacing Debian's netatalk packages

Netatalk-classic cannot coexist with Debian's netatalk packages (`netatalk`, `netatalk-tools`, `libatalk`, `atalkd`, `papd`, `timelord`, `a2boot`, `macipgw`): they install the same daemons, init script, PAM file, configuration files and man pages. The Debian package declares a conflict with all of them, and there is no automatic upgrade path. Switching is a manual job:

1. Save the old configuration, e. g. `cp -a /etc/netatalk ~/netatalk-config-backup`. Debian's Netatalk 2.x packages also kept daemon switches in `/etc/default/netatalk`; save that too if present.
2. Purge the Debian packages: `apt purge netatalk netatalk-tools libatalk atalkd papd timelord a2boot macipgw` (leave out those not installed).
3. Install netatalk-classic: `apt install ./netatalk-classic_<version>_<arch>.deb`.
4. Redo the configuration by hand from the saved files. Netatalk 3.x and 4.x keep afpd's settings in `afp.conf`; netatalk-classic uses `afpd.conf` and `AppleVolumes.default` like Netatalk 2.x, so these cannot be copied over. `atalkd.conf` and `papd.conf` mostly carry over, but check them against the man pages. Which daemons start, and with which options, is set in `/etc/default/netatalk`.
5. Restart: `service netatalk restart`.

## Logging and debugging

The daemons log to syslog (facility `daemon`, tagged with the program name and PID) at level `log_info`. This is the stock Netatalk 2.2.x behaviour and what the Debian package uses. Look at it with `journalctl -t afpd` or in `/var/log/syslog`, depending on your init system.

Every log type (such as `default` or `afpd`) logs to either syslog or a file, never both. Use the `default` type when you configure a file; a file set for another type while `default` is on syslog is ignored.

To debug afpd, give it a more verbose level and run it in the foreground:

1. Stop the service (`service netatalk stop`).
2. In `/etc/netatalk/afpd.conf`, add `-setuplog "default log_debug /dev/tty"` to the line of the server you test. (`-setuplog` is only read from `afpd.conf`, not from the command line.)  Levels, from quiet to chatty: `log_severe`, `log_error`, `log_warning`, `log_note`, `log_info`, `log_debug`, `log_debug6` ... `log_debug9`, `log_maxdebug`.
3. Run `afpd -d` in a terminal. `-d` keeps afpd from detaching; messages of the session processes, including those after login, appear on the terminal.
4. Remove the `-setuplog` option again afterwards.

If you need a persistent debug log instead, use a file: `-setuplog "default log_debug /var/log/afpd-debug.log"`. The file is created owned by root and is not rotated automatically (use logrotate's `copytruncate`). A file avoids the rate limits of journald and rsyslog, which can silently drop debug-level floods.

## Running the tests

`make check` tests afpd's AFP commands against Apple's specification, sends damaged requests, and tries out `ad`, `dbd`, `cnid_metad` and `megatron`. It needs no Mac, no root and no running daemons; everything happens in temporary directories. Without `fakeroot` and `setfattr` (Debian package `attr`), some tests are skipped. The Debian package build runs the tests, too.

To find memory errors, build in a separate copy of the source with gcc's checkers:

```
export ASAN_OPTIONS=detect_leaks=0:verify_asan_link_order=0
./bootstrap && ./configure CFLAGS="-g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer"
make && make check
```

Results are in `test/*.log`. To run some of the AFP tests only, give a part of the name: `cd test; ./test_afp catsearch`. `AFPTEST_SEED` and `AFPTEST_ROUNDS` change the damaged requests of the tests `garbage` and `damaged`.

---

poc@pocnet.net, 2026-12-26
