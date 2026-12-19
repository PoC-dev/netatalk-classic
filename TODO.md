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
