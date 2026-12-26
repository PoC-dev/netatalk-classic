# Makefile.am for test/
#
# "make check" needs no Mac, no root and no running daemons.

TESTS = test_afp $(SCRIPTS_TO_RUN)
SCRIPTS_TO_RUN = test_ad.sh test_dbd.sh test_megatron.sh

check_PROGRAMS = test_afp
EXTRA_DIST = lib.sh $(SCRIPTS_TO_RUN)

AM_TESTS_ENVIRONMENT = top_builddir=$(top_builddir); export top_builddir;

# afpd without main.c and volume.c; afptest.c includes the latter
afpd = ../src/afpd/afpd-
AFPD_OBJS = \
	$(afpd)afp_asp.$(OBJEXT) $(afpd)afp_config.$(OBJEXT) \
	$(afpd)afp_options.$(OBJEXT) $(afpd)afp_util.$(OBJEXT) \
	$(afpd)afprun.$(OBJEXT) $(afpd)appl.$(OBJEXT) $(afpd)auth.$(OBJEXT) \
	$(afpd)catsearch.$(OBJEXT) $(afpd)desktop.$(OBJEXT) \
	$(afpd)dircache.$(OBJEXT) $(afpd)directory.$(OBJEXT) \
	$(afpd)enumerate.$(OBJEXT) $(afpd)file.$(OBJEXT) \
	$(afpd)filedir.$(OBJEXT) $(afpd)fork.$(OBJEXT) \
	$(afpd)gettok.$(OBJEXT) $(afpd)hash.$(OBJEXT) \
	$(afpd)mangle.$(OBJEXT) $(afpd)messages.$(OBJEXT) \
	$(afpd)ofork.$(OBJEXT) $(afpd)status.$(OBJEXT) \
	$(afpd)switch.$(OBJEXT) $(afpd)uam.$(OBJEXT) $(afpd)unix.$(OBJEXT)

noinst_HEADERS = afptest.h

test_afp_SOURCES = afptest.c test_afp.c
test_afp_CPPFLAGS = -I$(top_srcdir)/include -I$(top_srcdir)/sys \
	-I$(top_srcdir)/src/afpd \
	-DAPPLCNAME -DSERVERTEXT=\"/nonexistent/\" \
	-D_PATH_AFPDDEFVOL=\"/nonexistent\" -D_PATH_AFPDSYSVOL=\"/nonexistent\"
test_afp_LDADD = $(AFPD_OBJS) \
	$(top_builddir)/libatalk/cnid/libcnid.la \
	$(top_builddir)/libatalk/libatalk.la \
	@LIBADD_DL@ @PTHREAD_LIBS@
test_afp_LDFLAGS = -export-dynamic

if USE_BDB
check_PROGRAMS += t_ad

t_ad_SOURCES = t_ad_mv.c
t_ad_CPPFLAGS = -I$(top_srcdir)/include -I$(top_srcdir)/sys \
	-I$(top_srcdir)/bin/ad -D_PATH_AD=\"$(abs_builddir)/t_ad\"
ad = ../bin/ad/ad-
t_ad_LDADD = $(ad)ad.$(OBJEXT) $(ad)ad_find.$(OBJEXT) $(ad)ad_util.$(OBJEXT) \
	$(ad)ad_ls.$(OBJEXT) $(ad)ad_cp.$(OBJEXT) $(ad)ad_rm.$(OBJEXT) \
	$(top_builddir)/libatalk/cnid/libcnid.la \
	$(top_builddir)/libatalk/libatalk.la
endif

if BUILD_DBD_DAEMON
check_PROGRAMS += t_cnid_metad

t_cnid_metad_SOURCES = t_cnid_metad.c
t_cnid_metad_CPPFLAGS = -I$(top_srcdir)/include -I$(top_srcdir)/sys \
	-I$(top_srcdir)/src/cnid_dbd @BDB_CFLAGS@ \
	-D_PATH_CNID_DBD=\"$(abs_top_builddir)/src/cnid_dbd/cnid_dbd\"
t_cnid_metad_LDADD = ../src/cnid_dbd/usockfd.$(OBJEXT) \
	../src/cnid_dbd/db_param.$(OBJEXT) \
	$(top_builddir)/libatalk/libatalk.la
endif
