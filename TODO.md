# TODO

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

- **Package coexistence with Debian's netatalk 4.x.** Debian trixie ships
  netatalk 4.2.3 split into `netatalk` (afpd, TCP only), `atalkd`, `papd`,
  `timelord`, `a2boot`, `macipgw`, `netatalk-tools`, `libatalk`. Almost all
  our files clash (all daemons and tools, `/etc/init.d/netatalk`,
  `/etc/pam.d/netatalk`, `atalkd.conf`, `papd.conf`, 26 man pages); their afpd
  uses `afp.conf`, ours `afpd.conf` + `AppleVolumes.*`. Coexistence is
  impossible. To decide: `Conflicts:` with all of them (today only the
  AppleTalk ones, and `Breaks: netatalk (<< 20200923)`), and whether to keep
  the transitional `netatalk` package: with a version below 4.2.3 apt would
  offer Debian's netatalk as its upgrade and remove netatalk-classic, so a
  2.x version needs an epoch or dropping the transitional package. Option
  discussed: no upgrade path, document "save configs, purge, install". Test
  on a real machine: classic -> Debian 4, Debian 4 -> classic, `apt upgrade`
  with the transitional package installed.

- **GitHub Actions workflow.** Build the `.deb` in a `debian:trixie` container
  (install build-deps, `dpkg-buildpackage -us -uc -b`), upload it as an
  artifact, and attach it to a Release on tag pushes. Optionally a matrix of
  Debian/Ubuntu images.

- **Slow printing through papd.** Printing a Finder window (30 KB spool file,
  Mac on Ethernet) takes almost a minute from "Print Monitor starts" to "Job
  finished". The papd log of one job (2026-12-21) shows 09:01:17 session
  start, 09:01:33 `lp_open` (16 s of queries/prolog before data reaches lpr),
  09:01:51 done: about 34 s on the server side, about 1.7 KB/s. Unknown how
  much is the Mac (PrintMonitor spooling, LaserWriter 8 queries) versus papd
  (one ATP SendData per round trip, flow quantum, answering queries from the
  PPD). Measure first: papd debug log with timestamps per query/SendData, or
  a DDP capture (`tcpdump -i <if> atalk`), and compare with a real
  LaserWriter if one is at hand. After the upstream papd fixes (status
  replies, no line-length limit), 2026-12-21: ~10 s to Print Monitor plus
  ~30 s to job end, noticeably faster; measure again before digging.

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

- **File exchange test.** An application that saves safely, such as most word
  processors, writes a temporary file and then asks the server to swap the two
  files' contents. The test checks that the document keeps its content, type
  and creator, and that no temporary file stays behind in the folder. Can't be
  done unless we possess an application which is known to do this exchange.

## Optional things

- A native systemd unit (only the SysV script is shipped now);
  the stale `test/` suite (references removed files, skipped in the build);
  a README note on the CUPS removal and the Debian packaging.
