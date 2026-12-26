/*
 * AFP commands against Apple's specification of the protocol. The names of the
 * tests are those of the commands. Expectations come from the specification,
 * not from what afpd does.
 */

#include "config.h"
#include "afptest.h"
#include <atalk/volinfo.h>

/* commands */
enum { ByteRangeLock = 1, CloseFork = 4, CopyFile, CreateDir, CreateFile,
	Delete, Enumerate, GetForkParms = 14, MoveAndRename = 23, OpenFork = 26,
	Read, Rename, SetDirParms, SetFileParms, SetForkParms, Write = 33,
	GetFileDirParms, SetFileDirParms, CreateID = 39, DeleteID, ResolveID,
	ExchangeFiles, CatSearch, AddComment = 56, RemoveComment, GetComment };

/* bits common to the file and the directory bitmap */
enum { Attr = 1, ParentID = 2, CDate = 4, MDate = 8, BDate = 0x10,
	FInfo = 0x20, LName = 0x40, SName = 0x80, FileNum = 0x100,
	DirID = 0x100, DataLen = 0x200, RsrcLen = 0x400, OffCount = 0x200 };

/* attributes */
enum { Invisible = 1, MultiUser = 2, System = 4, DAlreadyOpen = 8,
	RAlreadyOpen = 0x10, WriteInhibit = 0x20, BackupNeeded = 0x40,
	RenameInhibit = 0x80, DeleteInhibit = 0x100, CopyProtect = 0x400,
	SetClear = 0x8000 };

/* fork access modes */
enum { RD = 1, WR = 2, DenyRD = 0x10, DenyWR = 0x20 };

#define NEVER 0x80000000u	/* backup date of files never backed up */

static cnid_t A, B, F;

/* folders A and B, file f in the root folder */
static void basic(void)
{
	A = mkfolder(ROOT, "A");
	B = mkfolder(ROOT, "B");
	F = mkfile(ROOT, "f", "data");
}

static int getparms(cnid_t did, const char *name, int fbits, int dbits)
{
	begin(GetFileDirParms, 0);
	vid(); pid(did); p16(fbits); p16(dbits); path(name);
	return call();
}

static int setattr(cnid_t did, const char *name, int attr)
{
	begin(SetFileDirParms, 0);
	vid(); pid(did); p16(Attr); path(name); even(); p16(attr);
	return call();
}

static int openfork(cnid_t did, const char *name, int rsrc, int mode,
		    int *ref)
{
	int ret;

	begin(OpenFork, rsrc ? 0x80 : 0);
	vid(); pid(did); p16(0); p16(mode); path(name);
	ret = call();
	*ref = ret == AFP_OK ? r16(2) : 0;
	return ret;
}

static int closefork(int ref)
{
	begin(CloseFork, 0);
	p16(ref);
	return call();
}

static int readfork(int ref, uint32_t off, uint32_t len)
{
	begin(Read, 0);
	p16(ref); p32(off); p32(len); p8(0); p8(0);
	return call();
}

static int writefork(int ref, int fromend, uint32_t off, const char *data)
{
	begin(Write, fromend ? 0x80 : 0);
	p16(ref); p32(off); p32(strlen(data));
	wrdata = data;
	wrlen = strlen(data);
	return call();
}

static int simple(int cmd, int flag, cnid_t did, const char *name)
{
	begin(cmd, flag);
	vid(); pid(did); path(name);
	return call();
}

static int moveto(cnid_t sdid, const char *name, cnid_t ddid, const char *new)
{
	begin(MoveAndRename, 0);
	vid(); pid(sdid); pid(ddid); path(name); path(""); path(new);
	return call();
}

static int rename_(cnid_t did, const char *name, const char *new)
{
	begin(Rename, 0);
	vid(); pid(did); path(name); path(new);
	return call();
}

static int docopy(cnid_t sdid, const char *name, cnid_t ddid,
		    const char *new)
{
	begin(CopyFile, 0);
	vid(); pid(sdid); vid(); pid(ddid); path(name); path(""); path(new);
	return call();
}

/* ---- create and delete ---- */

static void t_createfile(void)
{
	basic();
	EQ(simple(CreateFile, 0, A, "new"), AFP_OK);
	OK(exists("A/new"));
	STREQ(content("A/new"), "");
	/* soft create: must not exist; hard create: replaces it */
	EQ(simple(CreateFile, 0, ROOT, "f"), AFPERR_EXIST);
	STREQ(content("f"), "data");
	EQ(simple(CreateFile, 0x80, ROOT, "f"), AFP_OK);
	STREQ(content("f"), "");
	/* a path through folders */
	EQ(simple(CreateFile, 0, ROOT, "A:deep"), AFP_OK);
	OK(exists("A/deep"));
	EQ(simple(CreateFile, 0, ROOT, "nofolder:x"), AFPERR_NOOBJ);
	/* "/" in Mac names becomes ":2f" */
	EQ(simple(CreateFile, 0, ROOT, "a/b"), AFP_OK);
	OK(exists("a:2fb"));
	EQ(getparms(ROOT, "a/b", LName, LName), AFP_OK);
}

static void t_createfile_open(void)
{
	int ref;

	basic();
	EQ(openfork(ROOT, "f", 0, RD, &ref), AFP_OK);
	EQ(simple(CreateFile, 0x80, ROOT, "f"), AFPERR_BUSY);
	STREQ(content("f"), "data");
	EQ(closefork(ref), AFP_OK);
}

static void t_createdir(void)
{
	cnid_t id;

	basic();
	EQ(simple(CreateDir, 0, A, "sub"), AFP_OK);
	EQ(replen, 4);
	id = htonl(r32(0));
	OK(id == cnid_of(A, "sub"));
	OK(exists("A/sub"));
	EQ(simple(CreateDir, 0, A, "sub"), AFPERR_EXIST);
	EQ(simple(CreateDir, 0, ROOT, "f"), AFPERR_EXIST);
	/* the new ID is usable at once */
	EQ(simple(CreateFile, 0, id, "x"), AFP_OK);
	OK(exists("A/sub/x"));
}

