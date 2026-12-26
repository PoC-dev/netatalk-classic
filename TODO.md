# TODO

- Rework README, look at old/outdated docs.

- Better integrate `macipgw` into the tree
  - move out rc.d contents to the appropriate directories of the main tree
    - Integrate into the main startup script
  - Integrate into the main build process
  - Have a look at pf.conf: Cryptic syntax, no comments, the README leaves no clues.
  - Create proper manpages.

- **GitHub Actions workflow.** Build the `.deb` in a `debian:trixie` container
  (install build-deps, `dpkg-buildpackage -us -uc -b`), upload it as an
  artifact, and attach it to a Release on tag pushes. Optionally a matrix of
  Debian/Ubuntu images.

- **Slow printing through papd.** Printing a Finder window (30 KB spool file,
  Mac SE/30 on Ethernet) takes almost a minute from "Print Monitor starts" to "Job
  finished". The papd log of one job (2026-12-21) shows 09:01:17 session
  start, 09:01:33 `lp_open` (16 s of queries/prolog before data reaches lpr),
  09:01:51 done: about 34 s on the server side, about 1.7 KB/s. Unknown how
  much is the Mac (PrintMonitor spooling, LaserWriter 8 queries) versus papd
  (one ATP SendData per round trip, flow quantum, answering queries from the
  PPD). Measure first: papd debug log with timestamps per query/SendData, or
  a DDP capture (`tcpdump -i <if> atalk`), and compare with a real
  LaserWriter if one is at hand. The upstream papd fixes (`b96259dc`) did
  not change it: papd log 2026-12-21, session start -> `lp_open` -> done:
  09:01 16 s + 18 s = 34 s, 09:13 16 s + 26 s = 42 s (old papd), 11:03
  15 s + 25 s = 40 s (ported papd). The owner's impression of "a little
  faster" (~10 s to Print Monitor, ~30 s to job end) is within that spread.

- **"Inverted" areas in PDFs from the PDF-Writer queue.** PDFs made through
  papd -> lpr -> Ghostscript (`~/pdf*.pdf`, LaserWriter 8 D1-8.3.4) show
  inverted areas that a real printout does not have; printing to a file
  (`~/Intern.ps`) and converting that with Ghostscript (`~/Intern.pdf`) gives a
  clean, even colored result. Findings (2026-12-21):
  - The papd PDFs contain PostScript transfer functions (`/ExtGState /TR
    [...]`, four functions = `setcolortransfer`); `Intern.pdf` has none and
    uses DeviceRGB. Ghostscript's pdfwrite keeps transfer functions by
    default, and PDF viewers apply them inconsistently.
  - `Intern.ps` is a Level 2, color job (`setrgbcolor`, `colorimage`) and
    contains no `settransfer`.
  - The queue's PPD (`/usr/local/share/ppds/HP_LaserJet_2200.ppd`, used by
    papd to answer the driver's queries) says `*ColorDevice: False`,
    `*DefaultColorSpace: Gray` and has `*Transfer Null.Inverse: "{ 1 exch
    sub }"`. So the driver produces a different, grayscale job with transfer
    functions when it talks to this printer.
  Conclusion: the job differs because of the printer description and the
  driver's settings (Chooser setup / "Black & White" vs "Color/Grayscale"),
  not because papd alters the data. To try: (1) capture the PostScript papd
  hands over (a `pr=` pipe to a file) and compare with `Intern.ps`; (2) add
  `-dTransferFunctionInfo=/Apply` to the Ghostscript call in the
  `pdfwriter` filter; (3) give that papd queue a color PPD (and set the Mac
  up with the matching PPD) so the driver sends a color job.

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

- **DDP in userland.** Newer Linux kernels have no AppleTalk any more. Decided:
  option 3 of <https://github.com/Netatalk/netatalk/issues/3116>: `atalkd`
  takes over DDP and AARP, as it knows interfaces and routes already. Other
  programs get their DDP sockets from it through a Unix domain socket, behind
  the existing `netddp_*` functions in `libatalk`; the kernel stays available
  as an alternative. The issue lists eleven steps, starting with one EtherTalk
  Phase 2 interface without routing.
  - Reference for the protocol logic: the old BSD kernel sources, removed from
    the tree but in the history (`git show 371077f2:sys/netatalk/aarp.c` etc.).
    Current NetBSD has a maintained version with later fixes; the first
    comment in the issue lists them, and the checks still missing there.
  - A working example with pcap, by an author who offers help in the issue:
    <https://github.com/david-schmidt/gsport/tree/main/src/atbridge> (check
    the license before reusing code).
  - TailTalk (Rust) is GPLv3: only for comparing behavior.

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

