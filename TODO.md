# TODO

- **Logging via syslog instead of files.** The fork hardcodes per-daemon log
  files (`/var/log/netatalk/<daemon>.log`) in a macro in
  `include/atalk/logger.h`. The Debian 2.2.5 package logged through syslog,
  which is preferred. Assess switching the default back to syslog; if done,
  drop `var/log/netatalk` from `debian/netatalk-classic.dirs` and remove
  `debian/netatalk-classic.logrotate`.

- **File logging stops working after login.** The afpd child drops to the
  logged-in user's uid, but `/var/log/netatalk/afpd.log` is root-owned 0644,
  so all log messages after login are silently lost (seen in strace: EACCES).
  Switching to syslog (see above) fixes this too.

- **GitHub Actions workflow.** Build the `.deb` in a `debian:trixie` container
  (install build-deps, `dpkg-buildpackage -us -uc -b`), upload it as an
  artifact, and attach it to a Release on tag pushes. Optionally a matrix of
  Debian/Ubuntu images. Best done after the syslog change.
- **Drop `-Wno-error` from `debian/rules`.** Fix the real gcc 14 warnings in
  the source (ignored `write`/`chdir`/`dup`/`fchdir` results in `ftw.c`,
  `unix.c`, `logger.c`; use-after-free warning at `ftw.c:315`).
- **Push the local commits** to `origin/netatalk-classic` (nothing pushed yet).
- **Optional:** a native systemd unit (only the SysV script is shipped now);
  the stale `test/` suite (references removed files, skipped in the build);
  a README note on the CUPS removal and the Debian packaging.
- **Remaining diffs vs. Debian's 2.2.5-2+deb9u1 patches** (assessed; the rest
  is already in this tree or DSI/TCP-only):
  - `libatalk/adouble/ad_open.c:1658`: `ad_metadataat()` has the misplaced
    parenthesis `(cwdfd = open(".", O_RDONLY) == -1)`, so `cwdfd` holds 0/1
    instead of the fd (Debian patch 020131008). Fix: `((cwdfd = open(...)) == -1)`.
  - `man/man8/psf.8.tmpl`: example printcap paths (`/var/spool/lpd`,
    `/var/log/lpd-errs`), Debian patch 202. Applies cleanly.
  - `config/AppleVolumes.default.tmpl`: drop the "looks empty in vi" comment
    (patch 101); optionally name the home volume "Home Directory" (patch 205).
  - `103_fix_typos` hunks for non-DSI files (acls.c, cmd_dbd*.c, dbif.c, ea*.c,
    unix.c, vfs.c, man pages); needs hand-porting.
  - `contrib/macusers/macusers.in`: `ps` truncates long user names; consider
    `ps -o user:32` or the uid lookup from Debian patch 114.
