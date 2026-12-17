#!/bin/bash
# Сборка установщик-only ISO CuberZ go1 (внутри только установщик, системы нет)
set -e
export PATH=$PATH:/sbin:/usr/sbin
B="${BUILD_DIR:-$(cd "$(dirname "$0")" && pwd)}"
T=$B/iso/tree
ISO=$B/CuberZ-go1-Installer.iso

rm -rf "$T" "$ISO"
mkdir -p "$T/boot/grub" "$T/boot/syslinux"
cp $B/kernel/vmlinuz-lts "$T/boot/vmlinuz-lts"
cp $B/initrd-netinst.gz "$T/boot/initrd-netinst.gz"
cp $B/init.netinst "$T/boot/installer-init.txt"

cat > "$T/boot/syslinux/syslinux.cfg" <<'EOF'
DEFAULT cz
PROMPT 0
TIMEOUT 40

LABEL cz
  LINUX /boot/vmlinuz-lts
  INITRD /boot/initrd-netinst.gz
  APPEND console=tty0 console=ttyS0,115200
EOF
cp /usr/lib/ISOLINUX/isolinux.bin "$T/boot/syslinux/isolinux.bin"
cp /usr/lib/syslinux/modules/bios/ldlinux.c32 "$T/boot/syslinux/ldlinux.c32"

cat > "$T/boot/grub/grub.cfg" <<'EOF'
set timeout=5
set default=0

menuentry "CuberZ go1 - установщик системы на диск" {
	linux /boot/vmlinuz-lts console=tty0 console=ttyS0,115200
	initrd /boot/initrd-netinst.gz
}
EOF

# EFI-образ (FAT, BOOTX64.EFI с встроенным поиском grub.cfg на ISO)
rm -f $B/iso/efi.img
dd if=/dev/zero of=$B/iso/efi.img bs=1M count=16 status=none
mformat -i $B/iso/efi.img -F -v CUBERZ_ESP ::
mmd -i $B/iso/efi.img ::/EFI ::/EFI/BOOT
cat > /tmp/grub-efi-iso.cfg <<'EOF'
search --no-floppy --set=root --file /boot/grub/grub.cfg
configfile ($root)/boot/grub/grub.cfg
EOF
grub-mkstandalone -O x86_64-efi -o /tmp/BOOTX64.EFI \
  --modules="part_msdos part_gpt fat iso9660 normal linux search search_fs_file search_label configfile" \
  "boot/grub/grub.cfg=/tmp/grub-efi-iso.cfg" 2>&1 | tail -1
mcopy -i $B/iso/efi.img /tmp/BOOTX64.EFI ::/EFI/BOOT/BOOTX64.EFI
cp $B/iso/efi.img "$T/boot/grub/efi.img"

xorriso -as mkisofs -r -J -l -V CUBERZ_GO1 \
  -isohybrid-mbr /usr/lib/ISOLINUX/isohdpfx.bin \
  -b boot/syslinux/isolinux.bin -c boot/syslinux/boot.cat -no-emul-boot -boot-load-size 4 -boot-info-table \
  -eltorito-alt-boot -e boot/grub/efi.img -no-emul-boot -isohybrid-gpt-basdat \
  -o "$ISO" "$T" 2>&1 | tail -2
ls -la "$ISO"
echo NETINST_ISO_OK
