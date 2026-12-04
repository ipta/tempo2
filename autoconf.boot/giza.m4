# Native Giza dependency for gplk; no PGPLOT compatibility libraries are used.
AC_DEFUN([TEMPO2_LIB_GIZA], [
  AC_ARG_WITH([giza],
    [AS_HELP_STRING([--with-giza@<:@=PREFIX@:>@],
      [build native Giza gplk (auto-detected by default; --without-giza disables gplk)])],
    [], [with_giza=auto])
  AC_ARG_VAR([GIZA_CFLAGS], [C/C++ compiler flags for native Giza])
  AC_ARG_VAR([GIZA_LIBS], [linker flags for native Giza (normally -lgiza)])
  AC_ARG_ENABLE([gplk-x11-resize],
    [AS_HELP_STRING([--disable-gplk-x11-resize],
      [omit gplk's optional X11 resize observer (default: auto-detect)])],
    [], [enable_gplk_x11_resize=auto])
  AS_CASE([$enable_gplk_x11_resize], [auto|yes|no], [],
    [AC_MSG_ERROR([--enable-gplk-x11-resize accepts yes, no or auto])])
  AC_ARG_VAR([GPLK_X11_CFLAGS], [compiler flags for gplk's optional X11 resize observer])
  AC_ARG_VAR([GPLK_X11_LIBS], [linker flags for gplk's optional X11 resize observer])
  AC_PATH_TOOL([PKG_CONFIG], [pkg-config], [no])

  have_giza=no
  AS_IF([test "x$with_giza" != xno], [
    AS_CASE([$with_giza],
      [auto|yes], [
        AS_IF([test "x$PKG_CONFIG" != xno && $PKG_CONFIG --exists giza], [
          AS_IF([test -z "$GIZA_CFLAGS"], [GIZA_CFLAGS=`$PKG_CONFIG --cflags giza`])
          AS_IF([test -z "$GIZA_LIBS"], [GIZA_LIBS=`$PKG_CONFIG --libs giza`])
        ])
      ], [
        AS_IF([test -z "$GIZA_CFLAGS"], [GIZA_CFLAGS="-I$with_giza/include"])
        AS_IF([test -z "$GIZA_LIBS"], [GIZA_LIBS="-L$with_giza/lib -lgiza"])
      ])
    AS_IF([test -z "$GIZA_LIBS"], [GIZA_LIBS="-lgiza"])
    giza_save_CPPFLAGS="$CPPFLAGS"
    giza_save_LIBS="$LIBS"
    CPPFLAGS="$CPPFLAGS $GIZA_CFLAGS"
    LIBS="$GIZA_LIBS $LIBS"
    AC_LANG_PUSH([C++])
    AC_MSG_CHECKING([for the native Giza API])
    AC_LINK_IFELSE([AC_LANG_PROGRAM([[
      extern "C" {
      #include <giza.h>
      }
      static void motion(double *, double *, int *) {}
    ]], [[
      giza_open_device("/null", "gplk");
      giza_set_colour_palette(GIZA_COLOUR_PALETTE_PGPLOT);
      giza_axis_float("NTS", 0, 0, 1, 1, 0, 1, 0, 0, 0.5, 0, 0.5, 0, 0);
      // Check newer native calls used by gplk, not just device opening. An
      // older/partial Giza must be skipped during auto-detection, not enabled
      // here only to fail when compiling the plugin or its renderer tests.
      giza_set_motion_callback(motion);
      giza_end_motion_callback();
      giza_rectangle_rounded_float(0, 1, 0, 1, 0.1f);
      giza_set_colour_representation_alpha(2, 1, 0, 0, 0.5);
      double x = 0, y = 0;
      giza_points(1, &x, &y, 16);
      int buffering;
      giza_get_buffering(&buffering);
      giza_close_devices();
    ]])], [have_giza=yes], [have_giza=no])
    AC_MSG_RESULT([$have_giza])
    AC_LANG_POP([C++])
    CPPFLAGS="$giza_save_CPPFLAGS"
    LIBS="$giza_save_LIBS"
    AS_IF([test "x$have_giza" != xyes && test "x$with_giza" != xauto], [
      AC_MSG_ERROR([native Giza requested but not linkable; set GIZA_CFLAGS and GIZA_LIBS or use --with-giza=PREFIX])
    ])
  ])
  AM_CONDITIONAL([HAVE_GIZA], [test "x$have_giza" = xyes])
  # Older Giza X11 cursor loops block until a key/mouse event. Observe window
  # sizes on a separate connection and wake idle input without refitting.
  GPLK_RESIZE_CFLAGS=""
  GPLK_RESIZE_LIBS=""
  have_gplk_x11_resize=no
  AS_IF([test "x$enable_gplk_x11_resize" != xno && test "x$have_giza" = xyes &&
         test "x$acx_pthread_ok" = xyes], [
    # Prefer pkg-config, then the platform paths already found by AC_PATH_XTRA
    # for the legacy plotting plugins. Keep these flags private to gplk.
    AS_IF([test "x$PKG_CONFIG" != xno && $PKG_CONFIG --exists x11], [
      AS_IF([test -z "$GPLK_X11_CFLAGS"], [GPLK_X11_CFLAGS=`$PKG_CONFIG --cflags x11`])
      AS_IF([test -z "$GPLK_X11_LIBS"], [GPLK_X11_LIBS=`$PKG_CONFIG --libs x11`])
    ])
    AS_IF([test -z "$GPLK_X11_CFLAGS"], [GPLK_X11_CFLAGS="$X_CFLAGS"])
    AS_IF([test -z "$GPLK_X11_LIBS"], [GPLK_X11_LIBS="$X_LIBS -lX11"])
    giza_save_CPPFLAGS="$CPPFLAGS"
    giza_save_LIBS="$LIBS"
    CPPFLAGS="$CPPFLAGS $GPLK_X11_CFLAGS $PTHREAD_CFLAGS"
    AC_LANG_PUSH([C++])
    AC_MSG_CHECKING([for X11 resize notifications for gplk])
    # Older POSIX systems provide clock_gettime in librt rather than libc.
    for gplk_clock_lib in "" "-lrt"; do
    LIBS="$GPLK_X11_LIBS $PTHREAD_LIBS $PTHREAD_CFLAGS $gplk_clock_lib $giza_save_LIBS"
    AC_LINK_IFELSE([AC_LANG_PROGRAM([[
      #include <X11/Xlib.h>
      #include <X11/keysym.h>
      #include <pthread.h>
      #include <poll.h>
      #include <time.h>
      #include <unistd.h>
      static void *worker(void *p) { return p; }
    ]], [[
      XInitThreads();
      Display *display = XOpenDisplay(0);
      if (display) {
        XKeysymToKeycode(display, XK_space);
        XCloseDisplay(display);
      }
      pthread_t thread; pthread_create(&thread, 0, worker, 0);
      pthread_join(thread, 0);
      struct timespec now; clock_gettime(CLOCK_MONOTONIC, &now);
      poll(0, 0, 0);
    ]])], [
      have_gplk_x11_resize=yes
      GPLK_RESIZE_CFLAGS="$GPLK_X11_CFLAGS $PTHREAD_CFLAGS"
      # Some systems put -pthread in PTHREAD_CFLAGS, not PTHREAD_LIBS. The
      # compiler's thread flag is required during both compilation and linking.
      GPLK_RESIZE_LIBS="$GPLK_X11_LIBS $PTHREAD_LIBS $PTHREAD_CFLAGS $gplk_clock_lib"
      break
    ])
    done
    AC_MSG_RESULT([$have_gplk_x11_resize])
    AC_LANG_POP([C++])
    CPPFLAGS="$giza_save_CPPFLAGS"
    LIBS="$giza_save_LIBS"
  ])
  AS_IF([test "x$have_gplk_x11_resize" = xyes], [
    AC_DEFINE([HAVE_GPLK_X11_RESIZE], [1],
      [Define if gplk can observe X11 resize events independently of Giza.])
  ], [
    AS_IF([test "x$enable_gplk_x11_resize" = xyes], [
      AC_MSG_ERROR([gplk X11 resize support requested but Giza, X11, POSIX threads or clock_gettime is unavailable; set GPLK_X11_CFLAGS/GPLK_X11_LIBS or use --disable-gplk-x11-resize])
    ])
  ])
  AC_SUBST([GPLK_RESIZE_CFLAGS])
  AC_SUBST([GPLK_RESIZE_LIBS])
  AC_SUBST([GIZA_CFLAGS])
  AC_SUBST([GIZA_LIBS])
])
