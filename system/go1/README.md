# Исходный код системы CuberZ go1

Полный исходный код системы: рабочий стол, overlay rootfs, init-скрипты, сборка образа и установщиков.

## Состав

| Файл / папка | Что это |
|---|---|
| `desktop.py` | Рабочий стол CuberZ go1 (Python 3 + Tk): экран входа, панель задач, меню «Пуск», окна, приложения. **Без установщика** |
| `packages.txt` | Список пакетов Alpine (`/etc/apk/world`), из которых собирается lZlayer |
| `overlay/` | Файлы, накладываемые на rootfs Alpine: `etc/inittab`, `etc/hostname`, `etc/network/interfaces`, `root/.profile`, `usr/local/bin/cuberz-session`, `usr/local/bin/cuberz-xs`, `opt/cuberz/desktop.py` |
| `build-rootfs.sh` | Сборка lZlayer (`rootfs.sfs`): alpine-minirootfs → apk add packages.txt → overlay → `mksquashfs -comp zstd` |
| `init.disk` | initramfs для загрузки установленной системы с диска: находит `LABEL=CUBERZ_ROOT` (ext4), монтирует `rootfs.sfs` (squashfs) + постоянный overlay в `/cuberz/rw`, `switch_root` |
| `init.netinst` | initramfs установщика-ISO: DHCP, список дисков, подтверждение `YES`, скачивание `CuberZ-go1.img.gz` с GitHub, запись на диск |
| `mkinitrd.py` | Сборка initramfs: busybox + musl + отобранные модули ядра 7.3.9-0-lts (gZcore) по `modules.dep` |
| `mkdiskimg.sh` | Сборка дискового образа `CuberZ-go1.img` (256 МБ): GPT/MBR, ESP (GRUB EFI), ext4 `CUBERZ_ROOT` с ядром, initrd, rootfs.sfs, GRUB BIOS |
| `mknetinst.sh` | Сборка установщик-only ISO `CuberZ-go1-Installer.iso` (isolinux + GRUB EFI, hybrid BIOS/UEFI) |

## Сборка (порядок)

Нужны: Debian/Ubuntu, пакеты `xorriso squashfs-tools mtools grub-pc-bin grub-efi-amd64-bin grub2-common parted dosfstools e2fsprogs syslinux isolinux`, root-права (`sudo`), и подготовленные:
`kernel/vmlinuz-lts`, `modl/7.3.9-0-lts/` (модули gZcore), `alpine-minirootfs-3.25.1-x86_64.tar.gz`.

```sh
export BUILD_DIR=/путь/к/build
sudo ./build-rootfs.sh                                    # -> rootfs.sfs (lZlayer)
sudo python3 mkinitrd.py init.disk initrd-disk.gz         # -> initrd-disk.gz
sudo bash mkdiskimg.sh                                    # -> CuberZ-go1.img (BIOS+UEFI)
gzip -1 -c CuberZ-go1.img > CuberZ-go1.img.gz             # образ для установщиков
sudo python3 mkinitrd.py init.netinst initrd-netinst.gz   # -> initrd-netinst.gz
bash mknetinst.sh                                         # -> CuberZ-go1-Installer.iso
```

Переменные путей: скрипты берут каталог сборки из `BUILD_DIR` (по умолчанию — каталог, где лежит скрипт).

## Установщики (см. `../installer/`)

- `installer/netinst/init.netinst` — установщик-ISO (initramfs)
- `installer/linux/CuberZ-go1-Installer-linux.sh` — установщик для Linux (bash)
- `installer/windows/` — установщик для Windows (C, WinHTTP + zlib, манифест requireAdministrator)

## Состав системы

- Окружение: Alpine Linux 3.25 (lZlayer), Xorg (modesetting), Python 3 + Tk, шрифты DejaVu, OpenRC.
- Ядро: **gZcore** 7.3.9-0-lts (Linux-lts, x86_64).
- Загрузка: GRUB (BIOS MBR + EFI `/EFI/BOOT/BOOTX64.EFI`), раздел 2 ext4 `CUBERZ_ROOT`: `/boot/vmlinuz-lts`, `/boot/initrd-lts`, `/boot/rootfs.sfs`, `/boot/grub/grub.cfg`.
- В системе нет установщика (`show_installer` отсутствует в `desktop.py`).
