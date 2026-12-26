/* Test bench for afpd's AFP commands, see afptest.h */

#include "config.h"

/* for its static variables */
#include "../src/afpd/volume.c"
#include "afptest.h"

unsigned char nologin = 0;
int debug = 0;
struct afp_options default_options;

struct vol V;
AFPObj obj;
char root[MAXPATHLEN];
unsigned char req[2048], rep[ASP_DATASIZ];
size_t reqlen, replen, slack;
const char *wrdata = "";
size_t wrlen;
int failures, checks;
static int damaging;

/* ---- CNID table ---- */

static struct {
	cnid_t did;
	ino_t ino;
	char name[MAXPATHLEN + 1];
} T[300];
static unsigned nT = 17;	/* first free ID, like the real one */

static cnid_t t_get(struct _cnid_db *db _U_, const cnid_t did, char *name,
		    const size_t len)
{
	unsigned i;

	for (i = 17; i < nT; i++)
		if (T[i].did == did && strlen(T[i].name) == len
		    && memcmp(T[i].name, name, len) == 0)
			return htonl(i);
	return CNID_INVALID;
}

static cnid_t t_add(struct _cnid_db *db, const struct stat *st,
		    const cnid_t did, const char *name, const size_t len,
		    cnid_t hint _U_)
{
	cnid_t id = t_get(db, did, (char *) name, len);

	if (id != CNID_INVALID)
		return id;
	if (nT >= sizeof(T) / sizeof(T[0]) || len > MAXPATHLEN)
		abort();
	T[nT].did = did;
	T[nT].ino = st->st_ino;
	memcpy(T[nT].name, name, len);
	T[nT].name[len] = 0;
	return htonl(nT++);
}

static cnid_t t_lookup(struct _cnid_db *db, const struct stat *st _U_,
		       const cnid_t did, char *name, const size_t len)
{
	return t_get(db, did, name, len);
}

static char *t_resolve(struct _cnid_db *db _U_, cnid_t *id, void *buf,
		       size_t len _U_)
{
	unsigned i = ntohl(*id);

	if (i < 17 || i >= nT || T[i].did == 0)
		return NULL;
	*id = T[i].did;
	strcpy(buf, T[i].name);
	return buf;
}

static int t_update(struct _cnid_db *db _U_, const cnid_t id,
		    const struct stat *st, const cnid_t did, char *name,
		    const size_t len)
{
	unsigned i = ntohl(id);

	if (i < 17 || i >= nT)
		return -1;
	T[i].did = did;
	T[i].ino = st->st_ino;
	memcpy(T[i].name, name, len);
	T[i].name[len] = 0;
	return 0;
}

static int t_delete(struct _cnid_db *db _U_, cnid_t id)
{
	unsigned i = ntohl(id);

	if (i >= 17 && i < nT)
		T[i].did = 0;
	return 0;
}

static struct _cnid_db DB = {
	.flags = CNID_FLAG_PERSISTENT,
	.cnid_add = t_add, .cnid_get = t_get, .cnid_lookup = t_lookup,
	.cnid_resolve = t_resolve, .cnid_update = t_update,
	.cnid_delete = t_delete
};

cnid_t cnid_of(cnid_t did, const char *name)
{
	return t_get(&DB, did, (char *) name, strlen(name));
}

/* ---- requests and replies ---- */

void begin(int cmd, int flag)
{
	memset(req, 0, sizeof(req));
	reqlen = 0;
	p8(cmd);
	p8(flag);
}

void p8(unsigned v)
{
	req[reqlen++] = v;
}

void p16(unsigned v)
{
	p8(v >> 8 & 0xff);
	p8(v & 0xff);
}

void p32(uint32_t v)
{
	p16(v >> 16);
	p16(v & 0xffff);
}

void pid(cnid_t v)
{
	p32(ntohl(v));
}

void vid(void)
{
	p16(ntohs(V.v_vid));
}

void path(const char *name)
{
	size_t i, len = strlen(name);

	p8(2);			/* long names */
	p8(len);
	for (i = 0; i < len; i++)
		p8(name[i] == ':' ? 0 : name[i]);
}

void even(void)
{
	if (reqlen & 1)
		p8(0);
}

static int send_request(void)
{
	int ret;

	replen = sizeof(rep);
	memset(rep, 0xAA, sizeof(rep));
	afp_errno = 0;
	if (postauth_switch[req[0]] == NULL) {
		replen = 0;
		return AFPERR_NOOP;
	}
	/* a copy of its own size, so that a memory checker sees overruns */
	{
		char *copy = malloc(reqlen + slack);

		memset(copy, 0x55, reqlen + slack);
		memcpy(copy, req, reqlen);
		ret = postauth_switch[req[0]](&obj, copy, reqlen,
					      (char *) rep, &replen);
		free(copy);
	}
	dir_free_invalid_q();
	return ret;
}

