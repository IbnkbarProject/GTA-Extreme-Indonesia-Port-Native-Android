# CLEO Smart Auto Controls — v1.1.0 (56)

Tab **AUTO** di menu CLEO (in-game) membaca skrip CLEO yang terpasang dan menawarkan tombolnya. v55 memakai
pencarian pola byte dan membuang banyak tombol karena batas 3 baris per skrip, 2 tombol tunggal, 8 baris per pack,
dan 64 temuan. v56 membaca skrip **mengikuti kodenya**: instruksi demi instruksi, dengan tabel operand yang sama
dengan Plugin Manager (`assets/cleo_opcode_table.tsv`, hasil generate dari `cleo_opcode_table.inc`). Skrip tidak
pernah dijalankan.

## Cara kerja

1. `CleoAutoScanner.unwrap` membuka format terenkripsi yang sudah dikenal v55 (XOR FF, FYP). Dekripsi hanya
   dilakukan sekali.
2. `CleoInputAnalyzer.analyse` memakai walker Plugin Manager (`CleoDependencyScanner.decodeOne`) sambil menangkap
   operand:
   - `raw & 0x7FFF` adalah ID opcode; `raw & 0x8000` adalah flag negasi. Jadi **8AB0 adalah 0AB0 yang dinegasi**
     (koreksi user V56 #2).
   - Grup `00D6`: 0 berarti satu kondisi, 1..7 berarti AND dari n+1 kondisi, 21..27 berarti OR dari n−19 kondisi.
   - Input yang dikenali:
     - `0AB0`/`8AB0` dan `0E3D` untuk tombol keyboard.
     - `00E1` dan `0E3E` untuk tombol pad. Nomor 0..3 adalah stik; 4..19 memakai penomoran 00E1.
     - `0494` untuk stik.
     - `0ADC`/`8ADC` untuk cheat.
     - `0A8D` yang membaca `CKeyboardState` PC (New 0xB73190, Old 0xB72F20, Temp 0xB72CB0). Tabelnya sama
       dengan `pc_keyboard_mirror.h`, dan test membandingkan keduanya.
     - `0AA2` + `0AA4` + `0AA5`/`0AA7` ke `user32.dll` `GetAsyncKeyState`/`GetKeyState` dengan argumen konstan.
   - VK di variabel memakai konstanta `0004`/`0006` pada garis lurus. Nilainya dilupakan di label (target
     lompatan) atau saat perintah lain menyebut variabel itu.
3. Klasifikasi:

| Kelas | Aturan |
|---|---|
| **Kode cheat** | `0ADC`/`8ADC` |
| **Kombinasi** | AND dengan ≥ 2 tombol positif (modifier di depan), atau ≥ 2 tombol pad |
| **Aktivasi** | Tombol tunggal positif, bila skrip tidak punya cheat/kombinasi dan paling banyak 2 tombol sakelar (bukan tombol gerak). OR = alternatif, masing-masing aktivasi |
| **Kontekstual** | AND dari satu tombol dengan kondisi lain (mis. "di dalam mobil") |
| **Kontrol skrip** | Semua tombol lain yang dibaca skrip: tombol menu/arah, tombol gerak, tombol pad tunggal, tombol yang hanya diuji negatif ("(lepas)", key-up) |
| **Tidak terbaca** | VK dari variabel yang tidak diketahui, stik analog, library selain user32 ("skrip berhenti") |

Satu nilai muncul sekali, pada kelasnya yang paling kuat. Satu skrip dibatasi `MAX_FINDINGS` = 256 sebagai batas
keamanan. Tidak ada batas tampilan lain.

## Fallback dan cache

- Bila walk tidak bisa mencapai akhir (opcode tidak dikenal, data di tengah kode), hasil yang dipakai adalah
  pindai pola v55 dengan semua temuannya. Skrip itu ditandai **"analisis sebagian"** beserta alasan dan offset.
- Bila aset tabel tidak bisa dibaca, seluruh tab memakai pindai pola v55 (tanpa batas).
- Hasil di-cache berdasarkan (path, ukuran, mtime, versi tabel), maksimal 512 entri LRU. Pemakai menerima salinan,
  jadi menghapus baris tidak mengubah cache.

## Tampilan tab AUTO

Per skrip, tab menampilkan:
- Judul, nama file, jumlah tombol, dan "analisis sebagian" bila berlaku.
- Baris sakelar (Aktivasi / Kombinasi / Kode cheat), masing-masing diikuti **[+] Shortcut melayang**. [+] membuka
  dialog shortcut melayang yang sudah terisi: kombinasi seperti `TAB+K`, tombol tunggal, atau kata cheat.
  Kombinasi pad tidak punya shortcut melayang.
- Seksi **Kontekstual (n)** dan **Kontrol skrip (n)**. Semua barisnya bisa diketuk.
- Catatan "?" untuk yang tidak terbaca dan "⚠" untuk konflik.

Konflik:
- "K: juga aktivasi di X" berarti tombol yang sama menjadi sakelar dua skrip.
- "K: kontrol di X (kondisi berbeda)" berarti sakelar satu skrip dipakai skrip lain sebagai kontrol.

Shortcut yang sudah ada di `controls_cleo.ini` tidak diulang (aturan v55).

## Hasil di folder v7.1 (host, read-only)

- 78 skrip dibaca, dan walk selesai untuk ke-78 skrip.
- Ke-59 baris v55 tetap tercakup. 11 di antaranya kini lebih tepat:
  - `X` → `RMB+X`, `Z` → `RMB+Z`, `C` → `RMB+C`, dan yang serupa di skrip jutsu (tombol huruf diuji bersama klik
    kanan).
  - `M` → `Ctrl+M` (mission selector).
  - `C` → `Alt+C` (rev_counter).
  - `2`/`3` → `2+3` (carssuper).
- Total yang ditawarkan sekarang 143 tombol.

## Belum dikerjakan (jujur)

- **Pencarian dan favorit di tab AUTO.** Menu CLEO digambar di canvas tanpa kolom teks. Daftarnya sudah bisa
  digulir tanpa batas. Pencarian butuh kolom input baru, dan ini dicatat untuk fase HUD/menu berikutnya.
- **Routing per skrip.** Semua shortcut AUTO bersifat **GLOBAL**: setiap skrip yang menguji tombol itu melihatnya.
  0AB0 membaca state VK bersama, dan edge-latch P01 sudah menjamin setiap skrip melihat tap sekali. Mengirim tombol
  ke satu thread saja membutuhkan target per instance yang belum ada. Konflik ditampilkan sebagai gantinya.
- **Profil mod (label fungsi per mod).** Belum ada label per mod. Label hanya boleh diberikan untuk fingerprint
  yang sudah diverifikasi, dan tidak ada label yang ditebak. Saat ini judul baris memakai nama kelas.
- Tampilan di HP: **PENDING DEVICE TEST**.

## Test

- `tests/java/mu/alma/gtasa/port/CleoSmartAutoTest.java` (REG-230..236), memakai aset tabel asli dan bytecode
  sintetis. Skrip v7.1 dibaca read-only bila folder itu ada.
- Mutasi `tests/mutations/v56_p03_smart_auto.json`: 29 entri.
