#!/bin/bash
# Builds hpms.exe on Windows.
# Run it inside the "MSYS2 UCRT64" terminal, from the HPMS folder:
#     ./build-windows.sh
# -mwindows = do not open a black console window behind the app
gcc $(pkg-config --cflags gtk+-3.0) src/*.c -o hpms.exe -mwindows $(pkg-config --libs gtk+-3.0)