- **Test the password change again.** `b96259dc` rewrote `pam_changepw()`
  (requires all 16 bytes, copies old and new password to local buffers, wipes
  them on every exit); the earlier successful test ran on the old code. Enable
  `-setpassword`, change the password once from the Mac, check `chage -l`,
  restore `/etc/shadow`.

- **File exchange test.** `make check` covers the server's side; missing is a
  real application. One that saves safely writes a temporary file and then asks the server to swap the two
  files' contents. The test checks that the document keeps its content, type
  and creator, and that no temporary file stays behind in the folder. Can't be
  done unless we possess an application which is known to do this exchange.

- **papd and the Apple IIgs (GS/OS) driver.** Upstream `0299cec3` (2022):
  the GS/OS driver sends raw PostScript to update the printer's status display
  before the `%!` magic line. Upstream then discards everything received so
  far and switches to PostScript mode when `%!` shows up after the first line;
  not ported, because a plain-text job containing `%!` further down would lose
  its beginning. To find out with the owner's IIgs (GS/OS 5 for now, memory
  limits): what the driver actually sends (papd debug log or DDP capture), and
  how a real LaserWriter handles it. A more failsafe rule might match the
  driver's exact preamble, or only switch while nothing has been passed to lpr
  yet.

- **Netbooting an Apple IIgs: does it still work?** `a2boot` delivers the boot
  blocks, the rest comes from a volume with `prodos`. Needs the boot files in
  `/etc/netatalk/a2boot/` (see `a2boot(8)`) and `A2BOOT_RUN=yes`. Hints, also
  for exploring the IIgs in general, from
  <https://github.com/Netatalk/netatalk/issues/2208> (open; a ROM 01 IIgs
  behind an AsanteTalk bridge, no packet of the IIgs reaches Ethernet):
  - Check with `nbplkup` that the three a2boot names are registered.
  - The bridge may only know LocalTalk devices that were on when it started.
  - `atalkd.conf` with the bare interface name (no `-router`, no zones) is
    said to have worked for others.
  - Upstream's fix for AsanteTalk bridges
    (<https://github.com/Netatalk/netatalk/pull/680>) is already in our
    `atalkd`, ported with `b96259dc`.

- **Check integration with Samba**: Common `.AppleDouble` handling, file locking.

- **Fast Find File with plocate instead of `searchdb`.** A search walks the
  whole volume; a first, uncached one over `/home/shared` (162,000 objects)
  takes an estimated 25 s, almost all of it disk access. The existing volume
  option `searchdb` does not help classic Macs: only AFP 3 clients trigger it,
  it only finds names *beginning* with the text, at most 100, and only files
  afpd or `dbd` have already seen. Idea: replace it with an opt-in volume
  option that asks plocate (0.01 s per query on leela).
  - Run `plocate` as the logged-in user, so it only returns what that user may
    see; check every hit with stat and the normal search criteria (deleted or
    renamed files, mangled names), assign CNIDs as needed.
  - plocate only knows files up to the last `updatedb` run (nightly). Return
    its hits first, then continue with the normal walk without repeating
    them. To test: does the Mac show the first hits right away?
  - Without plocate, or on error: normal walk.
  - Small gain for the normal walk: compare the name before calling stat.

## Tests

- **Search criteria on a real Mac.** FPCatSearch now checks all criteria of the
  specification. Search by date (created, modified), size, kind, label, and
  combinations of them with a name, from a System 6 Mac: there Find File lists
  the hits; the Finder of System 7 opens their windows instead.
- **GitHub Actions:** run `make check` in a normal and in a sanitizer build, see
  the README.
- Not covered by `make check`: logging in and opening volumes, desktop database
  (icons, APPL), the ASP/ATP layer, atalkd, papd. Creating the special folders
  as the volume's owner needs real root.
- Byte order mistakes: `sparse` could find them at compile time, if the types
  in network byte order were marked.

## Optional things

- A native systemd unit (only the SysV script is shipped now);
  a README note on the CUPS removal and the Debian packaging.
