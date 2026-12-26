
# Makefile.am for libatalk/

SUBDIRS = adouble asp atp bstring cnid nbp netddp util unicode vfs

lib_LTLIBRARIES = libatalk.la

libatalk_la_SOURCES = dummy.c

libatalk_la_LIBADD  = \
	adouble/libadouble.la	\
	asp/libasp.la		\
	atp/libatp.la		\
	bstring/libbstring.la \
	nbp/libnbp.la		\
	netddp/libnetddp.la \
	unicode/libunicode.la \
	util/libutil.la		\
	vfs/libvfs.la

libatalk_la_DEPENDENCIES = \
	adouble/libadouble.la	\
	asp/libasp.la		\
	atp/libatp.la		\
	bstring/libbstring.la \
	nbp/libnbp.la		\
	netddp/libnetddp.la \
	unicode/libunicode.la \
	util/libutil.la		\
	vfs/libvfs.la

libatalk_la_LDFLAGS = -static
