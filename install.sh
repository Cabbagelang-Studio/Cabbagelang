#!/usr/bin/env bash
# Cabbagelang installer for Linux.
# Builds ./cabbage, then installs the compiler, the GC runtime archive, the
# standard library (cbg/) and the language files (lang/) next to it.
set -euo pipefail

PREFIX=/usr/local
DESTDIR=
SKIP_BUILD=0
ACTION=install

usage() {
    cat <<'EOF'
Usage: ./install.sh [options]

  --prefix DIR    install prefix (default: /usr/local)
  --destdir DIR   staging root, files land in DIR$PREFIX (for packaging)
  --skip-build    reuse an existing ./cabbage and ./libcabbagelang_gc.a
  --uninstall     remove a previous installation
  -h, --help      show this message

Examples:
  sudo ./install.sh                      # install under /usr/local
  sudo ./install.sh --prefix /usr        # install under /usr
  ./install.sh --destdir /tmp/stage --prefix /usr   # prepare a package tree
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --prefix)     PREFIX=${2:?--prefix needs a directory}; shift 2 ;;
        --prefix=*)   PREFIX=${1#*=}; shift ;;
        --destdir)    DESTDIR=${2:?--destdir needs a directory}; shift 2 ;;
        --destdir=*)  DESTDIR=${1#*=}; shift ;;
        --skip-build) SKIP_BUILD=1; shift ;;
        --uninstall)  ACTION=uninstall; shift ;;
        -h|--help)    usage; exit 0 ;;
        *)            echo "unknown option: $1" >&2; usage >&2; exit 2 ;;
    esac
done

SRC=$(cd "$(dirname "$0")" && pwd)
LIBDIR=$DESTDIR$PREFIX/lib/cabbage
BINDIR=$DESTDIR$PREFIX/bin
LINK=$BINDIR/cabbage

say() { printf '==> %s\n' "$*"; }
die() { printf 'error: %s\n' "$*" >&2; exit 1; }

if [ "$ACTION" = uninstall ]; then
    say "removing $LIBDIR and $LINK"
    rm -f "$LINK"
    rm -rf "$LIBDIR"
    rmdir "$BINDIR" 2>/dev/null || true
    rmdir "$DESTDIR$PREFIX/lib" 2>/dev/null || true
    rmdir "$DESTDIR$PREFIX" 2>/dev/null || true
    say "done"
    exit 0
fi

cd "$SRC"

if [ "$SKIP_BUILD" -eq 0 ]; then
    command -v make >/dev/null 2>&1 || die "make not found (install build-essential / base-devel)"
    say "building cabbage (needs cmake, LLVM+LLD dev packages and libffi-dev)"
    make
fi

for file in cabbage libcabbagelang_gc.a config.ini; do
    [ -f "$SRC/$file" ] || die "missing $file; run again without --skip-build"
done
for dir in cbg lang; do
    [ -d "$SRC/$dir" ] || die "missing directory $dir"
done

say "installing into $PREFIX"
install -d "$LIBDIR" "$BINDIR"
install -m 755 "$SRC/cabbage"             "$LIBDIR/cabbage"
install -m 644 "$SRC/libcabbagelang_gc.a" "$LIBDIR/libcabbagelang_gc.a"
install -m 644 "$SRC/config.ini"          "$LIBDIR/config.ini"
rm -rf "$LIBDIR/cbg" "$LIBDIR/lang"
cp -R "$SRC/cbg"  "$LIBDIR/cbg"
cp -R "$SRC/lang" "$LIBDIR/lang"
ln -sfn "../lib/cabbage/cabbage" "$LINK"

say "installed"
printf '    %s\n' \
    "$LIBDIR/cabbage" \
    "$LIBDIR/libcabbagelang_gc.a" \
    "$LIBDIR/config.ini" \
    "$LIBDIR/cbg/" \
    "$LIBDIR/lang/" \
    "$BINDIR/cabbage -> ../lib/cabbage/cabbage"

case ":$PATH:" in
    *":$PREFIX/bin:"*) ;;
    *) printf 'note: %s is not on PATH\n' "$PREFIX/bin" ;;
esac

cat <<'EOF'

Notes:
  * The binary runs from $PREFIX/lib/cabbage and finds cbg/, lang/,
    config.ini and libcabbagelang_gc.a relative to its own path, so keep the
    layout intact and reach it through the $PREFIX/bin symlink.
  * Programs that dlopen shared libraries (Tk wraps libtcl8.6/libtk8.6) must be
    built with `cabbage app.cbg --dynamic`; a static executable maps a second
    glibc and segfaults on the first Tk event.
EOF