static void t_delete(void)
{
	int ref;

	basic();
	mkfile(A, "A/x", "x");
	EQ(simple(Delete, 0, ROOT, "nothere"), AFPERR_NOOBJ);
	EQ(simple(Delete, 0, ROOT, "A"), AFPERR_DIRNEMPT);
	EQ(simple(Delete, 0, ROOT, "B"), AFP_OK);
	OK(!exists("B"));
	EQ(openfork(ROOT, "f", 0, RD, &ref), AFP_OK);
	EQ(simple(Delete, 0, ROOT, "f"), AFPERR_BUSY);
	OK(exists("f"));
	EQ(closefork(ref), AFP_OK);
	EQ(simple(Delete, 0, ROOT, "f"), AFP_OK);
	OK(!exists("f"));
	OK(!exists(".AppleDouble/f"));
	OK(cnid_of(ROOT, "f") == CNID_INVALID);
}

static void t_delete_inhibit(void)
{
	basic();
	EQ(setattr(ROOT, "f", SetClear | DeleteInhibit), AFP_OK);
	EQ(simple(Delete, 0, ROOT, "f"), AFPERR_OLOCK);
	EQ(setattr(ROOT, "B", SetClear | DeleteInhibit), AFP_OK);
	EQ(simple(Delete, 0, ROOT, "B"), AFPERR_OLOCK);
	EQ(setattr(ROOT, "f", DeleteInhibit), AFP_OK);
	EQ(simple(Delete, 0, ROOT, "f"), AFP_OK);
}

/* ---- parameters ---- */

static void t_getparms(void)
{
	basic();
	mkfile(A, "A/1", "");
	mkfile(A, "A/2", "");
	EQ(getparms(ROOT, "f", ParentID | FileNum | DataLen | RsrcLen, 0),
	   AFP_OK);
	EQ(r16(0), ParentID | FileNum | DataLen | RsrcLen);
	EQ(rep[4], 0);		/* a file */
	EQ(r32(6), ntohl(ROOT));
	EQ(r32(10), ntohl(F));
	EQ(r32(14), 4);
	EQ(r32(18), 0);
	EQ(getparms(ROOT, "A", 0, ParentID | DirID | OffCount), AFP_OK);
	EQ(rep[4], 0x80);	/* a folder */
	EQ(r32(6), ntohl(ROOT));
	EQ(r32(10), ntohl(A));
	EQ(r16(14), 2);
	/* the folder itself, by its ID and an empty name */
	EQ(getparms(A, "", 0, DirID), AFP_OK);
	EQ(r32(6), ntohl(A));
	/* one folder up: two separators in a row */
	EQ(getparms(A, "::f", FileNum, 0), AFP_OK);
	EQ(r32(6), ntohl(F));
	/* a long name: offset from the start of the parameters */
	EQ(getparms(ROOT, "f", LName, 0), AFP_OK);
	EQ(r16(6), 2);
	EQ(rep[8], 1);
	EQ(rep[9], 'f');
	EQ(getparms(ROOT, "nothere", LName, LName), AFPERR_NOOBJ);
	EQ(getparms(htonl(4711), "f", LName, LName), AFPERR_NOOBJ);
}

static void t_setparms_dates(void)
{
	int i;
	const char *names[] = { "f", "A" };

	basic();
	for (i = 0; i < 2; i++) {
		int bits = CDate | MDate | BDate;

		EQ(getparms(ROOT, names[i], BDate, BDate), AFP_OK);
		EQ(r32(6), NEVER);
		begin(SetFileDirParms, 0);
		vid(); pid(ROOT); p16(bits); path(names[i]); even();
		p32(1000); p32(2000); p32(3000);
		EQ(call(), AFP_OK);
		EQ(getparms(ROOT, names[i], bits, bits), AFP_OK);
		EQ(r32(6), 1000);
		EQ(r32(10), 2000);
		EQ(r32(14), 3000);
		/* before 2000: negative */
		begin(SetFileDirParms, 0);
		vid(); pid(ROOT); p16(bits); path(names[i]); even();
		p32(-300000000); p32(-200000000); p32(-100000000);
		EQ(call(), AFP_OK);
		EQ(getparms(ROOT, names[i], bits, bits), AFP_OK);
		EQ((int32_t) r32(6), -300000000);
		EQ((int32_t) r32(10), -200000000);
		EQ((int32_t) r32(14), -100000000);
	}
}

static void t_setparms_finfo(void)
{
	int i;

	basic();
	begin(SetFileParms, 0);
	vid(); pid(ROOT); p16(FInfo); path("f"); even();
	for (i = 0; i < 32; i++)
		p8("TEXTttxt"[i & 7] + (i > 7 ? i : 0));
	EQ(call(), AFP_OK);
	EQ(getparms(ROOT, "f", FInfo, 0), AFP_OK);
	OK(memcmp(rep + 6, "TEXTttxt", 8) == 0);
	for (i = 16; i < 32; i++)
		EQ(rep[6 + i], ("TEXTttxt"[i & 7] + i) & 0xff);
	EQ(content("f")[0], 'd');
	/* wrong kind of object */
	begin(SetFileParms, 0);
	vid(); pid(ROOT); p16(CDate); path("A"); even(); p32(0);
	EQ(call(), AFPERR_BADTYPE);
	begin(SetDirParms, 0);
	vid(); pid(ROOT); p16(CDate); path("f"); even(); p32(0);
	EQ(call(), AFPERR_BADTYPE);
}

static void t_attributes_file(void)
{
	int all = Invisible | MultiUser | System | WriteInhibit | BackupNeeded
	    | RenameInhibit | DeleteInhibit | CopyProtect;

	basic();
	EQ(getparms(ROOT, "f", Attr, 0), AFP_OK);
	EQ(r16(6), 0);
	EQ(setattr(ROOT, "f", SetClear | all), AFP_OK);
	EQ(getparms(ROOT, "f", Attr, 0), AFP_OK);
	EQ(r16(6), all);
	/* clear some, the others stay */
	EQ(setattr(ROOT, "f", System | RenameInhibit), AFP_OK);
	EQ(getparms(ROOT, "f", Attr, 0), AFP_OK);
	EQ(r16(6), all & ~(System | RenameInhibit));
	/* Invisible is also a Finder flag */
	EQ(getparms(ROOT, "f", FInfo, 0), AFP_OK);
	OK(r16(6 + 8) & 0x4000);
}

