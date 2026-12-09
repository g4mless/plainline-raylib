# plainline-raylib

Proyek game raylib di Windows dengan MSYS2 UCRT64.

## Yang sudah terpasang

| Komponen | Versi | Lokasi |
|---|---|---|
| MSYS2 | 20260927 | `C:\msys64` |
| GCC / G++ | 16.2.0 | `C:\msys64\ucrt64\bin` |
| GDB | 18.1 | `C:\msys64\ucrt64\bin` |
| GNU Make | 4.4.1 | `mingw32-make` di `C:\msys64\ucrt64\bin` |
| raylib | 6.2 | header `C:\msys64\ucrt64\include`, lib `C:\msys64\ucrt64\lib`, DLL `C:\msys64\ucrt64\bin` |

`C:\msys64\ucrt64\bin` sudah ditambahkan ke PATH user. **Tutup dan buka ulang
terminal / VSCodium** agar `gcc`, `gdb`, dan `mingw32-make` dikenali.

## Struktur proyek

```
main.c        kode game
songs/        chart.txt + file lagu yang dimainkan game
editor/       chart editor berbasis web (buka editor/index.html di browser)
Makefile      build via mingw32-make
build.bat     build + jalankan (double-click)
libraylib.dll DLL yang dibutuhkan game.exe
glfw3.dll
.vscode/      konfigurasi VSCodium (IntelliSense, build, debug gdb)
```

## Cara build & jalankan

Cara termudah:

```
build.bat
```

Atau lewat terminal:

```
mingw32-make        # build -> game.exe
mingw32-make run    # build lalu jalankan
mingw32-make clean  # hapus game.exe
```

Atau langsung tanpa make:

```
gcc main.c -o game.exe -IC:/msys64/ucrt64/include -LC:/msys64/ucrt64/lib -lraylib -lglfw3 -lgdi32
```

## Lagu & chart

Tiap lagu satu folder: `songs/<nama>/chart.txt` + file lagunya (ogg / mp3 /
wav / flac, path relatif terhadap chart). Semua folder itu muncul di menu
**Select Song** (PLAY di main menu). Tap lagu untuk pilih (preview diputar),
tap lagi atau PLAY untuk main. Langsung main tanpa menu:

- `game.exe path/ke/chart.txt`, atau
- drag & drop `chart.txt` ke jendela game.

Saat main: `R` = restart, `ESC` = kembali ke song select.

Format chart (teks, waktu dalam detik lagu, x = 0..1280):

```
song song.ogg
bpm 120            # hanya dipakai editor (grid)
beatoffset 0.000   # hanya dipakai editor (waktu beat pertama)
tap 2.000 360
slide 2.500 520
chain 3.000 640 4.000
```

### Chart editor

Buka `editor/index.html` di Chrome/Edge (tidak perlu server). Drop file lagu
dan/atau `chart.txt`, set BPM + beat offset, lalu taruh note. **Save chart**
(Ctrl+S) menyimpan `chart.txt` — taruh di folder yang sama dengan lagunya
(mis. `songs/`). Daftar shortcut ada di sidebar editor. Editor juga autosave ke
browser.

Untuk APK Android, isi folder `songs/` otomatis ikut dimasukkan ke assets.

## Di VSCodium

1. Install extension **C/C++** (`ms-vscode.cpptools`) dari marketplace.
2. Buka folder ini, tekan `Ctrl+Shift+B` untuk build.
3. Tekan `F5` untuk debug pakai gdb (breakpoint, step, watch, dll).

## Menambah library lain

Semua paket MSYS2 UCRT64 diawali `mingw-w64-ucrt-x86_64-`:

```
C:\msys64\usr\bin\bash -lc "pacman -S mingw-w64-ucrt-x86_64-<nama-paket>"
```

Contoh: `mingw-w64-ucrt-x86_64-box2d`, `mingw-w64-ucrt-x86_64-cmake`.

Update seluruh sistem:

```
C:\msys64\usr\bin\bash -lc "pacman -Syu"
```

## Build APK Android (GitHub Actions)

Folder `android/` berisi proyek Gradle + `ndk-build`. APK di-build di GitHub
Actions, jadi PC tidak perlu Android SDK / NDK / Android Studio.

1. Push repo ini ke GitHub (publik).
2. Buka tab **Actions** → workflow **Build Android APK** (jalan otomatis tiap
   push, atau klik **Run workflow**).
3. Tunggu run selesai, buka run tersebut, unduh artifact
   **PlainLine-debug-apk** (`app-debug.apk`).
4. Kirim APK ke HP, aktifkan "Install unknown apps", lalu install.

Catatan:

- Sumber game tetap `main.c` di root. Workflow menyalinnya ke
  `android/app/src/main/jni/main.c` sebelum build — edit tetap di root.
- raylib 6.2 di-build otomatis dari source di runner (statis, `arm64-v8a`).
- `minSdk` 29, `targetSdk` 34, NDK 26.1, Gradle 8.9, AGP 8.5.2 (lihat
  `.github/workflows/android.yml` + `android/`).
- Layar tetap 16:9 (letterbox) di rasio HP apa pun; orientasi dikunci
  landscape (`sensorLandscape`).
- Menambah ABI lain (mis. `armeabi-v7a` / emulator `x86_64`): tambahkan di
  `android/app/src/main/jni/Application.mk`, `abiFilters` di
  `android/app/build.gradle`, dan builder raylib di workflow.
- APK ini **debug** (sudah ditandatangani debug key), cukup untuk sideload.
  Untuk Play Store perlu keystore + `assembleRelease`.

## Distribusi game

`game.exe` butuh `libraylib.dll` dan `glfw3.dll` di folder yang sama
(sudah disalin oleh `build.bat`). Bagikan ketiga file itu bersama-sama.

## Catatan teknis

- Paket raylib MSYS2 di-link dinamis ke `libraylib.dll` + `glfw3.dll`,
  jadi opsi `-static` tidak dipakai.
- Game render ke kanvas virtual tetap **1280×720 (16:9)**, lalu di-scale
  + letterbox ke layar asli. Jadi di layar 20:9 / 21:9 muncul bar hitam
  kiri-kanan, di 4:3 bar atas-bawah — gameplay tetap 16:9. Input sentuh
  dikonversi balik ke koordinat virtual, dan sentuhan di area bar diabaikan.
- raylib 6.2 hanya tersedia di repo `ucrt64` / `clang64`, bukan `mingw64` lagi.
- Referensi API: <https://www.raylib.com/cheatsheet/cheatsheet.html>
- Contoh resmi: <https://www.raylib.com/examples.html>