static void send_damaged(void)
{
	static unsigned char saved[sizeof(req)];
	size_t savedlen = reqlen, pos;
	int n;

	memcpy(saved, req, sizeof(req));
	for (n = random() % 4; n >= 0; n--) {
		pos = 1 + random() % (reqlen - 1);
		switch (random() % 5) {
		case 0:
			req[pos] = random();
			break;
		case 1:
			req[pos] = 0;
			break;
		case 2:
			req[pos] = 0xff;
			break;
		case 3:
			req[pos] ^= 1 << random() % 8;
			break;
		case 4:
			req[pos] += random() % 2 ? 1 : -1;
			break;
		}
	}
	if (random() % 8 == 0)
		reqlen = 2 + random() % (reqlen - 1);
	if (getenv("AFPTEST_VERBOSE")) {
		for (pos = 0; pos < reqlen; pos++)
			fprintf(stderr, "%s%02x", pos ? " " : "damaged: ",
				req[pos]);
		fprintf(stderr, "\n");
	}
	send_request();
	memcpy(req, saved, sizeof(req));
	reqlen = savedlen;
}

int call(void)
{
	if (damaging)
		send_damaged();
	return send_request();
}

uint16_t r16(size_t off)
{
	return rep[off] << 8 | rep[off + 1];
}

uint32_t r32(size_t off)
{
	return (uint32_t) r16(off) << 16 | r16(off + 2);
}

/* FPWrite fetches its data over ASP: hand out ours instead */
int asp_wrtcont(ASP asp _U_, char *buf, size_t *buflen)
{
	*buflen = wrlen;
	memcpy(buf, wrdata, wrlen);
	return 0;
}

/* ---- fixture ---- */

static void setup(void)
{
	struct stat st;
	const char *tmp = *root ? root : getenv("TMPDIR");
	char dir[MAXPATHLEN / 2];

	/* run_damaged() puts its volumes into the one of the test */
	if (tmp == NULL)
		tmp = "/tmp";
	if (strlen(tmp) >= sizeof(dir)) {
		fprintf(stderr, "TMPDIR is too long\n");
		exit(99);
	}
	strcpy(dir, tmp);
	snprintf(root, sizeof(root), "%s/afptest.XXXXXX", dir);
	if (mkdtemp(root) == NULL || chmod(root, 0755) != 0
	    || chdir(root) != 0) {
		perror(root);
		exit(99);
	}
	umask(022);
	setuplog("default log_error /dev/stderr");

	dircache_init(8192);
	V.v_vid = htons(1);
	V.v_flags = AFPVOL_OPEN | AFPVOL_USEDOTS | AFPVOL_UNIX_PRIV;
	V.v_path = root;
	V.v_localname = "test";
	V.v_adouble = AD_VERSION2;
	V.v_vfs_ea = AFPVOL_EA_NONE;
	V.v_cdb = &DB;
	V.v_cnidscheme = "test";
	V.v_umask = 022;
	V.v_volcodepage = strdup("UTF8");
	V.v_maccodepage = strdup("MAC_ROMAN");
	V.v_ad_options = ADVOL_UNIXPRIV;
	V.v_mtou_flags = CONV_ESCAPEHEX;
	V.v_utom_flags = CONV_IGNORE | CONV_UNESCAPEHEX;
	obj.options.maccodepage = "MAC_ROMAN";
	obj.options.unixcodepage = "UTF8";
	default_options.umask = 022;
	afp_version = 22;
	if (volume_codepage(&obj, &V) != 0)
		abort();
	convert_string_allocate(CH_UTF8, CH_UCS2, "test", 4,
				(char **) &V.v_macname);
	initvol_vfs(&V);
	if (stat(root, &st) != 0)
		abort();
	V.v_root = dir_new("test", strrchr(root, '/') + 1, &V, DIRDID_ROOT_PARENT, DIRDID_ROOT,
			   bfromcstr(root), &st);
	Volumes = &V;
	curdir = V.v_root;
}

/* a damaged request may have been carried out and be in the way */
static void broken(const char *what)
{
	if (damaging)
		_exit(0);
	perror(what);
	exit(99);
}

static cnid_t reg(cnid_t did, const char *full, const char *rel)
{
	const char *name = strrchr(rel, '/');
	struct stat st;

	name = name ? name + 1 : rel;
	if (stat(full, &st) != 0)
		broken(full);
	return t_add(&DB, &st, did, name, strlen(name), 0);
}

cnid_t mkfile(cnid_t did, const char *rel, const char *data)
{
	char full[2 * MAXPATHLEN];
	FILE *f;

	snprintf(full, sizeof(full), "%s/%s", root, rel);
	if ((f = fopen(full, "w")) == NULL)
		broken(full);
	fputs(data, f);
	fclose(f);
	return reg(did, full, rel);
}

cnid_t mkfolder(cnid_t did, const char *rel)
{
	char full[2 * MAXPATHLEN];

	snprintf(full, sizeof(full), "%s/%s", root, rel);
	if (mkdir(full, 0755) != 0)
		broken(full);
	return reg(did, full, rel);
}

