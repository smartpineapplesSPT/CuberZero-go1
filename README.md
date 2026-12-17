# CuberZ

Семейство систем CuberZ. Репозиторий: `smartpineapplesSPT/CuberZero-go1`

## Разновидности систем

| Система | Аналог | Версии | Назначение |
|---|---|---|---|
| **CuberZ go** | Windows (кроме NT): go1 — Windows 95, go2 — Windows 10, go3 — Windows 11 | go1, go2, go3 | Домашняя версия, удобная и простая |
| **CuberZ back** | Windows NT (сервер) | back1, back2, … | Серверная версия |
| **CuberZ table** | Windows 8 (планшетный интерфейс) | table1, table2, … | Планшетная версия (интерфейс похож на Windows 8) |

## Ядра

| Система | Ядро |
|---|---|
| CuberZ go | **gZcore** |
| CuberZ back | **bZcore** |
| CuberZ table | то же, что gZcore, но изменённое для планшетов и другого интерфейса |

## Слои

| Слой | Название |
|---|---|
| Linux | **lZlayer** |
| Windows (вероятно, не будет) | **wZlayer** |

## Текущая сборка: CuberZ go1

- Система: **CuberZ go1** (интерфейс в стиле Windows 95: экран входа, рабочий стол, панель задач, меню «Пуск», окна, приложения).
- Ядро: **gZcore 7.3.9-0-lts** (x86_64, Linux-lts).
- Linux-слой: **lZlayer** (`lZlayer-go1.sfs`, squashfs с Alpine Linux + Xorg + Python/Tk + рабочий стол CuberZ).
- В системе **нет установщика** — установщик живёт только на ISO/в .exe. Система сразу грузится в экран входа CuberZ.

## Файлы

### Релиз `go1` — «CuberZ go1»

| Файл | Что это |
|---|---|
| `CuberZ-go1-Installer.iso` | Загрузочное ISO (~39 МБ). **Только установщик, системы внутри нет.** Загружается, сам скачивает образ системы с GitHub и записывает на выбранный диск |
| `CuberZ-go1-Setup.exe` | Установщик для Windows (x64): выбирает физический диск, скачивает образ с GitHub, записывает на диск. Запуск от имени администратора |
| `CuberZ-go1.img.gz` | Образ системы (диск 256 МБ, BIOS + UEFI), который скачивают установщики |
| `SHA256SUMS` | Контрольные суммы |

### Релиз `core-go1` — «gZcore + lZlayer» (ядро и Linux-слой отдельно, для будущих версий)

| Файл | Что это |
|---|---|
| `gZcore-7.3.9-0-lts-x86_64.tar.gz` | Ядро **gZcore**: `vmlinuz-lts` + все модули `/lib/modules/7.3.9-0-lts` |
| `lZlayer-go1.sfs` | **lZlayer**: Linux-слой (rootfs, squashfs) |
| `initrd-go1.gz` | initramfs загрузки системы с диска (`init.disk`) |

## Как установить

**Вариант 1 — ISO (CD/DVD или USB):**
1. Записать `CuberZ-go1-Installer.iso` на CD/DVD или USB (Rufus/Etcher/dd).
2. Загрузиться с него. Установщик покажет диски, спросит имя диска (например `sda`) и подтверждение `YES`.
3. Установщик скачает `CuberZ-go1.img.gz` с GitHub и запишет на диск.
4. Перезагрузиться и загрузиться с установленного диска — появится экран входа CuberZ go1.

**Вариант 2 — Windows (.exe):**
1. Запустить `CuberZ-go1-Setup.exe` от имени администратора.
2. Выбрать номер диска, ввести `YES`.
3. Дождаться скачивания и записи. Перезагрузиться с этого диска.

Параметры ядра установщика-ISO (для отладки): `czdisk=sda`, `czauto=1`, `czurl=<URL образа>`.

## Исходники в репозитории

```
system/go1/desktop.py      рабочий стол CuberZ go1 (Python/Tk), без установщика
system/go1/init.disk       initramfs: загрузка установленной системы с диска (ext4 + squashfs + overlay)
system/go1/init.live       initramfs: live-загрузка с CD и tmpfs-overlay
system/go1/init.netinst    initramfs: установщик системы на диск (скачивает образ с GitHub)
system/go1/mkinitrd.py     сборка initramfs (busybox + musl + отобранные модули ядра)
system/go1/mkdiskimg.sh    сборка дискового образа CuberZ-go1.img (BIOS + UEFI)
system/go1/mknetinst.sh    сборка установщик-ISO (isolinux + GRUB EFI)
installer/windows/         исходник CuberZ-go1-Setup.exe (C, WinHTTP + zlib)
```
