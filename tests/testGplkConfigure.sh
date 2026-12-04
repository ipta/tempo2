#!/bin/sh
# Dependency-policy regression, opt-in and independent of installed Giza/X11.
# Small static fixtures model complete, absent and incomplete dependencies;
# real plugin/renderer builds must also be checked against a real Giza install.
# Requires only the normal Autoconf/C/C++/ar build tools. GPLv3-or-later.
set -eu
srcroot=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/tempo2-gplk-configure.XXXXXX")
trap 'echo "gplk configure regression files: $work"' EXIT
mkdir -p "$work/source" "$work/giza/include" "$work/giza/lib" "$work/partial/include" "$work/partial/lib" "$work/x11/include/X11" "$work/x11/lib" "$work/blocked/X11"
export GPLK_FIXTURE_ROOT="$work"
cc=${CC:-cc}
cxx=${CXX:-c++}
cp "$srcroot/autoconf.boot/giza.m4" "$work/source/giza.m4"
cat > "$work/giza/include/giza.h" <<'HEADER'
#define GIZA_COLOUR_PALETTE_PGPLOT 1
int giza_open_device(const char *, const char *);
void giza_close_devices(void);
void giza_set_colour_palette(int);
void giza_axis_float(const char *, ...);
void giza_set_motion_callback(void (*)(double *,double *,int *));
void giza_end_motion_callback(void);
void giza_rectangle_rounded_float(float,float,float,float,float);
void giza_set_colour_representation_alpha(int,double,double,double,double);
void giza_points(int,const double *,const double *,int);
void giza_get_buffering(int *);
HEADER
cp "$work/giza/include/giza.h" "$work/partial/include/giza.h"
cat > "$work/common.c" <<'C'
#include "giza.h"
int giza_open_device(const char *d,const char *t) { return 1; }
void giza_close_devices(void) {}
void giza_set_colour_palette(int p) {}
void giza_axis_float(const char *s, ...) {}
C
cat > "$work/modern.c" <<'C'
#include "giza.h"
void giza_set_motion_callback(void (*f)(double *,double *,int *)) {}
void giza_end_motion_callback(void) {}
void giza_rectangle_rounded_float(float a,float b,float c,float d,float e) {}
void giza_set_colour_representation_alpha(int i,double r,double g,double b,double a) {}
void giza_points(int n,const double *x,const double *y,int s) {}
void giza_get_buffering(int *b) { *b=0; }
C
"$cc" -I"$work/giza/include" -c "$work/common.c" -o "$work/common.o"
"$cc" -I"$work/giza/include" -c "$work/modern.c" -o "$work/modern.o"
${AR:-ar} rcs "$work/giza/lib/libgiza.a" "$work/common.o" "$work/modern.o"
${AR:-ar} rcs "$work/partial/lib/libgiza.a" "$work/common.o"
cat > "$work/x11/include/X11/Xlib.h" <<'HEADER'
#ifdef __cplusplus
extern "C" {
#endif
typedef struct FixtureDisplay Display;
int XInitThreads(void);
Display *XOpenDisplay(const char *);
int XCloseDisplay(Display *);
unsigned char XKeysymToKeycode(Display *,unsigned long);
#ifdef __cplusplus
}
#endif
HEADER
printf '#define XK_space 32\n' > "$work/x11/include/X11/keysym.h"
printf '#error X11 development headers unavailable in this fixture\n' > "$work/blocked/X11/Xlib.h"
cat > "$work/x11.c" <<'C'
#include <X11/Xlib.h>
int XInitThreads(void) { return 1; }
Display *XOpenDisplay(const char *s) { return 0; }
int XCloseDisplay(Display *d) { return 0; }
unsigned char XKeysymToKeycode(Display *d,unsigned long k) { return 0; }
C
"$cc" -I"$work/x11/include" -c "$work/x11.c" -o "$work/x11.o"
${AR:-ar} rcs "$work/x11/lib/libX11.a" "$work/x11.o"
cat > "$work/pkg-config" <<'SH'
#!/bin/sh
case "$*" in
 '--exists giza') test "$GPLK_FIXTURE_GIZA" != missing ;;
 '--cflags giza') printf '%s\n' "-I$GPLK_FIXTURE_ROOT/$GPLK_FIXTURE_GIZA/include" ;;
 '--libs giza') printf '%s\n' "-L$GPLK_FIXTURE_ROOT/$GPLK_FIXTURE_GIZA/lib -lgiza" ;;
 '--exists x11') test "$GPLK_FIXTURE_X11" = present ;;
 '--cflags x11') printf '%s\n' "-I$GPLK_FIXTURE_ROOT/x11/include" ;;
 '--libs x11') printf '%s\n' "-L$GPLK_FIXTURE_ROOT/x11/lib -lX11" ;;
 *) exit 1 ;;
esac
SH
# This compiler wrapper makes missing Giza deterministic even if one is
# installed, and models systems requiring -pthread / librt during linking.
cat > "$work/cxx" <<'SH'
#!/bin/sh
thread=no
rt=no
for arg do
 case "$arg" in
  -lgiza) if test "$GPLK_FIXTURE_GIZA" = missing; then exit 1; fi ;;
  -pthread) thread=yes ;;
  -lrt) rt=yes ;;
 esac
done
for arg do
 if test -f "$arg"; then
  if test "${GPLK_FIXTURE_REQUIRE_THREAD_FLAG:-no}" = yes && grep -q pthread_create "$arg" && test "$thread" = no; then exit 1; fi
  if test "${GPLK_FIXTURE_REQUIRE_RT:-no}" = yes && grep -q clock_gettime "$arg" && test "$rt" = no; then exit 1; fi
 fi
