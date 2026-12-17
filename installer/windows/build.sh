#!/bin/sh
# Сборка CuberZ-go1-Setup.exe (Debian/Ubuntu: apt install gcc-mingw-w64-x86-64 libz-mingw-w64-dev)
x86_64-w64-mingw32-windres installer.rc -O coff -o installer.res.o
x86_64-w64-mingw32-gcc -O2 -Wall -o CuberZ-go1-Setup.exe installer.c installer.res.o \
  -lwinhttp -L/usr/x86_64-w64-mingw32/lib -lz -static-libgcc
