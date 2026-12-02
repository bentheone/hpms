#!/bin/bash
PKG=/opt/local/bin/pkg-config
cc $($PKG --cflags gtk+-3.0) src/*.c -o hpms $($PKG --libs gtk+-3.0)