static void t_attributes_folder(void)
{
	int all = Invisible | System | BackupNeeded | RenameInhibit
	    | DeleteInhibit;

	basic();
	/* WriteInhibit and CopyProtect don't exist for folders */
	EQ(setattr(ROOT, "A", SetClear | all | WriteInhibit | CopyProtect),
	   AFP_OK);
	EQ(getparms(ROOT, "A", 0, Attr), AFP_OK);
	EQ(r16(6), all);
	EQ(setattr(ROOT, "A", System), AFP_OK);
	EQ(getparms(ROOT, "A", 0, Attr), AFP_OK);
	EQ(r16(6), all & ~System);
}

static void t_enumerate(void)
{
	int i, n, idx, seen = 0;
	size_t off;
	char name[20];

	basic();
	for (i = 0; i < 25; i++) {
		snprintf(name, sizeof(name), "A/n%02d", i);
		mkfile(A, name, "");
	}
	mkfolder(A, "A/dir");
	/* ask for ten at a time */
	for (idx = 1;; idx += n) {
		int ret;

		begin(Enumerate, 0);
		vid(); pid(A); p16(LName); p16(LName); p16(10); p16(idx);
		p16(4000); path("");
		ret = call();
		if (ret == AFPERR_NOOBJ)
			break;
		EQ(ret, AFP_OK);
		if (ret != AFP_OK)
			return;
		n = r16(4);
		OK(n > 0 && n <= 10);
		for (off = 6, i = 0; i < n; i++) {
			EQ(rep[off] & 1, 0);	/* records have even length */
			seen++;
			off += rep[off];
		}
		EQ(off, replen);
		if (n <= 0 || n > 10)
			return;
	}
	EQ(seen, 26);
	/* folders only */
	begin(Enumerate, 0);
	vid(); pid(A); p16(0); p16(LName); p16(100); p16(1); p16(4000);
	path("");
	EQ(call(), AFP_OK);
	EQ(r16(4), 1);
	EQ(rep[7], 0x80);
	/* errors */
	begin(Enumerate, 0);
	vid(); pid(A); p16(0); p16(0); p16(100); p16(1); p16(4000); path("");
	EQ(call(), AFPERR_BITMAP);
	begin(Enumerate, 0);
	vid(); pid(ROOT); p16(LName); p16(0); p16(9); p16(1); p16(4000);
	path("nothere");
	EQ(call(), AFPERR_NODIR);
	begin(Enumerate, 0);
	vid(); pid(ROOT); p16(LName); p16(0); p16(9); p16(1); p16(4000);
	path("f");
	EQ(call(), AFPERR_BADTYPE);
}

/* ---- forks ---- */

static void t_forks(void)
{
	int d, r;

	basic();
	EQ(openfork(ROOT, "nothere", 0, RD, &d), AFPERR_NOOBJ);
	EQ(openfork(ROOT, "A", 0, RD, &d), AFPERR_BADTYPE);
	EQ(openfork(ROOT, "f", 0, RD | WR, &d), AFP_OK);
	EQ(openfork(ROOT, "f", 1, RD | WR, &r), AFP_OK);
	OK(d != r);
	EQ(readfork(d, 0, 4), AFP_OK);
	EQ(replen, 4);
	OK(memcmp(rep, "data", 4) == 0);
	/* less than wanted: the data that is there and EOFErr */
	EQ(readfork(d, 2, 100), AFPERR_EOF);
	EQ(replen, 2);
	OK(memcmp(rep, "ta", 2) == 0);
	EQ(readfork(d, 4, 1), AFPERR_EOF);
	EQ(replen, 0);
	EQ(readfork(d, 0, -1), AFPERR_PARAM);
	EQ(readfork(4711, 0, 1), AFPERR_PARAM);
	/* returns the position after the last byte written */
	EQ(writefork(d, 0, 2, "TARGET"), AFP_OK);
	EQ(r32(0), 8);
	EQ(writefork(d, 1, 0, "END"), AFP_OK);
	EQ(r32(0), 11);
	EQ(writefork(r, 0, 0, "resource"), AFP_OK);
	EQ(getparms(ROOT, "f", Attr | DataLen | RsrcLen, 0), AFP_OK);
	EQ(r16(6), DAlreadyOpen | RAlreadyOpen);
	EQ(r32(8), 11);
	EQ(r32(12), 8);
	/* truncate and extend */
	begin(SetForkParms, 0);
	p16(d); p16(DataLen); p32(3);
	EQ(call(), AFP_OK);
	begin(SetForkParms, 0);
	p16(d); p16(RsrcLen); p32(3);
	EQ(call(), AFPERR_BITMAP);
	begin(GetForkParms, 0);
	p16(d); p16(DataLen);
	EQ(call(), AFP_OK);
	EQ(r32(2), 3);
	EQ(closefork(d), AFP_OK);
	EQ(closefork(r), AFP_OK);
	EQ(closefork(r), AFPERR_PARAM);
	STREQ(content("f"), "daT");
	EQ(openfork(ROOT, "f", 1, RD, &r), AFP_OK);
	EQ(readfork(r, 0, 8), AFP_OK);
	OK(memcmp(rep, "resource", 8) == 0);
	EQ(writefork(r, 0, 0, "x"), AFPERR_ACCESS);
	EQ(closefork(r), AFP_OK);
}

static void t_forks_inhibit(void)
{
	int ref;

	basic();
	EQ(setattr(ROOT, "f", SetClear | WriteInhibit), AFP_OK);
	EQ(openfork(ROOT, "f", 0, RD | WR, &ref), AFPERR_OLOCK);
	EQ(openfork(ROOT, "f", 0, RD, &ref), AFP_OK);
	EQ(closefork(ref), AFP_OK);
}

static void t_forks_deny(void)
{
	int a, b;

	basic();
	EQ(openfork(ROOT, "f", 0, RD | DenyWR, &a), AFP_OK);
	EQ(openfork(ROOT, "f", 0, RD | WR, &b), AFPERR_DENYCONF);
	EQ(r16(2), 0);		/* fork reference zero */
	EQ(openfork(ROOT, "f", 0, RD, &b), AFP_OK);
	EQ(closefork(b), AFP_OK);
	EQ(closefork(a), AFP_OK);
	EQ(openfork(ROOT, "f", 0, RD | WR, &b), AFP_OK);
	EQ(openfork(ROOT, "f", 0, RD | DenyWR, &a), AFPERR_DENYCONF);
	EQ(closefork(b), AFP_OK);
}

