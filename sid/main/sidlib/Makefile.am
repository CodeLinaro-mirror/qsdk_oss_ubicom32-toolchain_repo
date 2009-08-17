## Process this with automake to create Makefile.in

## FIXME: Work around apparent bug in automake.
INTLLIBS = @INTLLIBS@
INTLLIBS_INSTALL = @INTLLIBS_INSTALL@
EXTRA_LTLIBRARIES = 

AUTOMAKE_OPTIONS = foreign
SUBDIRS = @cpu_subdirs@ testsuite .
ACLOCAL_AMFLAGS = -I $(srcdir)/../../config

INCLUDESBFD = -I../../../bfd -I$(srcdir)/../../../include
INCLUDES = -I. -I.. @cpu_incl@ -I../../include -I$(srcdir)/../../include $(INCLUDESBFD)

CXXFLAGS=
TOP_CXXFLAGS=$(CXXFLAGS)
AM_CXXFLAGS=$(TOP_CXXFLAGS)
AM_MAKEFLAGS= "TOP_CXXFLAGS=$(TOP_CXXFLAGS)"
MAKEOVERRIDES=

LIBIBERTY = -L../../../libiberty -liberty

## Must declare component dir variable then include list of component libs
component = ../../component
#include $(srcdir)/../../config/Makefile.complibs

# libsidcpu.la MUST be installed, otherwise the -rpath argument will not be passed to libtool which generates a broken libsidcpu.la
#noinst_LTLIBRARIES = libsidcpu.la
#pkglib_LTLIBRARIES = libsid.la $(INTLLIBS_INSTALL)
pkglib_LTLIBRARIES = libsidcpu.la libsid.la $(INTLLIBS_INSTALL)

libsidcpu_la_SOURCES = simwcpu.cxx cfgroot_interface.cxx
libsidcpu_la_LDFLAGS = -module -no-undefined
libsidcpu_la_LIBADD = @cpu_libs@ $(INTLLIBS) $(LIBIBERTY)
libsidcpu_la_DEPENDENCIES = @cpu_libs@

libsid_la_SOURCES = sidlib.cxx
libsid_la_DEPENDENCIES = $(COMP_LIBS) libsidcpu.la sidlib.cxx
libsid_la_LIBADD =
libsid_la_LDFLAGS = -export-dynamic -static -export-symbols-regex '[a-zA-Z0-9]*_library$$' $(DLPREOPEN_COMP_LIBS) -dlpreopen libsidcpu.la

if HAVE_EXTERNAL_INTLLIB
$(INTLLIBS_INSTALL): @INTLLIBS_EXTERNAL@
	cp @INTLLIBS_EXTERNAL@ $(INTLLIBS_INSTALL)

endif

install-exec-local: libtool
	$(mkinstalldirs) $(DESTDIR)$(bindir)
	$(INSTALL_PROGRAM) libtool $(DESTDIR)$(bindir)/sidlibtool
          
