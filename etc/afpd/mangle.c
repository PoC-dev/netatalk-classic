/* 
 * Copyright (c) 2002. Joe Marcus Clarke (marcus@marcuscom.com)
 * All Rights Reserved.  See COPYRIGHT.
 *
 * mangle, demangle (filename):
 * mangle or demangle filenames if they are greater than the max allowed
 * characters for a given version of AFP.
 */

#include "config.h"

#include <stdio.h>
#include <ctype.h>

#include <atalk/util.h>
#include <atalk/bstradd.h>

#include "mangle.h"
#include "desktop.h"


#define hextoint( c )   ( isdigit( c ) ? c - '0' : c + 10 - 'A' )
#define isuxdigit(x)    (isdigit(x) || (isupper(x) && isxdigit(x)))

static size_t mangle_extension(const struct vol *vol, const char *uname,
			       char *extension, charset_t charset)
{
	char *p = strrchr(uname, '.');

	if (p && p != uname) {
		u_int16_t flags = CONV_FORCE | CONV_UNESCAPEHEX;
		size_t len = convert_charset(vol->v_volcharset, charset,
					     vol->v_maccharset, p,
					     strlen(p),
					     extension, MAX_EXT_LENGTH,
					     &flags);

		if (len != (size_t) -1)
			return len;
	}
	return 0;
}

/* -------------------------------------------------------
*/
char *demangle(const struct vol *vol, char *mfilename, cnid_t did)
{
	char *t;
	char *u_name;
	u_int32_t id, file_id;
	static char buffer[12 + MAXPATHLEN + 1];
	int len = 12 + MAXPATHLEN + 1;
	struct dir *dir;

	id = file_id = 0;

	t = strchr(mfilename, MANGLE_CHAR);
	if (t == NULL) {
		return mfilename;
	}
	/* may be a mangled filename */
	t++;
	if (*t == '0') {	/* can't start with a 0 */
		return mfilename;
	}
	while (isuxdigit(*t)) {
		id = (id * 16) + hextoint(*t);
		t++;
	}
	if ((*t != 0 && *t != '.') || strlen(t) > MAX_EXT_LENGTH
	    || id < 17) {
		return mfilename;
	}

	file_id = id = htonl(id);

	/* is it a dir?, there's a conflict with pre OSX 'trash #2'  */
	if ((dir = dirlookup(vol, id))) {
		if (dir->d_pdid != did) {
			/* not in the same folder, there's a race with outdate cache
			 * but we have to live with it, hopefully client will recover
			 */
			return mfilename;
		}
		/* it's not from cname so mfilename and dir must be the same */
		if (strcmp(cfrombstr(dir->d_m_name), mfilename) == 0) {
			return cfrombstr(dir->d_u_name);
		}
	} else if (NULL !=
		   (u_name = cnid_resolve(vol->v_cdb, &id, buffer, len))) {
		if (id != did) {
			return mfilename;
		}
		/* convert back to mac name and check it's the same */
		t = utompath(vol, u_name, file_id, utf8_encoding());
		if (!strcmp(t, mfilename)) {
			return u_name;
		}
	}

	return mfilename;
}

/* -------------------------------------------------------
   FIXME !!!

   Early Mac OS X (10.0-10.4.?) had the limitation up to 255 Byte.
   Current implementation is:
      volcharset -> UTF16-MAC -> truncated 255 UTF8-MAC

   Recent Mac OS X (10.4.?-) don't have this limitation.
   Desirable implementation is:
      volcharset -> truncated 510 UTF16-MAC -> UTF8-MAC

   ------------------------
   with utf8 filename not always round trip
   filename   mac filename too long or first chars if unmatchable chars.
   uname      unix filename 
   id         file/folder ID or 0
*/
char *mangle(const struct vol *vol, char *filename, size_t filenamelen,
	     char *uname, cnid_t id, int flags)
{
	char *m = NULL;
	static char mfilename[MAXPATHLEN];	/* way > maxlen */
	char mangle_suffix[MANGLE_LENGTH + 1];
	char ext[MAX_EXT_LENGTH + 2];	/* for convert_charset dest_len parameter +2 */
	size_t ext_len;
	size_t maxlen;
	int k;

	maxlen = (flags & 2) ? UTF8FILELEN_EARLY : MACFILELEN;	/* was vol->max_filename */
	/* Do we really need to mangle this filename? */
	if (!(flags & 1) && filenamelen <= maxlen) {
		return filename;
	}

	if (!id) {
		/* we don't have the file id! only catsearch call mangle with id == 0 */
		return NULL;
	}
	/* First, attempt to locate a file extension. */
	ext_len =
	    mangle_extension(vol, uname, ext,
			     (flags & 2) ? CH_UTF8_MAC : vol->
			     v_maccharset);
	m = mfilename;
	k = sprintf(mangle_suffix, "%c%X", MANGLE_CHAR, ntohl(id));

	if (filenamelen + k + ext_len > maxlen) {
		u_int16_t opt = CONV_FORCE | CONV_UNESCAPEHEX;
		size_t n = convert_charset(vol->v_volcharset,
					   (flags & 2) ? CH_UTF8_MAC :
					   vol->v_maccharset,
					   vol->v_maccharset, uname,
					   strlen(uname),
					   m, maxlen - k - ext_len, &opt);
		m[n != (size_t) -1 ? n : 0] = 0;
	} else {
		strlcpy(m, filename, filenamelen + 1);
	}
	if (*m == 0) {
		strcat(m, "???");
	}
	strcat(m, mangle_suffix);
	if (ext_len) {
		strncat(m, ext, ext_len);
	}

	return m;
}
