#!/bin/sh
# Сборка CuberZ-go1-Setup.exe (GUI-установщик, x64)
# Debian/Ubuntu: apt install gcc-mingw-w64-x86-64 libz-mingw-w64-dev python3-pil
set -e
cd "$(dirname "$0")"
python3 make_icon.py 2>/dev/null || true
x86_64-w64-mingw32-windres installer.rc -O coff -o installer.res.o
# zlib линкуется СТАТИЧЕСКИ (libz.a), чтобы .exe не требовал zlib1.dll
x86_64-w64-mingw32-gcc -O2 -Wall -municode -mwindows -o CuberZ-go1-Setup.exe installer_gui.c installer.res.o \
  -lwinhttp -lcomctl32 -lsetupapi -lshell32 -luser32 -lgdi32 -ladvapi32 -lmsimg32 \
  -static-libgcc /usr/x86_64-w64-mingw32/lib/libz.a
echo OK: CuberZ-go1-Setup.exe