static int lock(int ref, int flags, uint32_t off, uint32_t len)
{
	begin(ByteRangeLock, flags);
	p16(ref); p32(off); p32(len);
	return call();
}

static void t_byterangelock(void)
{
	int a, b;

	basic();
	EQ(openfork(ROOT, "f", 0, RD | WR, &a), AFP_OK);
	EQ(openfork(ROOT, "f", 0, RD | WR, &b), AFP_OK);
	EQ(lock(a, 0, 1, 2), AFP_OK);
	EQ(r32(0), 1);
	/* another fork number counts as another user */
	EQ(lock(b, 0, 2, 5), AFPERR_LOCK);
	EQ(lock(a, 0, 2, 5), AFPERR_RANGEOVR);
	EQ(readfork(b, 0, 4), AFPERR_LOCK);
	EQ(readfork(a, 0, 4), AFP_OK);
	EQ(writefork(b, 0, 1, "x"), AFPERR_LOCK);
	EQ(lock(b, 1, 1, 2), AFPERR_NORANGE);
	EQ(lock(a, 1, 1, 1), AFPERR_NORANGE);	/* only the whole range */
	EQ(lock(a, 1, 1, 2), AFP_OK);
	EQ(lock(a, 1, 1, 2), AFPERR_NORANGE);
	/* from the end */
	EQ(lock(a, 0x80, -1, 1), AFP_OK);
	EQ(r32(0), 3);
	EQ(lock(a, 0x80, -5, 1), AFPERR_PARAM);
	EQ(lock(a, 0, 0, 0), AFPERR_PARAM);
	/* closing the fork unlocks */
	EQ(closefork(a), AFP_OK);
	EQ(lock(b, 0, 0, 0xffffffff), AFP_OK);
	EQ(closefork(b), AFP_OK);
	STREQ(content("f"), "data");
}

/* ---- rename, move, copy, exchange ---- */

static void t_rename(void)
{
	basic();
	mkfile(ROOT, "g", "other");
	EQ(rename_(ROOT, "f", "new"), AFP_OK);
	STREQ(content("new"), "data");
	OK(cnid_of(ROOT, "new") == F);	/* keeps its ID */
	EQ(rename_(ROOT, "new", "g"), AFPERR_EXIST);
	EQ(rename_(ROOT, "new", "A"), AFPERR_EXIST);
	STREQ(content("g"), "other");
	EQ(rename_(ROOT, "nothere", "x"), AFPERR_NOOBJ);
	EQ(rename_(ROOT, "A", "AA"), AFP_OK);
	OK(cnid_of(ROOT, "AA") == A);
	EQ(rename_(ROOT, "", "x"), AFPERR_NORENAME);	/* the volume */
	EQ(setattr(ROOT, "new", SetClear | RenameInhibit), AFP_OK);
	EQ(rename_(ROOT, "new", "x"), AFPERR_OLOCK);
	EQ(setattr(ROOT, "AA", SetClear | RenameInhibit), AFP_OK);
	EQ(rename_(ROOT, "AA", "x"), AFPERR_OLOCK);
}

static void t_move_errors(void)
{
	cnid_t sub;

	basic();
	sub = mkfolder(A, "A/sub");
	mkfile(B, "B/f", "B");
	EQ(moveto(ROOT, "f", B, ""), AFPERR_EXIST);
	EQ(moveto(ROOT, "nothere", B, ""), AFPERR_NOOBJ);
	EQ(moveto(ROOT, "A", sub, ""), AFPERR_CANTMOVE);
	STREQ(content("f"), "data");
	STREQ(content("B/f"), "B");
	EQ(setattr(ROOT, "A", SetClear | RenameInhibit), AFP_OK);
	EQ(moveto(ROOT, "A", B, ""), AFPERR_OLOCK);
}

static void t_copyfile(void)
{
	int ref;

	basic();
	EQ(openfork(ROOT, "f", 1, RD | WR, &ref), AFP_OK);
	EQ(writefork(ref, 0, 0, "resource"), AFP_OK);
	EQ(closefork(ref), AFP_OK);
	EQ(setattr(ROOT, "f", SetClear | Invisible), AFP_OK);
	EQ(docopy(ROOT, "f", A, ""), AFP_OK);
	STREQ(content("A/f"), "data");
	EQ(docopy(ROOT, "f", ROOT, "f copy"), AFP_OK);
	STREQ(content("f copy"), "data");
	EQ(getparms(ROOT, "f copy", Attr | FileNum | RsrcLen, 0), AFP_OK);
	OK(r16(6) & Invisible);
	OK(r32(8) != ntohl(F));	/* an ID of its own */
	EQ(r32(12), 8);
	EQ(docopy(ROOT, "f", A, ""), AFPERR_EXIST);
	EQ(docopy(ROOT, "f", ROOT, "B"), AFPERR_EXIST);
	EQ(docopy(ROOT, "A", B, ""), AFPERR_BADTYPE);
	EQ(docopy(ROOT, "nothere", B, ""), AFPERR_NOOBJ);
}

static int exchange(cnid_t sdid, const char *s, cnid_t ddid, const char *d)
{
	begin(ExchangeFiles, 0);
	vid(); pid(sdid); pid(ddid); path(s); path(d);
	return call();
}

static void setcdate(cnid_t did, const char *name, uint32_t date)
{
	begin(SetFileParms, 0);
	vid(); pid(did); p16(CDate); path(name); even(); p32(date);
	EQ(call(), AFP_OK);
}

