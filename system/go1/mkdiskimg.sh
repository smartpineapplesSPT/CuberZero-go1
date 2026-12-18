#!/bin/bash
# Сборка сырого дискового образа CuberZ-go1.img (BIOS + UEFI, постоянный overlay)
set -e
export PATH=$PATH:/usr/sbin:/sbin
B="${BUILD_DIR:-$(cd "$(dirname "$0")" && pwd)}"
IMG=$B/CuberZ-go1.img
SIZE_MB=256
ESP_MB=32

rm -f "$IMG"
truncate -s ${SIZE_MB}M "$IMG"
parted -s "$IMG" mklabel msdos
parted -s "$IMG" mkpart primary fat32 1MiB ${ESP_MB}MiB
parted -s "$IMG" mkpart primary ext4 ${ESP_MB}MiB 100%
parted -s "$IMG" set 1 esp on 2>/dev/null || true
parted -s "$IMG" set 1 boot on
parted -s "$IMG" set 2 boot on 2>/dev/null || true

LOOP=$(losetup --find --show -P "$IMG")
echo "loop=$LOOP"
cleanup() { umount /mnt/czroot 2>/dev/null || true; losetup -d "$LOOP" 2>/dev/null || true; }
trap cleanup EXIT

mkfs.vfat -F 16 -n CUBERZ_ESP "${LOOP}p1" >/dev/null
mkfs.ext4 -q -F -L CUBERZ_ROOT -m 0 "${LOOP}p2"

mkdir -p /mnt/czroot
mount "${LOOP}p2" /mnt/czroot
mkdir -p /mnt/czroot/boot /mnt/czroot/boot/grub
cp $B/kernel/vmlinuz-lts /mnt/czroot/boot/vmlinuz-lts
cp $B/initrd-disk.gz /mnt/czroot/boot/initrd-lts
cp $B/rootfs.sfs /mnt/czroot/boot/rootfs.sfs

cat > /mnt/czroot/boot/grub/grub.cfg <<'EOF'
set timeout=5
set default=0

# noapic: в VirtualBox ядро падает в "IO-APIC + timer doesn't work!" — этого пункта хватает для VirtualBox
menuentry "CuberZ go1 (VirtualBox, noapic)" {
	linux /boot/vmlinuz-lts root=LABEL=CUBERZ_ROOT nokaslr noapic console=tty0 console=ttyS0,115200 quiet
	initrd /boot/initrd-lts
}

menuentry "CuberZ go1 (IO-APIC)" {
	linux /boot/vmlinuz-lts root=LABEL=CUBERZ_ROOT nokaslr console=tty0 console=ttyS0,115200 quiet
	initrd /boot/initrd-lts
}
EOF

grub-install --target=i386-pc --boot-directory=/mnt/czroot/boot \
  --modules="part_msdos ext2 normal linux search search_fs_file search_label" \
  --recheck --no-floppy "$LOOP" 2>&1 | tail -2

