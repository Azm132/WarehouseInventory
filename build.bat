@echo off
rem Сборка программы «Складской учёт» (MinGW-w64, C++17).
rem Запускать из папки проекта:  build.bat
setlocal

set "CXX=C:\msys64\ucrt64\bin\g++.exe"
set "WINDRES=C:\msys64\ucrt64\bin\windres.exe"
if not exist "%CXX%" (
    echo Не найден компилятор %CXX%. Установите MSYS2 с набором ucrt64.
    exit /b 1
)

set "CXXFLAGS=-std=c++17 -O2 -Wall -Wextra -Wpedantic -DUNICODE -D_UNICODE -D_WIN32_WINNT=0x0601 -finput-charset=UTF-8 -fexec-charset=UTF-8 -Isrc"
set "LIBS=-mwindows -lgdiplus -lgdi32 -lcomctl32 -lcomdlg32 -lole32 -lshell32 -luxtheme -luser32 -lkernel32"
set "SOURCES=src\main.cpp src\MainWindow.cpp src\Dialogs.cpp src\UiDraw.cpp src\Warehouse.cpp src\Item.cpp src\Report.cpp src\Utils.cpp"

if not exist build mkdir build
"%WINDRES%" --include-dir=. src\resource.rc -O coff -o build\resource.o
if errorlevel 1 exit /b 1
"%CXX%" %CXXFLAGS% %SOURCES% build\resource.o -o WarehouseInventory.exe %LIBS%
if errorlevel 1 exit /b 1
echo Готово: WarehouseInventory.exe
endlocal