static void t_exchangefiles(void)
{
	cnid_t G;
	int ref;

	basic();
	G = mkfile(A, "A/tmp", "new contents");
	setcdate(ROOT, "f", 111);
	setcdate(A, "tmp", 222);
	EQ(openfork(A, "tmp", 1, RD | WR, &ref), AFP_OK);
	EQ(writefork(ref, 0, 0, "resource"), AFP_OK);
	EQ(closefork(ref), AFP_OK);
	EQ(exchange(ROOT, "f", A, "tmp"), AFP_OK);
	/* names, folders, IDs and creation dates stay, the data moves */
	STREQ(content("f"), "new contents");
	STREQ(content("A/tmp"), "data");
	EQ(getparms(ROOT, "f", CDate | FileNum | DataLen | RsrcLen, 0),
	   AFP_OK);
	EQ(r32(6), 111);
	EQ(r32(10), ntohl(F));
	EQ(r32(14), 12);
	EQ(r32(18), 8);
	EQ(getparms(A, "tmp", CDate | FileNum | RsrcLen, 0), AFP_OK);
	EQ(r32(6), 222);
	EQ(r32(10), ntohl(G));
	EQ(r32(14), 0);
	EQ(exchange(ROOT, "f", ROOT, "A"), AFPERR_BADTYPE);
	EQ(exchange(ROOT, "f", ROOT, "f"), AFPERR_SAMEOBJ);
	EQ(exchange(ROOT, "f", ROOT, "nothere"), AFPERR_NOID);
	EQ(exchange(ROOT, "nothere", ROOT, "f"), AFPERR_NOID);
	/* no temporary files left */
	EQ(getparms(ROOT, "", 0, OffCount), AFP_OK);
	EQ(r16(6), 3);
}

/* an open fork keeps its data */
static void t_exchangefiles_open(void)
{
	int ref;

	basic();
	mkfile(ROOT, "g", "other");
	EQ(openfork(ROOT, "f", 0, RD | WR, &ref), AFP_OK);
	EQ(exchange(ROOT, "f", ROOT, "g"), AFP_OK);
	EQ(readfork(ref, 0, 4), AFP_OK);
	OK(memcmp(rep, "data", 4) == 0);
	EQ(writefork(ref, 0, 0, "D"), AFP_OK);
	EQ(closefork(ref), AFP_OK);
	STREQ(content("g"), "Data");
	STREQ(content("f"), "other");
}

/* ---- file IDs, comments ---- */

static void t_fileids(void)
{
	basic();
	EQ(simple(CreateID, 0, ROOT, "A"), AFPERR_BADTYPE);
	EQ(simple(CreateID, 0, ROOT, "nothere"), AFPERR_NOOBJ);
	EQ(simple(CreateID, 0, ROOT, "f"), AFPERR_EXISTID);
	EQ(r32(0), ntohl(F));
	begin(ResolveID, 0);
	vid(); pid(F); p16(ParentID | LName);
	EQ(call(), AFP_OK);
	EQ(r16(0), ParentID | LName);
	EQ(r32(2), ntohl(ROOT));
	EQ(rep[2 + r16(6)], 1);
	EQ(rep[2 + r16(6) + 1], 'f');
	begin(ResolveID, 0);
	vid(); pid(A); p16(LName);
	EQ(call(), AFPERR_BADTYPE);
	begin(ResolveID, 0);
	vid(); p32(4711); p16(LName);
	EQ(call(), AFPERR_NOID);
	begin(DeleteID, 0);
	vid(); pid(A);
	EQ(call(), AFPERR_BADTYPE);
	begin(DeleteID, 0);
	vid(); pid(F);
	EQ(call(), AFP_OK);
	OK(exists("f"));
	begin(DeleteID, 0);
	vid(); pid(F);
	EQ(call(), AFPERR_NOID);
}

static void t_comments(void)
{
	static const char *names[] = { "f", "A" };
	int i, j;

	basic();
	for (i = 0; i < 2; i++) {
		EQ(simple(GetComment, 0, ROOT, names[i]), AFPERR_NOITEM);
		begin(AddComment, 0);
		vid(); pid(ROOT); path(names[i]); even();
		p8(5);
		for (j = 0; j < 5; j++)
			p8("hello"[j]);
		EQ(call(), AFP_OK);
		EQ(simple(GetComment, 0, ROOT, names[i]), AFP_OK);
		EQ(replen, 6);
		EQ(rep[0], 5);
		OK(memcmp(rep + 1, "hello", 5) == 0);
		EQ(simple(RemoveComment, 0, ROOT, names[i]), AFP_OK);
		EQ(simple(GetComment, 0, ROOT, names[i]), AFPERR_NOITEM);
	}
	EQ(simple(GetComment, 0, ROOT, "nothere"), AFPERR_NOOBJ);
}

/* ---- FPCatSearch ---- */

#define PARTIAL 0x80000000u

static unsigned char lo[80], hi[80];
static int nlo, nhi;

static void crit32(uint32_t a, uint32_t b)
{
	uint32_t x = htonl(a), y = htonl(b);

	memcpy(lo + nlo, &x, 4);
	memcpy(hi + nhi, &y, 4);
	nlo += 4;
	nhi += 4;
}

static void crit16(int a, int b)
{
	lo[nlo++] = a >> 8;
	lo[nlo++] = a;
	hi[nhi++] = b >> 8;
	hi[nhi++] = b;
}

/* the only criterion, or the last one */
static void critname(const char *s)
{
	int len = strlen(s);

	crit16(nlo + 2, nhi + 2);
	lo[nlo++] = len;
	memcpy(lo + nlo, s, len);
	nlo += len;
	hi[nhi++] = 0;
	if (nlo & 1)
		nlo++;
	if (nhi & 1)
		nhi++;
}

/* returns the names found, sorted, with a "/" behind folders */
static char found[500];
static int last;

static int cmp(const void *a, const void *b)
{
	return strcmp(*(char *const *) a, *(char *const *) b);
}

static const char *search(int files, int folders, uint32_t bits, int max)
{
	unsigned char pos[16] = { 0 };
	char *names[50];
	int i, j, n = 0, rounds = 0;

	found[0] = 0;
	do {
		size_t off = 24;
		int count;

		begin(CatSearch, 0);
		vid(); p32(max); p32(0);
		for (i = 0; i < 16; i++)
			p8(pos[i]);
		p16(files ? LName | ParentID : 0);
		p16(folders ? LName | ParentID : 0);
		p32(bits);
		p8(nlo); p8(0);
		for (i = 0; i < nlo; i++)
			p8(lo[i]);
		p8(nhi); p8(0);
		for (i = 0; i < nhi; i++)
			p8(hi[i]);
		last = call();
		if (last != AFP_OK && last != AFPERR_EOF)
			break;
		memcpy(pos, rep, 16);
		count = r32(20);
		if (count > max) {
			snprintf(found, sizeof(found), "too many: %d", count);
			break;
		}
		for (i = 0; i < count && n < 50; i++) {
			/* length without itself and the kind of object */
			size_t p = off + 2;
			size_t name = p + r16(p + 4);
			char buf[70];

			snprintf(buf, sizeof(buf), "%.*s%s", rep[name],
				 (char *) rep + name + 1,
				 rep[off + 1] & 0x80 ? "/" : "");
			names[n++] = strdup(buf);
			off += rep[off] + 2;
		}
		if (off != replen) {
			snprintf(found, sizeof(found), "length %zu, not %zu",
				 replen, off);
			break;
		}
	} while (last == AFP_OK && ++rounds < 50);
	nlo = nhi = 0;
	if (found[0])
		return found;
	qsort(names, n, sizeof(names[0]), cmp);
	for (j = 0; j < n; j++) {
		if (j)
			strcat(found, " ");
		strcat(found, names[j]);
	}
	return found;
}

