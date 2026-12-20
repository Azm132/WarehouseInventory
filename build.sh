#!/usr/bin/env bash
# Сборка программы «Складской учёт» (MinGW-w64, C++17, без сторонних библиотек).
# Запуск из папки проекта:  ./build.sh
set -e

CXX=/c/msys64/ucrt64/bin/g++
WINDRES=/c/msys64/ucrt64/bin/windres

CXXFLAGS="-std=c++17 -O2 -Wall -Wextra -Wpedantic -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -finput-charset=UTF-8 -fexec-charset=UTF-8 -Isrc"
LIBS="-mwindows -lgdiplus -lgdi32 -lcomctl32 -lcomdlg32 -lole32 -lshell32 -luxtheme -luser32 -lkernel32"
SOURCES="src/main.cpp src/MainWindow.cpp src/Dialogs.cpp src/UiDraw.cpp src/Warehouse.cpp src/Item.cpp src/Report.cpp src/Utils.cpp"

mkdir -p build
"$WINDRES" --include-dir=. src/resource.rc -O coff -o build/resource.o
"$CXX" $CXXFLAGS $SOURCES build/resource.o -o WarehouseInventory.exe $LIBS
echo "Готово: WarehouseInventory.exe"
