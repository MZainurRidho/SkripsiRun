# Dokumentasi singkat — Skripsi Run (Endless Runner)

## Persyaratan
- Sistem: Windows 10/11 64-bit (direkomendasikan)
- Compiler: `g++` (MinGW-w64) dengan dukungan C++17. Cek versi dengan `g++ --version`.
- Library yang dipakai (versi yang disertakan / diuji):
	- `SDL2` v2.32.2
	- `SDL2_image` v2.8.2
	- `SDL2_ttf` v2.24.0
- Toolchain: MinGW-w64 atau toolchain GCC serupa untuk Windows

Catatan: jika Anda menggunakan versi library yang berbeda, sesuaikan path `-I` dan `-L` pada perintah compile.

## Compile
Jalankan perintah ini di PowerShell (folder project adalah root):

```powershell
g++ main.cpp -o kekDino.exe -g -I".\SDL2-2.32.2\x86_64-w64-mingw32\include\SDL2" -I".\SDL2_image-2.8.2\x86_64-w64-mingw32\include\SDL2" -I".\SDL2_ttf-2.24.0\x86_64-w64-mingw32\include\SDL2" -L".\SDL2-2.32.2\x86_64-w64-mingw32\lib" -L".\SDL2_image-2.8.2\x86_64-w64-mingw32\lib" -L".\SDL2_ttf-2.24.0\x86_64-w64-mingw32\lib" -lmingw32 -lSDL2main -lSDL2 -lSDL2_image -lSDL2_ttf -static-libgcc -static-libstdc++
```

Setelah berhasil, jalankan `kekDino.exe` di folder yang sama.

## Cara main (kontrol)
- Lompat: `SPACE` atau `UP`
- Slide / nunduk: `DOWN` (tahan untuk terus slide)
- Mulai permainan: klik tombol `PLAY` di menu atau tekan `SPACE`
- Restart setelah Game Over: klik layar atau tekan `SPACE`
- Keluar: klik tombol `X` di pojok kanan atas (atau tutup jendela)

## Fitur singkat
- Skor: +100 poin tiap obstacle lewat dan bertambah terus berdasarkan jarak
- Level & kecepatan: naik tiap ambang skor, membuat permainan makin cepat
- Slide khusus: beberapa rintangan (mis. revisi) harus diduck/slide untuk lolos
- Audio: background music dan jump SFX (WAV direkomendasikan)

## Catatan asset & build
- Letakkan gambar dan WAV di folder `assets/` sesuai nama di kode (`player1.png`, `revisi.png`, `theme.wav`, `jump.wav`, dll.).
- Jika audio tidak berjalan, pastikan file benar-benar WAV (bukan MP3 diganti ekstensi).
- Jika header `<SDL.h>` terlihat merah di VS Code, pastikan IntelliSense punya include path SDL (ada file `.vscode/c_cpp_properties.json`).

## Tips cepat (debug / tuning)
- Ubah kecepatan dasar dengan mengedit `GAME_SPEED` di `main.cpp`.
- Sesuaikan sensitivitas tabrakan dengan `COLLISION_INSET` (lebih besar = lebih longgar).
- Tweak `OBSTACLE_OFFSETS` untuk mengubah tinggi rintangan tertentu.

## Lisensi / Kredit
Kode ini contoh sederhana untuk proyek pribadi. Gunakan dan modifikasi sesuai kebutuhan.

---