static void setdate(cnid_t did, const char *name, int which, uint32_t date)
{
	begin(SetFileDirParms, 0);
	vid(); pid(did); p16(which); path(name); even(); p32(date);
	EQ(call(), AFP_OK);
}

static void t_catsearch_name(void)
{
	basic();
	mkfile(A, "A/report", "1");
	mkfile(B, "B/Report 2", "22");
	mkfolder(B, "B/reports");
	critname("report");
	STREQ(search(1, 1, LName, 10), "report");
	EQ(last, AFPERR_EOF);
	critname("REPORT");
	STREQ(search(1, 1, LName | PARTIAL, 10), "Report 2 report reports/");
	critname("report");
	STREQ(search(1, 0, LName | PARTIAL, 10), "Report 2 report");
	critname("report");
	STREQ(search(0, 1, LName | PARTIAL, 10), "reports/");
	/* one at a time finds the same */
	critname("report");
	STREQ(search(1, 1, LName | PARTIAL, 1), "Report 2 report reports/");
	EQ(last, AFPERR_EOF);
	critname("nothere");
	STREQ(search(1, 1, LName, 10), "");
	EQ(last, AFPERR_EOF);
	critname("report");
	STREQ(search(0, 0, LName, 10), "");
	EQ(last, AFPERR_BITMAP);
}

static void t_catsearch_parent(void)
{
	basic();
	mkfile(A, "A/x1", "1");
	mkfile(B, "B/x2", "1");
	mkfolder(A, "A/x3");
	crit32(ntohl(A), 0);
	STREQ(search(1, 1, ParentID, 10), "x1 x3/");
	crit32(ntohl(B), 0);
	critname("x");
	STREQ(search(1, 1, ParentID | LName | PARTIAL, 10), "x2");
}

static void catsearch_date(int which)
{
	basic();
	mkfile(A, "A/g", "");
	mkfile(A, "A/h", "");
	setdate(ROOT, "f", which, 1000);
	setdate(A, "g", which, 2000);
	setdate(A, "h", which, -1000);
	setdate(ROOT, "A", which, 1500);
	setdate(ROOT, "B", which, 3000);
	/* both ends belong to the range */
	crit32(1000, 2000);
	STREQ(search(1, 0, which, 10), "f g");
	crit32(1000, 2000);
	STREQ(search(1, 1, which, 10), "A/ f g");
	crit32(1001, 0x7fffffff);
	STREQ(search(1, 1, which, 10), "A/ B/ g");
	crit32(-2000, 0);
	STREQ(search(1, 1, which, 10), "h");
	crit32(NEVER, 1999);
	STREQ(search(1, 0, which, 10), "f h");
}

static void t_catsearch_cdate(void)
{
	catsearch_date(CDate);
}

static void t_catsearch_mdate(void)
{
	catsearch_date(MDate);
}

static void t_catsearch_bdate(void)
{
	catsearch_date(BDate);
}

static void t_catsearch_neverbackedup(void)
{
	basic();
	setdate(ROOT, "f", BDate, 1000);
	mkfile(A, "A/g", "");	/* has no AppleDouble file at all */
	crit32(NEVER, NEVER);
	STREQ(search(1, 0, BDate, 10), "g");
	crit32(-1000000000, 0x7fffffff);
	STREQ(search(1, 0, BDate, 10), "f");
}

static void t_catsearch_attributes(void)
{
	basic();
	mkfile(A, "A/g", "");
	mkfile(A, "A/h", "");
	EQ(setattr(ROOT, "f", SetClear | WriteInhibit), AFP_OK);
	EQ(setattr(A, "g", SetClear | WriteInhibit | RenameInhibit), AFP_OK);
	/* value and mask */
	crit16(WriteInhibit, WriteInhibit);
	STREQ(search(1, 0, Attr, 10), "f g");
	crit16(WriteInhibit, WriteInhibit | RenameInhibit);
	STREQ(search(1, 0, Attr, 10), "f");
	crit16(0, WriteInhibit);
	STREQ(search(1, 0, Attr, 10), "h");
}

static void t_catsearch_finfo(void)
{
	int i;

	basic();
	mkfile(A, "A/g", "");
	begin(SetFileParms, 0);
	vid(); pid(A); p16(FInfo); path("g"); even();
	for (i = 0; i < 32; i++)
		p8(i < 8 ? "TESTtest"[i] : i == 9 ? 0x0c : 0);
	EQ(call(), AFP_OK);
	memcpy(lo, "TEST", 4);
	memset(hi, 0xff, 4);
	nlo = nhi = 32;
	STREQ(search(1, 0, FInfo, 10), "g");
	/* the label */
	memset(lo, 0, sizeof(lo));
	memset(hi, 0, sizeof(hi));
	lo[9] = 0x0c;
	hi[9] = 0x0e;
	nlo = nhi = 32;
	STREQ(search(1, 0, FInfo, 10), "g");
	lo[9] = 0x02;
	nlo = nhi = 32;
	STREQ(search(1, 0, FInfo, 10), "");
}

static void t_catsearch_length(void)
{
	int ref;

	basic();
	mkfile(A, "A/g", "0123456789");
	mkfile(A, "A/h", "");
	EQ(openfork(A, "h", 1, RD | WR, &ref), AFP_OK);
	EQ(writefork(ref, 0, 0, "resource"), AFP_OK);
	EQ(closefork(ref), AFP_OK);
	crit32(4, 10);
	STREQ(search(1, 0, DataLen, 10), "f g");
	crit32(5, 1000);
	STREQ(search(1, 0, DataLen, 10), "g");
	crit32(1, 1000);
	STREQ(search(1, 0, RsrcLen, 10), "h");
	crit32(0, 0);
	crit32(8, 8);
	STREQ(search(1, 0, DataLen | RsrcLen, 10), "h");
}

