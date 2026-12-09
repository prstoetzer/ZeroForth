#!/bin/sh
# SPDX-License-Identifier: MIT
#
# Builds the ZeroForth Debian package from a configured and built CMake tree.
#
#   packaging/build-deb.sh BUILD_DIR [OUT_DIR]
#
# Normally run through `cmake --build BUILD_DIR --target deb`, which sets
# ZF_VERSION, ZF_DEB_REVISION and ZF_MAINTAINER.
set -eu

BUILD=$(cd "${1:?usage: build-deb.sh BUILD_DIR [OUT_DIR]}" && pwd)
OUT=${2:-$BUILD/dist}
SRC=$(cd "$(dirname "$0")/.." && pwd)
VERSION=${ZF_VERSION:-$(sed -n 's/^project(zeroforth VERSION \([0-9.]*\).*/\1/p' "$SRC/CMakeLists.txt")}
REVISION=${ZF_DEB_REVISION:-1}
MAINTAINER=${ZF_MAINTAINER:-"Paul Stoetzer <n8hm@arrl.net>"}
PKG=zeroforth

BIN="$BUILD/zeroforth"
[ -x "$BIN" ] || { echo "build-deb: $BIN not found; build the zeroforth target first" >&2; exit 1; }

case "$(readelf -h "$BIN" 2>/dev/null | sed -n 's/.*Machine: *//p')" in
    *AArch64*) ARCH=arm64; STRIPS="aarch64-linux-gnu-strip llvm-strip strip" ;;
    *X86-64*|*x86-64*) ARCH=amd64; STRIPS="strip llvm-strip" ;;
    *ARM*) ARCH=armhf; STRIPS="arm-linux-gnueabihf-strip llvm-strip strip" ;;
    *) ARCH=$(dpkg --print-architecture); STRIPS="strip" ;;
esac

STAGE="$BUILD/deb-staging"
rm -rf "$STAGE"
mkdir -p "$STAGE/DEBIAN" "$OUT"
DESTDIR="$STAGE" cmake --install "$BUILD" --prefix /usr --component zeroforth >/dev/null

# Strip with a tool that understands the target architecture.
for s in $STRIPS; do
    if command -v "$s" >/dev/null 2>&1 && "$s" --strip-unneeded "$STAGE/usr/bin/zeroforth" 2>/dev/null; then
        break
    fi
done

# Compress documentation as Debian does (the copyright file and the glossary,
# which HELP also has built in, stay plain).
find "$STAGE/usr/share/doc/$PKG" -type f -name '*.md' -size +4k -exec gzip -9n {} \;

# Normalise permissions.
find "$STAGE" -type d -exec chmod 0755 {} \;
find "$STAGE/usr/share" -type f -exec chmod 0644 {} \;
chmod 0755 "$STAGE/usr/bin/zeroforth"

SIZE_KB=$(du -sk --exclude=DEBIAN "$STAGE" | cut -f1)
# Oldest glibc that provides every versioned symbol the binary uses.
GLIBC=$(readelf -V --wide "$BIN" | grep -o 'GLIBC_[0-9][0-9.]*' | sed 's/GLIBC_//' | sort -V | tail -n 1)

cat > "$STAGE/DEBIAN/control" <<CONTROL
Package: $PKG
Version: $VERSION-$REVISION
Architecture: $ARCH
Maintainer: $MAINTAINER
Installed-Size: $SIZE_KB
Depends: libc6 (>= ${GLIBC:-2.34})
Recommends: libasound2t64 | libasound2
Suggests: libhamlib-utils
Section: devel
Priority: optional
Homepage: https://github.com/prstoetzer/ZeroForth
Description: Forth-2012 programming environment for the CardputerZero
 ZeroForth is a complete Forth system for the M5Stack CardputerZero. It runs
 full screen on the built-in display and keyboard, or in any terminal, and
 passes the Forth 2012 test suite for every word set, including floating
 point, locals, files and blocks.
 .
 It has a line editor with history and completion, a full-screen source
 editor that runs your file and returns you to the line of any error, a
 block editor, built-in help for every word, colour graphics with turtle
 graphics and images, four-voice sound with a music language and Morse code,
 cooperative multitasking, and words for GPIO, I2C, SPI, serial ports,
 infrared, the battery, the motion sensor and TCP/UDP networking. Examples
 include games, fractals, a Morse trainer and radio control through Hamlib
 rigctld or Icom CI-V.
CONTROL

(cd "$STAGE" && find usr -type f -exec md5sum {} + | sort -k2 > DEBIAN/md5sums)
chmod 0644 "$STAGE/DEBIAN/control" "$STAGE/DEBIAN/md5sums"

DEB="$OUT/${PKG}_${VERSION}-${REVISION}_${ARCH}.deb"
dpkg-deb --root-owner-group -Zxz --build "$STAGE" "$DEB" >/dev/null
echo "$DEB"
