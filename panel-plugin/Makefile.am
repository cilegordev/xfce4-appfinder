if ENABLE_SEARCHBOX_PLUGIN

plugindir = $(libdir)/xfce4/panel/plugins
plugin_LTLIBRARIES = libsearchbox.la

libsearchbox_la_SOURCES = searchbox.c

libsearchbox_la_CFLAGS = \
	$(LIBXFCE4PANEL_CFLAGS) \
	$(GIO_UNIX_CFLAGS) \
	$(GTK_CFLAGS) \
	$(PLATFORM_CFLAGS)

libsearchbox_la_LDFLAGS = \
	-avoid-version \
	-module \
	$(PLATFORM_LDFLAGS)

libsearchbox_la_LIBADD = \
	$(LIBXFCE4PANEL_LIBS) \
	$(GIO_UNIX_LIBS) \
	$(GTK_LIBS)

desktopdir = $(datadir)/xfce4/panel/plugins
desktop_DATA = searchbox.desktop

endif

EXTRA_DIST = searchbox.c searchbox.desktop
