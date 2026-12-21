# GTA IND EOL 63 · profil visual

Pilih satu contoh, `profile32.asi` atau `profile64.asi`. Salin ke `gtaind/plugins/` pada instalasi aktif.
Di **Mods & Engine → ASI (Eksperimental)** pilih **Pindai ulang**, aktifkan **Profil visual x86 / x64**
di bawah nama berkas, lalu buka game. Kedua contoh menghasilkan warna dan jarak kamera yang sama.
Gunakan **Lepas profil x86 / x64** untuk kembali ke sakelar manual. Lepas contoh sebelum menguji warna HUD V.

Contoh ini dibuat khusus untuk port. Mengganti nama plugin Windows biasa tidak menghasilkan profil.
Fungsi `GtaIndProfile` memakai kunci di ECX dan hasil di EAX. Kunci 0 mengembalikan 0x47494e44,
1 adalah bitmask (HUD 1, kamera 2), 2–4 adalah RGB 24-bit darah, armor, napas. Kunci 22–38 memberi jarak
referensi kamera per senjata dalam mm (650–4000, 0 memakai preset). Sniper memakai kamera asli.

Batas per berkas 1 MiB. Interpreter hanya membaca 512 byte pertama fungsi, maksimal 96 langkah per permintaan.
Mendukung operasi integer register 32-bit dan percabangan maju terbatas. Akses memori, impor DLL, pemanggilan
fungsi luar dan eksekusi entry point DLL tidak didukung. Profil yang tidak valid ditolak secara utuh.

Build ulang dari folder contoh dengan LLVM dan LLD di PowerShell

```powershell
clang --target=i686-pc-windows-msvc -c profile.S -o profile32.obj
ld.lld -flavor link /dll /noentry /nodefaultlib /timestamp:0 /export:GtaIndProfile /machine:x86 /out:profile32.asi profile32.obj
clang --target=x86_64-pc-windows-msvc -c profile.S -o profile64.obj
ld.lld -flavor link /dll /noentry /nodefaultlib /timestamp:0 /export:GtaIndProfile /machine:x64 /out:profile64.asi profile64.obj
```
