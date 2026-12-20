# TODO

- **Check PAM handling:**
```
Dec 19 23:11:34 leela afpd: pam_wtmpdb(netatalk:session): update_logout: Updating logout time did not return SQLITE_DONE: 8
```

- **Negative file sizes on AFP 2.1 clients.** Macs with System 7.1 show small
  files as ~ -2GB, and copying a bunch of files over sometimes triggers a wrong
  error about not enough space on the volume. Copying the files in smaller
  batches works, so definitely not a file system space issue.

- **Logging via syslog instead of files.** The fork hardcodes per-daemon log
  files (`/var/log/netatalk/<daemon>.log`) in a macro in
  `include/atalk/logger.h`. The Debian 2.2.5 package logged through syslog,
  which is preferred. Assess switching the default back to syslog; if done,
  drop `var/log/netatalk` from `debian/netatalk-classic.dirs` and remove
  `debian/netatalk-classic.logrotate`.

- **File logging stops working after login.** The afpd child drops to the
  logged-in user's uid, but `/var/log/netatalk/afpd.log` is root-owned 0644,
  so all log messages after login are silently lost (seen in strace: EACCES).
  Switching to syslog (see above) fixes this too. Note: Netatalk 2.2.5's Deb
  package used syslog, we can use this for easier implementation.

- **GitHub Actions workflow.** Build the `.deb` in a `debian:trixie` container
  (install build-deps, `dpkg-buildpackage -us -uc -b`), upload it as an
  artifact, and attach it to a Release on tag pushes. Optionally a matrix of
  Debian/Ubuntu images. Best done after the syslog change.

- **BroadCast support (Mac "BroadCast" tool).** Implement sending/receiving
  BroadCast messages in netatalk-classic, as already done for the AS/400
  AppleTalk suite. Reuse the protocol work there: `../as400-stuff/netatalk/atlk400/`
  (`atlkbcrx.c` receiver, `atlkbctx.c` sender, `atlkbctxicons.txt`, `API.md`)
  and the design notes in `../as400-stuff/netatalk/design-documents/`.
  Decided: one NBP entity per user (a Mac was one BroadCast instance, not
  multi-user). Deliver to that user's terminal; if logged in several times,
  pick the least idle tty (tty atime / utmp). Needs investigation: the
  `write` command is gone from Debian trixie and `wall` may no longer work.
  Finding on leela (trixie): `/usr/bin/wall` exists (bsdutils) but is not
  setgid tty, `write` and `mesg` are absent. So the receiver likely has to
  run as root and write to `/dev/pts/N` itself (honouring the user's mesg
  setting), with logind/utmp used to find the sessions. Still open: sender
  command; users appearing/disappearing as they log in and out.

- **ADSP in libatalk.** Netatalk has no ADSP implementation (`libatalk` has
  only asp, atp, nbp, netddp over the kernel's DDP sockets). Port the one from
  the AS/400 suite (`../as400-stuff/netatalk/atlk400/atlkadsp.c`,
  `atlkadspe.c`; design in `../as400-stuff/netatalk/design-documents/`) into
  `libatalk/adsp` as a user-space library. It is the prerequisite for
  `atinetd` (see above) and usable by other ADSP services. Open: the AS/400
  code is OS/400-specific in places (IPC to the stack, ILE C dialect) and has
  to be separated from the protocol logic; check licensing of reuse between
  the two projects.

- **AppleTalk "inetd".** A daemon that listens on AppleTalk (ADSP + NBP
  registration) and starts programs on connect, configured by an
  `inetd.conf`-like file. Use case: telnet over AppleTalk from the Mac's
  modular MacTerminal and the Helios Terminal (Helios EtherShare).
  Decided: ADSP (to be confirmed with a trace), the connection is the
  program's stdin/stdout as with inetd, and no access control of its own
  (like inetd; AppleTalk isn't routed on the Internet -- accepted low risk).
  The NBP `name:type@zone` to register is given per service line in the
  configuration file. Name decided: `atinetd` (atalkd is
  already the stack/router), config e.g. `/etc/netatalk/atinetd.conf`.
  Idea for the shell case: just a line running `in.telnetd`, as in
  `/etc/inetd.conf`. To check: telnetd in inetd mode expects a TCP socket on
  stdin (getpeername, peer address) and may refuse an AppleTalk-fed
  socketpair/pipe; fallbacks are a small shim that allocates a pty and runs
  `login`, or telnetd options that skip the peer lookup. Also check whether
  MacTerminal/Helios speak telnet option negotiation over ADSP at all.
  Note: `mesg` is gone from trixie too (reason not yet looked into).

- **Optional:** a native systemd unit (only the SysV script is shipped now);
  the stale `test/` suite (references removed files, skipped in the build);
  a README note on the CUPS removal and the Debian packaging.