done
exec "$GPLK_FIXTURE_CXX" "$@"
SH
chmod +x "$work/pkg-config" "$work/cxx"
export GPLK_FIXTURE_CXX="$cxx"
cat > "$work/source/configure.ac" <<'M4'
AC_INIT([gplk-dependency-policy],[1])
AC_CONFIG_SRCDIR([giza.m4])
AC_PROG_CC
AC_PROG_CXX
AC_LANG([C++])
# Automake target gating is verified by the real project builds; this fixture
# isolates the dependency macro without introducing a Fortran prerequisite.
m4_define([AM_CONDITIONAL], [])
acx_pthread_ok=yes
AS_IF([test "x$GPLK_FIXTURE_NO_THREADS" = xyes], [acx_pthread_ok=no])
AS_IF([test "x$GPLK_FIXTURE_X11" = xpresent],
 [X_CFLAGS="-I$GPLK_FIXTURE_ROOT/x11/include"],
 [X_CFLAGS="-I$GPLK_FIXTURE_ROOT/blocked"])
X_LIBS="-L$GPLK_FIXTURE_ROOT/x11/lib"
m4_include([giza.m4])
TEMPO2_LIB_GIZA
AC_SUBST([have_giza])
AC_SUBST([have_gplk_x11_resize])
AC_CONFIG_FILES([result])
AC_OUTPUT
M4
cat > "$work/source/result.in" <<'RESULT'
giza=@have_giza@
resize=@have_gplk_x11_resize@
resize_cflags=@GPLK_RESIZE_CFLAGS@
resize_libs=@GPLK_RESIZE_LIBS@
cppflags=@CPPFLAGS@
libs=@LIBS@
RESULT
(cd "$work/source" && autoconf)
run_case() {
 name=$1; gz=$2; x11=$3; expected=$4; shift 4
 mkdir "$work/$name"
 status=0
 (cd "$work/$name" && GPLK_FIXTURE_GIZA="$gz" GPLK_FIXTURE_X11="$x11" \
   CXX="$work/cxx" PKG_CONFIG="${GPLK_FIXTURE_PKG_CONFIG:-$work/pkg-config}" CPPFLAGS=-DGPLK_CORE_ONLY LIBS=-lm \
   "$work/source/configure" "$@" > configure.log 2>&1) || status=$?
 if test "$expected" = success; then
  if test "$status" != 0; then cat "$work/$name/configure.log"; exit 1; fi
  # Optional probes must restore the core's flags, on success and failure.
  grep -qx 'cppflags=-DGPLK_CORE_ONLY' "$work/$name/result"
  grep -qx 'libs=-lm' "$work/$name/result"
 elif test "$status" = 0; then
  echo "Expected configure failure: $name"; exit 1
 fi
 echo "PASS: $name"
}
check() { grep -qx "$2" "$work/$1/result"; }
run_case absent missing missing success
check absent giza=no; check absent resize=no
run_case disabled giza present success --without-giza
check disabled giza=no; check disabled resize=no
run_case required-missing missing missing failure --with-giza
run_case complete giza present success
check complete giza=yes; check complete resize=yes
run_case no-x11 giza missing success
check no-x11 giza=yes; check no-x11 resize=no
check no-x11 'resize_cflags='; check no-x11 'resize_libs='
run_case resize-disabled giza present success --disable-gplk-x11-resize
check resize-disabled giza=yes; check resize-disabled resize=no
check resize-disabled 'resize_libs='
GPLK_FIXTURE_NO_THREADS=yes run_case no-threads giza present success
check no-threads giza=yes; check no-threads resize=no
run_case required-x11 giza missing failure --enable-gplk-x11-resize
run_case required-resize-without-giza missing missing failure --without-giza --enable-gplk-x11-resize
run_case partial-auto partial present success
check partial-auto giza=no; check partial-auto resize=no
run_case partial-required partial present failure --with-giza
GPLK_FIXTURE_REQUIRE_THREAD_FLAG=yes PTHREAD_CFLAGS=-pthread run_case thread-flag giza present success
check thread-flag resize=yes
grep -q '^resize_libs=.*-pthread' "$work/thread-flag/result"
GPLK_FIXTURE_REQUIRE_RT=yes run_case realtime-library giza present success
check realtime-library resize=yes
grep -q '^resize_libs=.*-lrt' "$work/realtime-library/result"
GPLK_X11_LIBS=-lgplk_missing_X11 run_case bad-x11-library giza present success
check bad-x11-library giza=yes; check bad-x11-library resize=no
# Explicit X11 search paths must work without pkg-config metadata.
GPLK_X11_CFLAGS="-I$work/x11/include" GPLK_X11_LIBS="-L$work/x11/lib -lX11" \
 run_case custom-x11-paths giza missing success
check custom-x11-paths resize=yes
run_case invalid-option giza present failure --enable-gplk-x11-resize=invalid
GPLK_FIXTURE_PKG_CONFIG=no run_case no-pkg-config-prefix giza present success --with-giza="$work/giza"
check no-pkg-config-prefix giza=yes; check no-pkg-config-prefix resize=yes
GPLK_FIXTURE_PKG_CONFIG=no GIZA_CFLAGS="-I$work/giza/include" GIZA_LIBS="-L$work/giza/lib -lgiza" \
 run_case native-flags giza present success --with-giza
check native-flags giza=yes
GIZA_LIBS=-lgplk_missing_giza run_case bad-giza-auto giza present success
check bad-giza-auto giza=no
GIZA_LIBS=-lgplk_missing_giza run_case bad-giza-required giza present failure --with-giza
echo 'All gplk dependency-policy regressions passed.'
