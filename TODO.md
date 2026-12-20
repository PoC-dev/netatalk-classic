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
- **Push the local commits** to `origin/netatalk-classic` (nothing pushed yet).

- **Optional:** a native systemd unit (only the SysV script is shipped now);
  the stale `test/` suite (references removed files, skipped in the build);
  a README note on the CUPS removal and the Debian packaging.

- **Check PAM handling:**
```
Dec 19 23:11:34 leela afpd: pam_wtmpdb(netatalk:session): update_logout: Updating logout time did not return SQLITE_DONE: 8
```
