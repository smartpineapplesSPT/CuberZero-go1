# CuberZ go1: запуск графического рабочего стола на tty1
if [ -z "$DISPLAY" ] && [ "$(tty 2>/dev/null)" = "/dev/tty1" ]; then
  exec startx /usr/local/bin/cuberz-xs -- :0 vt1 -keeptty -nolisten tcp >/tmp/cuberz-xorg.log 2>&1
fi