/* the name the Mac sees, mangled if it is too long */
const char *macname(cnid_t id, const char *uname)
{
	static char buf[4][64];
	static int k;

	k = (k + 1) & 3;
	snprintf(buf[k], sizeof(buf[k]), "%s",
		 utompath(&V, (char *) uname, id));
	return buf[k];
}

int exists(const char *rel)
{
	char full[2 * MAXPATHLEN];
	struct stat st;

	snprintf(full, sizeof(full), "%s/%s", root, rel);
	return lstat(full, &st) == 0;
}

int mode_of(const char *rel)
{
	char full[2 * MAXPATHLEN];
	struct stat st;

	snprintf(full, sizeof(full), "%s/%s", root, rel);
	return stat(full, &st) == 0 ? (int) (st.st_mode & 07777) : -1;
}

const char *content(const char *rel)
{
	static char buf[4096];
	char full[2 * MAXPATHLEN];
	FILE *f;
	size_t n;

	snprintf(full, sizeof(full), "%s/%s", root, rel);
	if ((f = fopen(full, "r")) == NULL)
		return "(missing)";
	n = fread(buf, 1, sizeof(buf) - 1, f);
	buf[n] = 0;
	fclose(f);
	return buf;
}

void age_cache(void)
{
	if (!damaging)
		sleep(2);
}

/* ---- checks ---- */

void check(int ok, int line, const char *what)
{
	checks++;
	if (!ok && !damaging) {
		failures++;
		printf("  line %d: %s\n", line, what);
	}
}

void check_eq(long got, long want, int line, const char *what)
{
	checks++;
	if (got != want && !damaging) {
		failures++;
		printf("  line %d: %s is %ld (0x%lx), expected %ld (0x%lx)\n",
		       line, what, got, got, want, want);
	}
}

void check_str(const char *got, const char *want, int line, const char *what)
{
	checks++;
	if (strcmp(got, want) != 0 && !damaging) {
		failures++;
		printf("  line %d: %s is \"%s\", expected \"%s\"\n", line,
		       what, got, want);
	}
}

static void cleanup(void)
{
	char cmd[2 * MAXPATHLEN + 40];

	snprintf(cmd, sizeof(cmd), "chmod -R u+rwX %s; rm -rf %s", root, root);
	if (chdir("/") != 0 || system(cmd) != 0)
		failures++;
}

int run_damaged(void (*func)(void), unsigned seed)
{
	/* a damaged length must not fill the disk */
	const struct rlimit limit = { 1 << 20, 1 << 20 };
	char cmd[2 * MAXPATHLEN + 40];
	pid_t pid;
	int status;

	fflush(stdout);
	if ((pid = fork()) < 0)
		return -1;
	if (pid == 0) {
		alarm(20);
		signal(SIGXFSZ, SIG_IGN);
		setrlimit(RLIMIT_FSIZE, &limit);
		setup();
		srandom(seed);
		damaging = 1;
		slack = ASP_DATAMAXSIZ;	/* see struct ASP */
		func();
		_exit(0);
	}
	waitpid(pid, &status, 0);
	/* the next one needs the space */
	snprintf(cmd, sizeof(cmd), "chmod -R u+rwX %s; rm -rf %s/afptest.*",
		 root, root);
	if (system(cmd) != 0)
		return -1;
	return status;
}

/*
 * Every test runs in a process and on a volume of its own, all at the same
 * time. An argument selects tests by a part of their names; the volume is then
 * kept for a look.
 */
int run_tests(int argc, char **argv, const struct test *tests)
{
	struct { pid_t pid; FILE *out; } run[200];
	int i, n, c, status, bad = 0, total = 0;

	setvbuf(stdout, NULL, _IOLBF, 0);
	for (n = 0; tests[n].name; n++) {
		run[n].pid = 0;
		if (argc > 1 && strstr(tests[n].name, argv[1]) == NULL)
			continue;
		if ((run[n].out = tmpfile()) == NULL
		    || (run[n].pid = fork()) < 0) {
			perror("run_tests");
			return 99;
		}
		if (run[n].pid == 0) {
			/* the log opens it once more */
			fcntl(fileno(run[n].out), F_SETFL, O_APPEND);
			dup2(fileno(run[n].out), 1);
			dup2(fileno(run[n].out), 2);
			alarm(60);
			setup();
			tests[n].func();
			if (argc > 1) {
				printf("  volume: %s\n", root);
			} else {
				cleanup();
			}
			fflush(stdout);
			_exit(failures ? 1 : 0);
		}
	}
	for (i = 0; i < n; i++) {
		if (run[i].pid == 0)
			continue;
		waitpid(run[i].pid, &status, 0);
		total++;
		if (status != 0)
			bad++;
		printf("%s %s", status == 0 ? "ok  " : "FAIL", tests[i].name);
		if (WIFSIGNALED(status))
			printf(" (killed by signal %d)", WTERMSIG(status));
		printf("\n");
		rewind(run[i].out);
		while ((status != 0 || argc > 1)
		       && (c = getc(run[i].out)) != EOF)
			putchar(c);
		fclose(run[i].out);
	}
	printf("%d tests, %d failed\n", total, bad);
	return bad ? 1 : 0;
}
