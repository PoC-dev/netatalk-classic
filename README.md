# Current release: netatalk-classic-20200923

netatalk-classic is an implementation of the AppleTalk Protocol Suite for Linux
and NetBSD.

netatalk-classic was forked from the last release of Netatalk that supported
AppleTalk (2.2.6).

netatalk-classic is maintained by Christopher Kobayashi <software+github@disavowed.jp>

## Why?

The Netatalk-3.x branch doesn't support classic Macintosh networking.  Netatalk-2.2.6 had TCP/IP support roughly welded in, creating an unreasonable amount of code complexity and the associated code maintenance nightmare thereby.

netatalk-classic is an attempt at creating a codebase that effectively and securely fulfils a single purpose: file/printer sharing with classic Macintoshes (Macinti?  I'm unsure about the plural here)

## How?

* Execute ./bootstrap in the top directory.  You'll need automake, autoconf, and libtool (at least) on top of a working toolchain.

* ./configure [options].  NetBSD users will probably want "--prefix=/usr/pkg".

* make; make install.

* For now, use whichever init files your distribution uses for netatalk-2.2.x.  In the near future, working systemd unit files will be installed if the build framework detects /usr/lib/systemd/system

## Replacing Debian's netatalk packages

netatalk-classic cannot coexist with Debian's netatalk packages (`netatalk`, `netatalk-tools`, `libatalk`, `atalkd`, `papd`, `timelord`, `a2boot`, `macipgw`): they install the same daemons, init script, PAM file, configuration files and man pages.  The Debian package declares a conflict with all of them, and there is no automatic upgrade path.  Switching is a manual job:

1. Save the old configuration, e.g. `cp -a /etc/netatalk ~/netatalk-config-backup`.  Debian's Netatalk 2.x packages also kept daemon switches in `/etc/default/netatalk`; save that too if present.
2. Purge the Debian packages: `apt purge netatalk netatalk-tools libatalk atalkd papd timelord a2boot macipgw` (leave out those not installed).
3. Install netatalk-classic: `apt install ./netatalk-classic_<version>_<arch>.deb`.
4. Redo the configuration by hand from the saved files.  Netatalk 3.x and 4.x keep afpd's settings in `afp.conf`; netatalk-classic uses `afpd.conf` and `AppleVolumes.default` like Netatalk 2.x, so these cannot be copied over.  `atalkd.conf` and `papd.conf` mostly carry over, but check them against the man pages.  Which daemons start, and with which options, is set in `/etc/default/netatalk`.
5. Restart: `service netatalk restart`.

## Logging and debugging

The daemons log to syslog (facility `daemon`, tagged with the program name and PID) at level `log_info`.  This is the stock Netatalk 2.2.x behaviour and what the Debian package uses.  Look at it with `journalctl -t afpd` or in `/var/log/syslog`.

Every log type (such as `default` or `afpd`) logs to either syslog or a file, never both.  Use the `default` type when you configure a file; a file set for another type while `default` is on syslog is ignored.

To debug afpd, give it a more verbose level and run it in the foreground:

1. Stop the service (`service netatalk stop`).
2. In `/etc/netatalk/afpd.conf`, add `-setuplog "default log_debug /dev/tty"` to the line of the server you test.  (`-setuplog` is only read from `afpd.conf`, not from the command line.)  Levels, from quiet to chatty: `log_severe`, `log_error`, `log_warning`, `log_note`, `log_info`, `log_debug`, `log_debug6` ... `log_debug9`, `log_maxdebug`.
3. Run `afpd -d` in a terminal.  `-d` keeps afpd from detaching; messages of the session processes, including those after login, appear on the terminal.
4. Remove the `-setuplog` option again afterwards.

If you need a persistent debug log instead, use a file: `-setuplog "default log_debug /var/log/afpd-debug.log"`.  The file is created owned by root and is not rotated automatically (use logrotate's `copytruncate`).  A file avoids the rate limits of journald and rsyslog, which can silently drop debug-level floods.

## News for 20200923:

* Ubuntu ships an older version of gcc that is much more paranoid than the version shipped with NetBSD and ArchLinux, so it flagged many cases of system call return values being ignored.  That might not be a problem for chown() and chdir(), but we definitely want to know when seteuid() and siblings are having problems.  Warnings are now logged when system calls fail.

* The logging routine now adds a local timestamp and respects the loglevel setting.

## News for 20200921:

* Support for obsolete platforms and non-AppleTalk functions were removed to keep the codebase manageable (and reduce the potential attack surface).  If you need to serve AppleTalk on TRU64, Solaris, Irix, and so forth, please use Netatalk 2.2.6.  If you need TCP/IP support, please use Netatalk 3.x.

* Many superfluous functions have been removed.  These include authentication modules that are not supported by AppleTalk Client 3.7.4 and earlier, filesystem quota support, and so forth.

* Daemons log unilaterally to /var/log/netatalk/${DAEMON}.log, and ignore loglevel.  Loglevels will be restored when I consider this codebase to be bulletproof.

* Obsolete CNID database backends have been disabled.  DBD and "last" are the only backends supported.

* All compiler warnings have been dealt with.  The codebase compiles with -Wall -Werror (which is now the default compilation setting).  There are a few erroneous warnings which have been mitigated.

* The default AFP umask is now 022 instead of 000.
