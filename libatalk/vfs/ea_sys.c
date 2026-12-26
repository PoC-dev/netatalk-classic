/*
  $Id: ea_sys.c,v 1.8 2010-04-13 08:05:06 franklahm Exp $
  Copyright (c) 2009 Frank Lahm <franklahm@gmail.com>

  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2 of the License, or
  (at your option) any later version.

  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.
*/

#include "config.h"

#include <unistd.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <fcntl.h>

#if HAVE_ATTR_XATTR_H
#include <attr/xattr.h>
#elif HAVE_SYS_XATTR_H
#endif


#ifdef HAVE_SYS_EXTATTR_H
#include <sys/extattr.h>
#endif

#include <atalk/adouble.h>
#include <atalk/ea.h>
#include <atalk/afp.h>
#include <atalk/logger.h>
#include <atalk/vfs.h>
#include <atalk/compat.h>

#ifndef ENOATTR
#define ENOATTR ENODATA
#endif


/**********************************************************************************
 * EA VFS funcs for storing EAs in nativa filesystem EAs
 **********************************************************************************/

/*
 * @brief Copy EAs
 *
 * @note Supports *at semantics, therfor switches back and forth between sfd and cwd
 */
int sys_ea_copyfile(VFS_FUNC_ARGS_COPYFILE)
{
	int ret = 0;
	int cwd = -1;
	ssize_t size;
	char *names = NULL, *end_names, *name, *value = NULL;
	unsigned int setxattr_ENOTSUP = 0;

	if (sfd != -1) {
		if ((cwd = open(".", O_RDONLY)) == -1) {
			LOG(log_error, logtype_afpd,
			    "sys_ea_copyfile: can't open cwd: %s",
			    strerror(errno));
			ret = -1;
			goto getout;
		}
	}

	if (sfd != -1) {
		if (fchdir(sfd) == -1) {
			LOG(log_error, logtype_afpd,
			    "sys_ea_copyfile: can't chdir to sfd: %s",
			    strerror(errno));
			ret = -1;
			goto getout;
		}
	}

	size = sys_listxattr(src, NULL, 0);
	if (size < 0) {
		if (errno != ENOSYS && errno != ENOTSUP) {
			ret = -1;
		}
		goto getout;
	}
	names = malloc(size + 1);
	if (names == NULL) {
		ret = -1;
		goto getout;
	}
	size = sys_listxattr(src, names, size);
	if (size < 0) {
		ret = -1;
		goto getout;
	} else {
		names[size] = '\0';
		end_names = names + size;
	}

	if (sfd != -1) {
		if (fchdir(cwd) == -1) {
			LOG(log_error, logtype_afpd,
			    "sys_ea_copyfile: can't chdir to cwd: %s",
			    strerror(errno));
			ret = -1;
			goto getout;
		}
	}

	for (name = names; name != end_names;
	     name = strchr(name, '\0') + 1) {
		void *old_value;

		/* check if this attribute shall be preserved */
		if (!*name)
			continue;

		if (sfd != -1) {
			if (fchdir(sfd) == -1) {
				LOG(log_error, logtype_afpd,
				    "sys_ea_copyfile: can't chdir to sfd: %s",
				    strerror(errno));
				ret = -1;
				goto getout;
			}
		}

		size = sys_getxattr(src, name, NULL, 0);
		if (size < 0) {
			ret = -1;
			continue;
		}
		value = realloc(old_value = value, size);
		if (size != 0 && value == NULL) {
			free(old_value);
			ret = -1;
		}
		size = sys_getxattr(src, name, value, size);
		if (size < 0) {
			ret = -1;
			continue;
		}

		if (sfd != -1) {
			if (fchdir(cwd) == -1) {
				LOG(log_error, logtype_afpd,
				    "sys_ea_copyfile: can't chdir to cwd: %s",
				    strerror(errno));
				ret = -1;
				goto getout;
			}
		}

		if (sys_setxattr(dst, name, value, size, 0) != 0) {
			if (errno == ENOTSUP)
				setxattr_ENOTSUP++;
			else {
				if (errno == ENOSYS) {
					ret = -1;
					/* no hope of getting any further */
					break;
				} else {
					ret = -1;
				}
			}
		}
	}
	if (setxattr_ENOTSUP) {
		errno = ENOTSUP;
		ret = -1;
	}

      getout:
	if (cwd != -1)
		close(cwd);

	free(value);
	free(names);

	if (ret == -1) {
		switch (errno) {
		case ENOENT:
			/* no attribute */
			break;
		case EACCES:
			LOG(log_debug, logtype_afpd,
			    "sys_ea_copyfile(%s, %s): error: %s", src, dst,
			    strerror(errno));
			return AFPERR_ACCESS;
		default:
			LOG(log_error, logtype_afpd,
			    "sys_ea_copyfile(%s, %s): error: %s", src, dst,
			    strerror(errno));
			return AFPERR_MISC;
		}
	}

	return AFP_OK;
}