static void t_catsearch_offspring(void)
{
	basic();
	mkfile(A, "A/g", "");
	mkfile(A, "A/h", "");
	crit16(2, 10);
	STREQ(search(0, 1, OffCount, 10), "A/");
	crit16(0, 0);
	STREQ(search(0, 1, OffCount, 10), "B/");
}

/* ---- not AFP commands ---- */

/* afpd writes this file as root, into a folder that belongs to the user */
static void t_volinfo(void)
{
	mkfolder(ROOT, ".AppleDesktop");
	EQ(savevolinfo(&V, "localhost", "4700"), 0);
	OK(strstr(content(".AppleDesktop/.volinfo"), "CNIDDBDPORT:4700\n"));
	EQ(mode_of(".AppleDesktop/.volinfo"), 0644);
	/* a shorter one replaces it completely */
	EQ(savevolinfo(&V, "localhost", "1"), 0);
	OK(strstr(content(".AppleDesktop/.volinfo"), "CNIDDBDPORT:1\n"));

	/* links to somebody else's file */
	mkfile(ROOT, "victim", "precious");
	EQ(unlink(".AppleDesktop/.volinfo"), 0);
	EQ(symlink("../victim", ".AppleDesktop/.volinfo"), 0);
	OK(savevolinfo(&V, "localhost", "4700") != 0);
	STREQ(content("victim"), "precious");
	EQ(unlink(".AppleDesktop/.volinfo"), 0);
	EQ(link("victim", ".AppleDesktop/.volinfo"), 0);
	OK(savevolinfo(&V, "localhost", "4700") != 0);
	STREQ(content("victim"), "precious");

	/* not a file, and the folder itself is a link */
	EQ(unlink(".AppleDesktop/.volinfo"), 0);
	EQ(mkfifo(".AppleDesktop/.volinfo", 0644), 0);
	OK(savevolinfo(&V, "localhost", "4700") != 0);
	EQ(unlink(".AppleDesktop/.volinfo"), 0);
	EQ(rmdir(".AppleDesktop"), 0);
	mkfolder(ROOT, "elsewhere");
	EQ(symlink("elsewhere", ".AppleDesktop"), 0);
	OK(savevolinfo(&V, "localhost", "4700") != 0);
	OK(!exists("elsewhere/.volinfo"));
}

/* ---- damaged requests ---- */

/* no request may crash the server, whatever the client sends */
static void t_garbage(void)
{
	static const int cmds[] = { 1, 3, 4, 5, 6, 7, 8, 9, 10, 11, 14, 17,
		21, 22, 23, 25, 26, 27, 28, 29, 30, 31, 32, 33, 34, 35, 39, 40,
		41, 42, 43, 48, 49, 51, 52, 53, 54, 55, 56, 57, 58
	};
	const char *s = getenv("AFPTEST_SEED");
	const char *r = getenv("AFPTEST_ROUNDS");
	int i, j, rounds = r ? atoi(r) : 4000;
	unsigned seed = s ? strtoul(s, NULL, 0) : 1;
	static const uint32_t ids[] = { 1, 2, 17, 18, 19, 20, 0, 0xffffffff };
	static const char *names[] = { "", "f", "A", "A:x", "::", "nothere",
		"\377\376" };
	char cmd[MAXPATHLEN + 80];

	alarm(rounds / 50 + 60);
	slack = ASP_DATAMAXSIZ;	/* the data buffer follows, see struct ASP */
	basic();
	mkfile(A, "A/x", "x");
	wrdata = "0123456789";
	for (i = 0; i < rounds; i++) {
		srandom(seed + i);
		begin(cmds[random() % (sizeof(cmds) / sizeof(cmds[0]))],
		      random() & 0x81);
		/* mostly plausible, to get past the first checks */
		if (random() % 8)
			vid();
		if (random() % 2)
			p16(random() % 5);
		for (j = random() % 3; j > 0; j--)
			p32(ids[random() % 8]);
		for (j = random() % 6; j > 0; j--)
			p16(random() % 3 ? 1 << random() % 16 : random());
		for (j = random() % 4; j > 0; j--)
			path(names[random() % 7]);
		if (random() % 4 == 0)
			path("x"), req[reqlen - 2] = random();
		while (reqlen < ASP_CMDSIZ)
			p8(random() % 3 ? 0 : random());
		wrlen = random() % 10;
		if (getenv("AFPTEST_VERBOSE")) {
			fprintf(stderr, "seed %u:", seed + i);
			for (j = 0; j < 48; j++)
				fprintf(stderr, " %02x", req[j]);
			fprintf(stderr, "\n");
		}
		call();
		OK(replen <= sizeof(rep));
	}
	/* nothing outside the volume was touched */
	snprintf(cmd, sizeof(cmd), "ls -d %s/../nothere* 2>/dev/null", root);
	OK(system(cmd) != 0);
}

/* ---- moving, with long names ---- */

/* after a move: result, place on disk and in the CNID table */
static void moved(int got, const char *from, cnid_t id, cnid_t did,
		  const char *rel)
{
	const char *name = strrchr(rel, '/') ? strrchr(rel, '/') + 1 : rel;

	EQ(got, AFP_OK);
	OK(exists(rel));
	if (strcmp(from, rel) != 0)
		OK(!exists(from));
	OK(cnid_of(did, name) == id);
	OK(curdir != NULL);
}

static void t_move_short(void)
{
	basic();
	dirlookup(&V, A);
	age_cache();
	moved(moveto(ROOT, "f", A, "f"), "f", F, A, "A/f");
	age_cache();
	moved(moveto(A, "f", B, "g"), "A/f", F, B, "B/g");
}

static void t_move_folder(void)
{
	basic();
	dirlookup(&V, A);
	age_cache();
	moved(moveto(ROOT, "B", A, "B"), "B", B, A, "A/B");
}

