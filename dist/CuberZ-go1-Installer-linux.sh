#!/usr/bin/env bash
# CuberZ go1 — установщик системы на диск (Linux)
#
# Скачивает образ системы CuberZ-go1.img.gz с GitHub (или берёт локальный файл)
# и записывает его на выбранный диск (все данные на диске уничтожаются).
#
# Использование:
#   sudo ./CuberZ-go1-Installer-linux.sh
#   sudo ./CuberZ-go1-Installer-linux.sh --disk /dev/sdb --yes
#   sudo ./CuberZ-go1-Installer-linux.sh --local CuberZ-go1.img.gz
#   sudo ./CuberZ-go1-Installer-linux.sh --url https://.../CuberZ-go1.img.gz
set -u

URL="${CZ_URL:-https://github.com/smartpineapplesSPT/CuberZero-go1/releases/download/go1/CuberZ-go1.img.gz}"
DISK=""
YES=0
LOCAL=""
IMG_MIN_BYTES=$((256 * 1024 * 1024))

usage() {
  cat <<'EOF'
CuberZ go1 — установщик системы на диск (Linux)

Использование:
  sudo ./CuberZ-go1-Installer-linux.sh [--disk /dev/sdX] [--yes] [--local FILE] [--url URL]

  --disk /dev/sdX   диск для установки (иначе спросит)
  --yes, -y         не спрашивать подтверждение YES
  --local FILE      использовать уже скачанный CuberZ-go1.img.gz
  --url URL         ссылка на образ (по умолчанию релиз go1 на GitHub)
  -h, --help        эта справка

ВНИМАНИЕ: все данные на выбранном диске будут уничтожены.
EOF
}

while [ $# -gt 0 ]; do
  case "$1" in
    --disk)  DISK="${2:-}"; shift 2 ;;
    --yes|-y) YES=1; shift ;;
    --local) LOCAL="${2:-}"; shift 2 ;;
    --url)   URL="${2:-}"; shift 2 ;;
    -h|--help) usage; exit 0 ;;
    *) echo "Неизвестный аргумент: $1"; usage; exit 1 ;;
  esac
done

if [ "$(id -u)" -ne 0 ]; then
  echo "Нужны права root. Перезапуск через sudo..."
  exec sudo -E bash "$0" "$@"
fi

clear 2>/dev/null || true
echo "======================================================"
echo "        CuberZ go1 - установщик системы на диск"
echo "======================================================"
echo
echo "Доступные диски:"
for d in /sys/block/*; do
  dn=$(basename "$d")
  case "$dn" in loop*|ram*|sr*|zram*|md*|dm-*) continue ;; esac
  [ -b "/dev/$dn" ] || continue
  sz=$(( $(cat "$d/size" 2>/dev/null || echo 0) / 2048 ))
  model=$(cat "$d/device/model" 2>/dev/null | sed 's/ *$//')
  echo "    $dn  -  ${sz} МБ  ${model}"
done
echo

if [ -z "$DISK" ]; then
  read -r -p "Введите имя диска для установки (например, sda): " DISK
  case "$DISK" in
    /dev/*) ;;
    *) DISK="/dev/$DISK" ;;
  esac
fi

if [ ! -b "$DISK" ]; then
  echo "Диск $DISK не найден (нужен блочный диск, например /dev/sdb)."
  exit 1
fi

SIZE=$(blockdev --getsize64 "$DISK" 2>/dev/null || echo 0)
if [ "$SIZE" -lt "$IMG_MIN_BYTES" ]; then
  echo "Диск $DISK слишком мал: нужно не менее 256 МБ."
  exit 1
fi

if [ "$YES" != "1" ]; then
  echo "ВНИМАНИЕ! ВСЕ ДАННЫЕ НА ДИСКЕ $DISK БУДУТ УДАЛЕНЫ!"
  read -r -p "Введите YES для продолжения: " OK
  if [ "$OK" != "YES" ]; then
    echo "Установка отменена."
    exit 1
  fi
fi

TMPFILE=""
if [ -n "$LOCAL" ]; then
  FILE="$LOCAL"
  if [ ! -f "$FILE" ]; then
    echo "Файл $FILE не найден."
    exit 1
  fi
else
  TMPFILE=$(mktemp /tmp/CuberZ-go1.img.gz.XXXXXX)
  trap 'rm -f "$TMPFILE"' EXIT
  FILE="$TMPFILE"
  echo
  echo "Скачивание образа системы: $URL"
  if command -v curl >/dev/null 2>&1; then
    if ! curl -fL --retry 3 --connect-timeout 20 -o "$FILE" "$URL"; then
      echo "ОШИБКА: не удалось скачать образ системы."
      exit 1
    fi
  elif command -v wget >/dev/null 2>&1; then
    if ! wget -O "$FILE" "$URL"; then
      echo "ОШИБКА: не удалось скачать образ системы."
      exit 1
    fi
  else
    echo "ОШИБКА: нужен curl или wget."
    exit 1
  fi
fi
ls -la "$FILE"

# отмонтировать разделы выбранного диска, если они смонтированы
if command -v lsblk >/dev/null 2>&1; then
  for p in $(lsblk -nr -o NAME "$DISK" 2>/dev/null | tail -n +2); do
    umount "/dev/$p" 2>/dev/null || true
  done
fi
umount "${DISK}"?* 2>/dev/null || true

echo
echo "Запись образа на $DISK ..."
if ! gunzip -c "$FILE" | dd of="$DISK" bs=4M conv=fsync 2>/dev/null; then
  echo "ОШИБКА: не удалось записать образ на $DISK."
  exit 1
fi
sync

echo
echo "======================================================"
echo "  Готово! Система CuberZ go1 установлена на $DISK."
echo "  Перезагрузите компьютер и загрузитесь с этого диска."
echo "======================================================"
