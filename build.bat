@echo off
setlocal
rem Build lalu jalankan game. Butuh C:\msys64\ucrt64\bin di PATH.

where gcc >nul 2>nul
if errorlevel 1 (
    echo [ERROR] gcc tidak ditemukan. Pastikan C:\msys64\ucrt64\bin ada di PATH.
    echo Tutup dan buka ulang terminal ini setelah PATH diubah.
    pause
    exit /b 1
)

gcc -std=c99 -O2 -Wall -Wextra main.c menu.c songselect.c -o game.exe ^
    -IC:/msys64/ucrt64/include -LC:/msys64/ucrt64/lib ^
    -lraylib -lglfw3 -lgdi32
if errorlevel 1 (
    echo [ERROR] Build gagal.
    pause
    exit /b 1
)

rem Salin DLL supaya folder ini bisa dipindah/dibagikan
copy /Y C:\msys64\ucrt64\bin\libraylib.dll . >nul
copy /Y C:\msys64\ucrt64\bin\glfw3.dll . >nul

echo Build sukses: game.exe
game.exe