static void t_move_long(void)
{
	cnid_t L;
	char m[64];

	basic();
	L = mkfile(ROOT, LONGNAME, "long");
	snprintf(m, sizeof(m), "%s", macname(L, LONGNAME));
	OK(strlen(m) <= 31);
	OK(strcmp(m, LONGNAME) != 0);
	dirlookup(&V, A);
	dirlookup(&V, B);
	age_cache();
	moved(moveto(ROOT, m, A, m), LONGNAME, L, A, "A/" LONGNAME);
	age_cache();
	moved(moveto(A, m, B, ""), "A/" LONGNAME, L, B, "B/" LONGNAME);
	age_cache();
	moved(moveto(B, m, ROOT, m), "B/" LONGNAME, L, ROOT, LONGNAME);
	STREQ(content(LONGNAME), "long");
}

static void t_move_long_rename(void)
{
	cnid_t L;

	basic();
	L = mkfile(ROOT, LONGNAME, "long");
	age_cache();
	moved(moveto(ROOT, macname(L, LONGNAME), A, "other.txt"), LONGNAME, L,
	      A, "A/other.txt");
}

static void t_move_long_same(void)
{
	cnid_t L;
	const char *m;

	basic();
	L = mkfile(A, "A/" LONGNAME, "long");
	m = macname(L, LONGNAME);
	dirlookup(&V, A);
	age_cache();
	moved(moveto(A, m, A, m), "A/" LONGNAME, L, A, "A/" LONGNAME);
	moved(moveto(A, m, A, "short.txt"), "A/" LONGNAME, L, A,
	      "A/short.txt");
}

static void t_move_long_folder(void)
{
	cnid_t L;
	const char *m;

	basic();
	L = mkfolder(ROOT, LONGNAME);
	m = macname(L, LONGNAME);
	dirlookup(&V, A);
	age_cache();
	moved(moveto(ROOT, m, A, m), LONGNAME, L, A, "A/" LONGNAME);
	age_cache();
	moved(moveto(A, m, B, ""), "A/" LONGNAME, L, B, "B/" LONGNAME);
}

static void t_move_long_exists(void)
{
	cnid_t L;
	const char *m;

	basic();
	L = mkfile(ROOT, LONGNAME, "one");
	mkfile(A, "A/" LONGNAME, "two");
	m = macname(L, LONGNAME);
	EQ(moveto(ROOT, m, A, m), AFPERR_EXIST);
	STREQ(content(LONGNAME), "one");
	STREQ(content("A/" LONGNAME), "two");
}

static void t_move_long_umlaut(void)
{
	static const char *n = "\303\204pfel \303\266 und viele weitere "
	    "Fr\303\274chte im Korb.txt";
	char rel[100];
	cnid_t L;
	const char *m;

	basic();
	L = mkfile(ROOT, n, "x");
	m = macname(L, n);
	snprintf(rel, sizeof(rel), "A/%s", n);
	moved(moveto(ROOT, m, A, m), n, L, A, rel);
}

/* a name that only looks like a mangled one */
static void t_move_not_mangled(void)
{
	cnid_t L;

	basic();
	L = mkfile(ROOT, "x#1F.txt", "x");
	moved(moveto(ROOT, "x#1F.txt", A, "x#1F.txt"), "x#1F.txt", L, A,
	      "A/x#1F.txt");
}

static void t_move_case(void)
{
	cnid_t L;

	basic();
	L = mkfile(A, "A/abc.txt", "x");
	moved(moveto(A, "abc.txt", A, "ABC.txt"), "A/abc.txt", L, A,
	      "A/ABC.txt");
}

/* a move doesn't change the mode */
static void t_move_mode(void)
{
	static const int modes[] = { 0644, 0600, 0755, 0640, 0444 };
	char name[30], dst[40], full[MAXPATHLEN + 40];
	int i, pass;

	basic();
	snprintf(full, sizeof(full), "%s/A", root);
	chmod(full, 0700);
	for (pass = 0; pass < 2; pass++) {
		for (i = 0; i < 5; i++) {
			snprintf(name, sizeof(name), "m%d%d", pass, i);
			snprintf(dst, sizeof(dst), "A/%s", name);
			snprintf(full, sizeof(full), "%s/%s", root, name);
			mkfile(ROOT, name, "x");
			EQ(setattr(ROOT, name, SetClear | BackupNeeded),
			   AFP_OK);
			chmod(full, modes[i]);
			EQ(moveto(ROOT, name, A, name), AFP_OK);
			EQ(mode_of(dst), modes[i]);
		}
		/* again without unix privileges */
		V.v_flags &= ~AFPVOL_UNIX_PRIV;
		V.v_ad_options = 0;
	}
}

static void t_damaged(void);

#define T(name) { #name, t_##name }
static const struct test tests[] = {
	T(createfile), T(createfile_open), T(createdir), T(delete),
	T(delete_inhibit), T(getparms), T(setparms_dates), T(setparms_finfo),
	T(attributes_file), T(attributes_folder), T(enumerate), T(forks),
	T(forks_inhibit), T(forks_deny), T(byterangelock), T(rename),
	T(move_errors), T(copyfile), T(exchangefiles), T(exchangefiles_open),
	T(fileids), T(comments), T(catsearch_name), T(catsearch_parent),
	T(catsearch_cdate), T(catsearch_mdate), T(catsearch_bdate),
	T(catsearch_neverbackedup), T(catsearch_attributes),
	T(catsearch_finfo), T(catsearch_length), T(catsearch_offspring),
	T(move_short), T(move_folder), T(move_long), T(move_long_rename),
	T(move_long_same), T(move_long_folder), T(move_long_exists),
	T(move_long_umlaut), T(move_not_mangled), T(move_case), T(move_mode),
	T(volinfo),
	/* from here on not used by t_damaged() */
	T(garbage), T(damaged),
	{ NULL, NULL }
};

/* all the tests above again, with damaged requests in between */
static void t_damaged(void)
{
	const char *s = getenv("AFPTEST_SEED");
	const char *r = getenv("AFPTEST_ROUNDS");
	int i, j, status, rounds = r ? atoi(r) : 5;
	unsigned seed = s ? strtoul(s, NULL, 0) : 1;

	alarm(rounds * 10 + 60);
	for (i = 0; i < rounds; i++, seed++) {
		for (j = 0; tests[j].func != t_garbage; j++) {
			status = run_damaged(tests[j].func, seed);
			if (status != 0)
				printf("  %s, seed %u: status 0x%x\n",
				       tests[j].name, seed, status);
			OK(status == 0);
		}
	}
}

int main(int argc, char **argv)
{
	return run_tests(argc, argv, tests);
}
