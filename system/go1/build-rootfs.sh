#!/bin/bash
# Сборка lZlayer (rootfs.sfs) CuberZ go1 из alpine-minirootfs + overlay
#
# Результат: rootfs.sfs — Linux-слой (lZlayer) для CuberZ go1
set -e
export PATH=$PATH:/usr/sbin:/sbin

ALPINE_VER=3.25
ALPINE_FULL=3.25.1
MIRROR=https://dl-cdn.alpinelinux.org/alpine

B="${BUILD_DIR:-$(cd "$(dirname "$0")" && pwd)}"
SRC="$(cd "$(dirname "$0")" && pwd)"
ROOTFS="$B/rootfs"
TARBALL="$B/alpine-minirootfs-${ALPINE_FULL}-x86_64.tar.gz"
SFS="$B/rootfs.sfs"

[ -f "$TARBALL" ] || curl -fL -o "$TARBALL" "$MIRROR/v${ALPINE_VER}/releases/x86_64/$(basename "$TARBALL")"

rm -rf "$ROOTFS"
mkdir -p "$ROOTFS"
tar xzf "$TARBALL" -C "$ROOTFS"

cp /etc/resolv.conf "$ROOTFS/etc/resolv.conf"
printf '%s/main\n%s/community\n' "$MIRROR/v${ALPINE_VER}" "$MIRROR/v${ALPINE_VER}" > "$ROOTFS/etc/apk/repositories"

PKGS=$(grep -v '^#' "$SRC/packages.txt" | tr '\n' ' ')
chroot "$ROOTFS" /bin/sh -c "apk update && apk add --no-cache $PKGS"

# overlay: inittab, network, hostname, /root/.profile, cuberz-session, cuberz-xs
cp -a "$SRC/overlay/." "$ROOTFS/"

# рабочий стол CuberZ (без установщика)
mkdir -p "$ROOTFS/opt/cuberz"
cp "$SRC/desktop.py" "$ROOTFS/opt/cuberz/desktop.py"

rm -rf "$ROOTFS/tmp/"* "$ROOTFS/opt/cuberz/__pycache__" 2>/dev/null || true

mksquashfs "$ROOTFS" "$SFS" -comp zstd -b 262144 -no-progress -no-xattrs
ls -la "$SFS"
echo ROOTFS_OK
