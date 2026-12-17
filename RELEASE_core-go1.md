# gZcore + lZlayer — ядро и Linux-слой CuberZ (для будущих версий)

Отдельная сборка: только ядро и Linux-слой, без установщиков и без системы целиком.

| Файл | Что это |
|---|---|
| `gZcore-7.3.9-0-lts-x86_64.tar.gz` | Ядро **gZcore** (Linux 7.3.9-0-lts, x86_64): `vmlinuz-lts` + все модули `/lib/modules/7.3.9-0-lts` + `VERSION` |
| `lZlayer-go1.sfs` | **lZlayer** — Linux-слой (rootfs, squashfs): Alpine Linux 3.25 + Xorg + Python/Tk + рабочий стол CuberZ go1 (без установщика) |
| `initrd-go1.gz` | initramfs для загрузки установленной системы с диска (`init.disk`: ext4 + squashfs + overlay) |
| `SHA256SUMS-core` | Контрольные суммы |

## Назначение

- **gZcore** — ядро для **CuberZ go** (go1 → go2 → go3) и для **CuberZ table** (та же база, изменённая под планшеты).
- **bZcore** — будущее ядро для **CuberZ back**.
- **lZlayer** — Linux-слой; **wZlayer** — слой Windows (вероятно, не будет).

Разметка и загрузка: GPT/msdos, раздел 1 — ESP (FAT32, `/EFI/BOOT/BOOTX64.EFI` от GRUB), раздел 2 — ext4 (`CUBERZ_ROOT`) с `/boot/vmlinuz-lts`, `/boot/initrd-lts`, `/boot/rootfs.sfs`, `/boot/grub/grub.cfg`.
initramfs (`initrd-go1.gz`) находит раздел по метке `CUBERZ_ROOT`, монтирует `rootfs.sfs` (lZlayer) и накладывает постоянный overlay в `/cuberz/rw` на диске.
