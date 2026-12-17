# CuberZ go1 — сборка: все установщики (Windows .exe, Linux, ISO)

Сборка со **всеми установщиками** CuberZ go1. Внутри — только установщики; система скачивается с GitHub при установке (из релиза `go1`).

| Файл | Платформа | Что делает |
|---|---|---|
| `CuberZ-go1-Installer.iso` | CD/DVD, USB (BIOS + UEFI) | Загрузочное ISO с установщиком. Системы внутри нет: сам скачивает `CuberZ-go1.img.gz` с GitHub и записывает на выбранный диск |
| `CuberZ-go1-Setup.exe` (то же: `CuberZ-go1-Setup-v2.exe` — новое имя против кэша браузера) | Windows x64 (GUI) | Окно установщика: список дисков (модель, размер), прогресс-бар, кнопки «Обновить список», «Установить», «Выход», подтверждение. Скачивает образ с GitHub (WinHTTP, с редиректами), распаковывает (zlib встроен статически) и записывает на диск. Запуск от имени администратора. Список дисков — обычный LISTBOX (user32) + `WS_CLIPCHILDREN`, чтобы перерисовка окна не затирала список; диски читаются с `GENERIC_READ`, с запасными IOCTL и резервным перечислением через тома. Лог: `%TEMP%\cuberz-setup.log` |
| `CuberZ-go1-Installer-linux.sh` | Linux (bash, root/sudo) | Показывает диски, спрашивает диск и `YES`, скачивает образ (curl/wget) и пишет `gunzip | dd` на диск |
| `SHA256SUMS-installers` | — | Контрольные суммы |

## Как пользоваться

### Windows
1. Запустить `CuberZ-go1-Setup.exe` (UAC-запрос — «Да»).
2. Выбрать диск в списке, нажать «Установить» и подтвердить («Да»).
3. Дождаться скачивания и записи (прогресс-бар), перезагрузиться с этого диска.

### Linux
```sh
chmod +x CuberZ-go1-Installer-linux.sh
sudo ./CuberZ-go1-Installer-linux.sh
```
Или без вопросов: `sudo ./CuberZ-go1-Installer-linux.sh --disk /dev/sdb --yes`.
Ключи: `--disk /dev/sdX`, `--yes`, `--local CuberZ-go1.img.gz`, `--url URL`.

### ISO
1. Записать `CuberZ-go1-Installer.iso` на CD/DVD или USB (Rufus/Etcher/dd).
2. Загрузиться с него, выбрать диск (например `sda`), ввести `YES`.
3. Установщик скачает образ с GitHub и запишет на диск. Перезагрузиться с диска.

Параметры ядра установщика-ISO (отладка): `czdisk=sda`, `czauto=1`, `czurl=<URL образа>`.

## Что ставится

Система **CuberZ go1** (в стиле Windows 95), ядро **gZcore 7.3.9-0-lts**, слой **lZlayer**, загрузчик GRUB (BIOS + UEFI), постоянный overlay на диске.
В установленной системе установщика нет.

Образ системы: релиз `go1` → `CuberZ-go1.img.gz`.
Ядро и Linux-слой отдельно: релиз `core-go1` → `gZcore-7.3.9-0-lts-x86_64.tar.gz`, `lZlayer-go1.sfs`, `initrd-go1.gz`.
