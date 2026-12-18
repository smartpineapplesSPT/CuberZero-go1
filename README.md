# CuberZero go1

Система **CuberZ go1** (интерфейс в стиле Windows 95). Это основной репозиторий системы.

| Репозиторий | Что там |
|---|---|
| **CuberZero-go1** (этот) | система CuberZ go1: образ диска, установщики, VDI для VirtualBox |
| [CuberZero-go2](https://github.com/smartpineapplesSPT/CuberZero-go2) | заготовка под будущую систему CuberZ go2 |
| [CuberZero-core](https://github.com/smartpineapplesSPT/CuberZero-core) | ядра **gZcore** и слои **lZlayer** |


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
- В системе **нет установщика** — установщик живёт только на ISO/в .exe/в Linux-скрипте. Система сразу грузится в экран входа CuberZ.

## Релизы

### Релиз `go1-installers` — «CuberZ go1 — сборка: все установщики (Windows .exe, Linux, ISO)»

| Файл | Что это |
|---|---|
| `CuberZ-go1-Installer.iso` | Загрузочное ISO (~39 МБ). **Только установщик, системы внутри нет.** Загружается, сам скачивает образ системы с GitHub и записывает на выбранный диск |
| `CuberZ-go1-Setup.exe` / `CuberZ-go1-Setup-v2.exe` | Установщик для Windows (x64, GUI): окно с брендингом, список физических дисков (модель и размер), прогресс-бар, кнопки «Обновить список» / «Установить» / «Выход», подтверждение перед записью. Скачивает образ с GitHub (WinHTTP) и записывает на диск. zlib встроен статически — никаких DLL не нужно. Список дисков — обычный LISTBOX (user32), не зависит от comctl32; окно с WS_CLIPCHILDREN, чтобы перерисовка не затирала список. Запуск от имени администратора (UAC). Диски перечисляются через `\\.\PhysicalDriveN`, при неудаче — через SetupAPI (`GUID_DEVINTERFACE_DISK`) и тома. Версия в заголовке окна (`v1.2`). Если список пуст — смотрите лог `%TEMP%\cuberz-setup.log` |
| `CuberZ-go1-Installer-linux.sh` | Установщик для Linux (bash, sudo): показывает диски, спрашивает диск и `YES`, скачивает образ (curl/wget) и пишет `gunzip | dd` на диск |
| `SHA256SUMS-installers` | Контрольные суммы |

### Релиз `go1` — «CuberZ go1 — система»

| Файл | Что это |
|---|---|
| `CuberZ-go1-Installer.iso` | Установщик-ISO (только установщик) |
| `CuberZ-go1-Setup.exe` / `CuberZ-go1-Setup-v2.exe` | Установщик для Windows (x64) |
| `CuberZ-go1-Installer-linux.sh` | Установщик для Linux |
| `CuberZ-go1.img.gz` | Образ системы (диск 256 МБ, BIOS + UEFI), который скачивают установщики |
| `SHA256SUMS` | Контрольные суммы |

### Ядро и слой — в отдельном репозитории

Ядро **gZcore** и Linux-слой **lZlayer** (а также `initrd-go1.gz`) вынесены в отдельный репозиторий
**[CuberZero-core](https://github.com/smartpineapplesSPT/CuberZero-core)** — релиз `core-go1`.

## Как установить

**Вариант 1 — ISO (CD/DVD или USB):**
1. Записать `CuberZ-go1-Installer.iso` на CD/DVD или USB (Rufus/Etcher/dd).
2. Загрузиться с него. Установщик покажет диски, спросит имя диска (например `sda`) и подтверждение `YES`.
3. Установщик скачает `CuberZ-go1.img.gz` с GitHub и запишет на диск.
4. Перезагрузиться и загрузиться с установленного диска — появится экран входа CuberZ go1.

**Вариант 2 — Windows (.exe):**
1. Запустить `CuberZ-go1-Setup.exe` (UAC-запрос — «Да»).
2. В окне установщика выбрать диск из списка, нажать «Установить» и подтвердить («Да»).
3. Дождаться скачивания и записи (прогресс-бар), перезагрузиться с этого диска.

**Вариант 3 — Linux (.sh):**
```sh
chmod +x CuberZ-go1-Installer-linux.sh
sudo ./CuberZ-go1-Installer-linux.sh            # спросит диск и YES
sudo ./CuberZ-go1-Installer-linux.sh --disk /dev/sdb --yes
```
Ключи: `--disk /dev/sdX`, `--yes`, `--local CuberZ-go1.img.gz`, `--url URL`.

Параметры ядра установщика-ISO (для отладки): `czdisk=sda`, `czauto=1`, `czurl=<URL образа>`.

## Исходный код в репозитории

```
system/go1/desktop.py         рабочий стол CuberZ go1 (Python/Tk), без установщика
system/go1/overlay/           файлы rootfs поверх Alpine: inittab, hostname, network, /root/.profile,
                              cuberz-session, cuberz-xs, opt/cuberz/desktop.py
system/go1/packages.txt       список пакетов Alpine (lZlayer)
system/go1/build-rootfs.sh    сборка lZlayer: alpine-minirootfs + пакеты + overlay -> rootfs.sfs
system/go1/init.disk          initramfs: загрузка установленной системы с диска (ext4 + squashfs + overlay)
system/go1/init.netinst       initramfs: установщик системы на диск (скачивает образ с GitHub)
system/go1/mkinitrd.py        сборка initramfs (busybox + musl + отобранные модули ядра)
system/go1/mkdiskimg.sh       сборка дискового образа CuberZ-go1.img (BIOS + UEFI)
system/go1/mknetinst.sh       сборка установщик-ISO (isolinux + GRUB EFI)
installer/windows/            исходник CuberZ-go1-Setup.exe (C, Win32 GUI: installer_gui.c, WinHTTP + статический zlib, icon.ico, манифест)
installer/linux/              исходник CuberZ-go1-Installer-linux.sh
installer/netinst/            init.netinst установщика-ISO
```

Подробности сборки — в `system/go1/README.md`. При каждом пуше в `main` workflow `.github/workflows/release.yml` заново собирает части из `dist/` и обновляет релизы `go1` и `go1-installers`. Ядро и слой публикуются в репозитории CuberZero-core.


## Запуск в VirtualBox (готовый VDI)

`CuberZ-go1.vdi` (в релизе `go1`, части — `dist/CuberZ-go1.vdi.part-*`) — готовый виртуальный диск для VirtualBox (256 МиБ, 174 МБ):

1. Создайте машину: тип **Other**, версия **Other/Unknown (64-bit)**, память 2048 МБ; на шаге диска выберите «Использовать существующий виртуальный жёсткий диск» → `CuberZ-go1.vdi`.
2. Запускайте — загрузка работает и через BIOS (по умолчанию), и через UEFI (галочка «Enable EFI»).

**VirtualBox и «IO-APIC + timer doesn't work!»**: в VirtualBox ядро иногда падает с этой паникой. В меню GRUB по умолчанию теперь пункт **«CuberZ go1 (VirtualBox, noapic)»** — он грузится и в VirtualBox, и в QEMU. Второй пункт («CuberZ go1 (IO-APIC)») — для железа/QEMU без этого ограничения. Если вместо меню (timeout 5 с) ничего не выбрать — загрузится пункт с `noapic`.

**Загрузка.** BIOS — GRUB в MBR, меню из двух пунктов: «CuberZ go1 (VirtualBox, noapic)» (по умолчанию, 5 с) и «CuberZ go1 (IO-APIC)». UEFI — **systemd-boot** (`EFI\BOOT\BOOTX64.EFI`): ядро и initrd лежат копиями на EFI-разделе (`EFI\BOOT\vmlinuz-lts`, `EFI\BOOT\initrd-lts`), конфиг — `loader\loader.conf` и `loader\entries\*.conf`, те же два пункта. Прежний EFI-GRUB в VirtualBox падал с `error: out of memory.` — поэтому UEFI-загрузчик заменён на systemd-boot.

**VirtualBox: если экран с `error: out of memory.` всё равно появляется** — значит машина всё ещё грузится через EFI. Настройки меняются только у полностью выключенной машины (Машина → Выключить), либо проще командой (Windows, cmd):
```
"C:\Program Files\Oracle\VirtualBox\VBoxManage.exe" modifyvm "CuberZero go1" --firmware bios --chipset piix3 --memory 2048 --cpus 1
```
После этого машина грузится через BIOS (GRUB). Если EFI оставить — теперь работает systemd-boot; на хостах с Hyper-V бывает баг VirtualBox 7.2 с UEFI (2 CPU, память >3500 МБ): помогает `--cpus 1` и `--memory 2048`.

Внутри: MBR с GRUB (BIOS), EFI-раздел FAT16 с `EFI\BOOT\BOOTX64.EFI` (UEFI) и ext4-раздел `CUBERZ_ROOT` со слоями системы.
