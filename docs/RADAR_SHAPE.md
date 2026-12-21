# Bentuk Minimap (Smart Radar Shape) — v1.1.0 (56)

## Masalah

Di v55, sakelar launcher **Rectangular radar** (`KEY_RADAR_RECT`) tersimpan `true` secara global pada setiap
APPLY & SAVE. Setiap instalasi, termasuk GTA SA clean/original dari Game Library, mendapat `radarrect=1`. Akibatnya:

- mask peta dan clamp blip (`Radar.cpp`) menjadi kotak;
- `hud.cpp` tetap menggambar tekstur `radardisc` dari `hud.txd`. Pada game clean tekstur ini berupa cincin bulat.

Hasilnya peta kotak dengan cincin bulat di dalamnya, dan sudut peta keluar dari cincin (screenshot user).
GTA Extreme Indonesia tidak terkena karena `radardisc` di `models/hud.txd`-nya (394.648 B, DXT3 64×64) memang
berbentuk kotak.

## Satu bentuk untuk semuanya

`port/linux/platform/radar_shape.h` (C++98, diuji host) menghasilkan satu **resolved shape** saat game dibuka
(sekali per sesi, tanpa scan per frame). Bentuk itu dipakai oleh:

| Bagian | Pemakai |
|---|---|
| Mask peta | `CRadar::DrawRadarMask` (guarded): 4 sudut seperempat lingkaran 16 langkah (PC: 6), atau tanpa sudut untuk kotak |
| Bingkai | Sejak v61, `PortRadarDrawNativeBorder` menggambar satu bingkai tepat di batas peta. Pada 720p tebal garis kotak 2 piksel dan cincin bulat 6 piksel. Tebal mengikuti tinggi layar dengan minimum 1 piksel. |
| Clamp blip | `CRadar::LimitRadarPoint`: `LimitRadarSquare` hanya untuk kotak; peta penuh (menu) tidak disentuh |
| Tap radar | `PortRadarTick`: `PortRadarOnRadar`; pada radar bulat, sudut tidak menangkap sentuhan |
| Lebar radar | `PortRadarWidthScale`: lingkaran sempurna (0,831/0,831) kecuali ini memang mengatur `RadarWidthScale` (nilai bawaan fix 0,80354 membuat radar 3,3% lebih sempit = oval) |
| Launcher | status di bawah pilihan (`RadarShapeSetting.status`) |
| HUD Editor | pratinjau lingkaran/kotak di kotak radar (`HudLayoutManager.radarBox`, di dalam zona MINIMAP yang dicadangkan) |

## Pilihan "BENTUK MINIMAP" (per instalasi)

Pilihan ada di kartu NATIVE ENGINE MODS, di tempat sakelar lama:

- **OTOMATIS** (bawaan): ditentukan dari bukti.
- **BULAT (ORIGINAL)**.
- **KOTAK (RECTANGULAR)**.

Nilai disimpan di prefs `radar_shape.<installationId>`. Saat instalasi aktif diganti, nilai instalasi itu yang dimuat.

`launcher.conf` berisi `radarshape=` (main.c → `GTASA_PORT_RADARSHAPE`), `radarrect=` (kompatibilitas: 1 hanya untuk
KOTAK) dan `install_id=` (untuk baris log). Perubahan berlaku saat game dibuka lagi. Pilihan ini sengaja tidak diterapkan
langsung, karena tekstur HUD sudah dimuat dan mask sudah dibangun.

### OTOMATIS: bukti, bukan nama folder

1. File `hud.txd` yang benar-benar dibuka game: override modloader (`PortModLoaderFile`) atau `models/hud.txd`.
   Alpha `radardisc` didekode (DXT1/3/5, 8888, 1555, 4444, PAL8; 565/888 = blok opak). Lalu dibandingkan jarak dari
   sudut luar ke piksel opak pertama di diagonal dan di tepi. Cincin bulat = diagonal jauh lebih dalam (≥15%).
   Kotak = sama (±6%). Selain itu = tidak jelas.
2. Jika `radardisc` tidak jelas atau hilang: `radarrect.asi` (root atau `scripts/`) → kotak.
3. Selain itu: **bulat** (bentuk asli game).

Mode Otomatis memakai tekstur aktif untuk menentukan bentuk. Baik pilihan otomatis maupun manual memakai satu bingkai native.
Tidak pernah ada dua bingkai.

Jawaban game ditulis ke `<game>/user/radar_shape.txt` (`configured`, `resolved`, `disc`, `border`, `asi`, `reason`).
Launcher dan HUD Editor memakainya untuk menampilkan hasil OTOMATIS instalasi itu. Catatan yang dibuat dengan pilihan
lain tidak dianggap jawaban OTOMATIS. Sebelum ada catatan, launcher menampilkan *perkiraan*.

### Log

Satu baris saat startup:

```
[radar] installation <id>; configured <auto|round|square>; hud.txd <path> (<bytes> bytes): radardisc <round|square|unknown|missing>;
radarrect.asi <yes|no>; resolved <round|square> (<alasan>); mask <...>; border <...>; scale <x>; screen <w>x<h>
```

## Migrasi dari v55 (sekali, idempoten)

- `radarrect` **false** selalu pilihan pemain. Setiap instalasi yang sudah ada mendapat **BULAT**.
- `radarrect` **true** atau belum pernah disimpan tidak bisa dibedakan dari bawaan, jadi semua instalasi mendapat
  **OTOMATIS**. GTA EI tetap kotak (dari `radardisc`-nya), game clean menjadi bulat.
- Instalasi yang ditambahkan kemudian mulai dari OTOMATIS, tidak mewarisi nilai global lama.
- Nilai per instalasi yang sudah ada tidak ditimpa. Penanda `radar_shape_migrated` mencegah migrasi berjalan dua kali.
- Layout HUD, shortcut, panel, ukuran radar dan backup `hud_layout.ini` tidak disentuh. Bentuk minimap tidak masuk
  `hud_layout.ini`, sehingga format backup tidak berubah.
- Nilai rusak dibaca sebagai OTOMATIS. Pemain dapat kembali ke OTOMATIS kapan saja.
- `KEY_RADAR_RECT` tetap ditulis (kotak kecuali BULAT) untuk launcher/engine lama.

## Pengujian

- `tests/cpp/test_radar_shape.cpp` (REG-254…259):
  - konfigurasi dan legacy;
  - matriks Resolve (24 kombinasi);
  - klasifikasi alpha dan TXD sintetis di 8 format, termasuk file rusak/terpotong;
  - `hud.txd` GTA EI asli dibaca read-only (dilewati bila tidak ada);
  - geometri mask = ring, tap, tebal bingkai;
  - tanpa oval di 11 resolusi × 4 skala;
  - wiring guarded Radar.cpp/hud.cpp/gtaind_mods.cpp/osw_linux.cpp.
- `tests/java/.../RadarShapeSettingTest.java` (REG-260…263):
  - per instalasi, migrasi, `launcher.conf`, catatan game, pratinjau;
  - wiring GateActivity/main.c/HUD Editor;
  - kotak radar persegi dan berada di dalam zona MINIMAP (11 resolusi × 4 skala × PC/Android).
- Mutasi: `tests/mutations/v56_p08_radar_shape.json`, 36 entri.
- Tidak ada mutasi "safe area diabaikan" khusus radar. Posisi radar memakai koordinat HUD game, bukan inset; inset
  dipakai oleh penempatan tombol (mutasi P07/P08).
- Runtime HP: **PENDING DEVICE TEST** (`docs/DEVICE_TEST_CHECKLIST.md`, bagian v1.1.0 (56) Bentuk Minimap).
