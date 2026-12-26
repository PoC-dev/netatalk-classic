/*
 * Test bench for afpd's AFP commands: a scratch volume, a CNID table in memory
 * and functions to build requests and read replies. No network, no root, no
 * running daemons.
 */
#ifndef AFPTEST_H
#define AFPTEST_H

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/param.h>
#include <sys/stat.h>
#include <arpa/inet.h>

#include <atalk/adouble.h>
#include <atalk/afp.h>
#include <atalk/asp.h>
#include <atalk/cnid.h>
#include <atalk/globals.h>
#include <atalk/logger.h>
#include <atalk/vfs.h>
#include <atalk/volume.h>

#include "../src/afpd/volume.h"
#include "../src/afpd/dircache.h"
#include "../src/afpd/mangle.h"
#include "../src/afpd/filedir.h"
#include "../src/afpd/desktop.h"
#include "../src/afpd/fork.h"
#include "../src/afpd/file.h"
#include "../src/afpd/directory.h"
#include "../src/afpd/switch.h"

#include <stdarg.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/wait.h>
#include <atalk/unicode.h>

#define ROOT		DIRDID_ROOT	/* network byte order */
#define LONGNAME	"this file has a very long name with more than 30 characters.txt"

struct test {
	const char *name;
	void (*func)(void);
};

extern struct vol V;
extern AFPObj obj;
extern char root[MAXPATHLEN];

/* request being built, reply of the last command */
extern unsigned char req[2048], rep[ASP_DATASIZ];
extern size_t reqlen, replen;
extern size_t slack;		/* readable bytes behind the request */

/* data for FPWrite */
extern const char *wrdata;
extern size_t wrlen;

/* build a request */
void begin(int cmd, int flag);	/* command and the byte after it */
void vid(void);			/* volume ID */
void p8(unsigned v);
void p16(unsigned v);		/* host byte order */
void p32(uint32_t v);		/* host byte order */
void pid(cnid_t v);		/* IDs are in network byte order already */
void path(const char *macname);	/* long name; ':' separates folders */
void even(void);
int call(void);			/* returns the AFP result */

/* read the reply */
uint16_t r16(size_t off);
uint32_t r32(size_t off);

/* fixture */
cnid_t mkfile(cnid_t did, const char *rel, const char *data);
cnid_t mkfolder(cnid_t did, const char *rel);
const char *macname(cnid_t id, const char *uname);
cnid_t cnid_of(cnid_t did, const char *name);
int exists(const char *rel);
int mode_of(const char *rel);
const char *content(const char *rel);
void age_cache(void);		/* directory cache entries look at ctime */

/* checks */
extern int failures, checks;
#define OK(cond) check((cond) != 0, __LINE__, #cond)
#define EQ(got, want) check_eq((long)(got), (long)(want), __LINE__, #got)
#define STREQ(got, want) check_str((got), (want), __LINE__, #got)
void check(int ok, int line, const char *what);
void check_eq(long got, long want, int line, const char *what);
void check_str(const char *got, const char *want, int line, const char *what);

/*
 * Runs a test on a volume of its own with a damaged copy of every request sent
 * before the real one. Returns the wait status: 0 if afpd survived it.
 */
int run_damaged(void (*func)(void), unsigned seed);

int run_tests(int argc, char **argv, const struct test *tests);

#endif
