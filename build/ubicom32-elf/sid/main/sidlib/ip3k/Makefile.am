## Process this with automake to create Makefile.in

AUTOMAKE_OPTIONS = foreign
ACLOCAL_AMFLAGS = -I $(srcdir)/../../../config

noinst_LTLIBRARIES = libsidip3k.la

BFDINCLUDES =  -I../../../../bfd -I$(srcdir)/../../../../include
INCLUDES = -I$(srcdir) -I$(srcdir)/.. -I$(srcdir)/../../../include -I../../../include $(BFDINCLUDES)
CXXFLAGS = -g

include_HEADERS = ip3ksid.h

libsidip3k_la_SOURCES = ip3kcpu.cxx ip3kmainplustimer.cxx ip3ksid.h
libsidip3k_la_LDFLAGS =

install-data-local: ip3ksidlib.txt
	$(mkinstalldirs) $(pkgdatadir)
	$(INSTALL_DATA) $(srcdir)/ip3ksidlib.txt $(DESTDIR)$(pkgdatadir)/ip3ksidlib.txt