# UEFI: systemd-boot + копии ядра и initrd на ESP.
# (GRUB в UEFI на VirtualBox падал с "error: out of memory" — systemd-boot лишён этого бага.)
SD_BOOT=/usr/lib/systemd/boot/efi/systemd-bootx64.efi
rm -f /tmp/esp.img
dd if="${LOOP}p1" of=/tmp/esp.img bs=1M status=none
mmd -i /tmp/esp.img ::/EFI ::/EFI/BOOT ::/loader ::/loader/entries
cat > /tmp/loader.conf <<'EOF'
timeout 5
default cuberz.conf
EOF
cat > /tmp/cuberz.conf <<'EOF'
title   CuberZ go1 (VirtualBox, noapic)
linux   /EFI/BOOT/vmlinuz-lts
initrd  /EFI/BOOT/initrd-lts
options root=LABEL=CUBERZ_ROOT nokaslr noapic console=tty0 console=ttyS0,115200 quiet
EOF
cat > /tmp/cuberz-ioapic.conf <<'EOF'
title   CuberZ go1 (IO-APIC)
linux   /EFI/BOOT/vmlinuz-lts
initrd  /EFI/BOOT/initrd-lts
options root=LABEL=CUBERZ_ROOT nokaslr console=tty0 console=ttyS0,115200 quiet
EOF
mcopy -i /tmp/esp.img "$SD_BOOT" ::/EFI/BOOT/BOOTX64.EFI
mcopy -i /tmp/esp.img /mnt/czroot/boot/vmlinuz-lts ::/EFI/BOOT/vmlinuz-lts
mcopy -i /tmp/esp.img /mnt/czroot/boot/initrd-lts ::/EFI/BOOT/initrd-lts
mcopy -i /tmp/esp.img /tmp/loader.conf ::/loader/loader.conf
mcopy -i /tmp/esp.img /tmp/cuberz.conf ::/loader/entries/cuberz.conf
mcopy -i /tmp/esp.img /tmp/cuberz-ioapic.conf ::/loader/entries/cuberz-ioapic.conf
dd if=/tmp/esp.img of="${LOOP}p1" bs=1M conv=notrunc status=none
sync
umount /mnt/czroot 2>/dev/null || true; losetup -d "$LOOP" 2>/dev/null || true; }
trap cleanup EXIT

mkfs.vfat -F 16 -n CUBERZ_ESP "${LOOP}p1" >/dev/null
mkfs.ext4 -q -F -L CUBERZ_ROOT -m 0 "${LOOP}p2"

mkdir -p /mnt/czroot
mount "${LOOP}p2" /mnt/czroot
mkdir -p /mnt/czroot/boot /mnt/czroot/boot/grub
cp $B/kernel/vmlinuz-lts /mnt/czroot/boot/vmlinuz-lts
cp $B/initrd-disk.gz /mnt/czroot/boot/initrd-lts
cp $B/rootfs.sfs /mnt/czroot/boot/rootfs.sfs

cat > /mnt/czroot/boot/grub/grub.cfg <<'EOF'
set timeout=5
set default=0

# noapic: в VirtualBox ядро падает в "IO-APIC + timer doesn't work!" — этого пункта хватает для VirtualBox
menuentry "CuberZ go1 (VirtualBox, noapic)" {
	linux /boot/vmlinuz-lts root=LABEL=CUBERZ_ROOT nokaslr noapic console=tty0 console=ttyS0,115200 quiet
	initrd /boot/initrd-lts
}

menuentry "CuberZ go1 (IO-APIC)" {
	linux /boot/vmlinuz-lts root=LABEL=CUBERZ_ROOT nokaslr console=tty0 console=ttyS0,115200 quiet
	initrd /boot/initrd-lts
}
EOF

grub-install --target=i386-pc --boot-directory=/mnt/czroot/boot \
  --modules="part_msdos ext2 normal linux search search_fs_file search_label" \
  --recheck --no-floppy "$LOOP" 2>&1 | tail -2

cat > /tmp/grub-efi.cfg <<'EOF'
search --no-floppy --label --set=root CUBERZ_ROOT
set prefix=($root)/boot/grub
configfile ($root)/boot/grub/grub.cfg
EOF
grub-mkstandalone -O x86_64-efi -o /tmp/BOOTX64.EFI \
  --modules="part_msdos part_gpt fat ext2 normal linux search search_fs_file search_label configfile" \
  "boot/grub/grub.cfg=/tmp/grub-efi.cfg" 2>&1 | tail -2

rm -f /tmp/esp.img
dd if="${LOOP}p1" of=/tmp/esp.img bs=1M status=none
mmd -i /tmp/esp.img ::/EFI ::/EFI/BOOT
mcopy -i /tmp/esp.img /tmp/BOOTX64.EFI ::/EFI/BOOT/BOOTX64.EFI
dd if=/tmp/esp.img of="${LOOP}p1" bs=1M conv=notrunc status=none
sync
umount /mnt/czroot
losetup -d "$LOOP"
trap - EXIT
ls -la "$IMG"
echo DISKIMG_OK
