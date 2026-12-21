# Streaming di udara — v1.1.0 (56) P05

Status: **host-tested; perilaku di HP = PENDING DEVICE TEST.**

## Gejala

Saat terbang (helikopter/pesawat di atas kota), gedung dan objek di dekat kamera bisa hilang atau tinggal LOD kasar.

## Penyebab menurut source (belum dibuktikan di HP)

- `CRenderer::ConstructRenderList` (src/Game/Core/Renderer.cpp) menyalakan `ms_bInTheSky` bila pemain **di dalam
  kendaraan**, lebih dari 50 m di atas tanah dan lebih dari 10 m di atas bangunan.
- Selama `ms_bInTheSky` menyala, `ScanSectorList` **tidak pernah** meminta model `ENTITY_STREAM_MODEL`. Entitas yang
  HD-nya belum dimuat hanya tampil sebagai LOD-nya, atau tidak tampil sama sekali bila tidak punya LOD.
- `CStreaming::Update` (src/Game/Renderer/streaming.cpp) di atas 50 m hanya menambahkan LOD
  (`AddLodsToRequestList`), tidak model penuh.

Begitulah perilaku PC. Di HP, memori streaming lebih kecil dan model yang dibuang lebih cepat hilang.

## Perbaikan

Kebijakan murni dan host-testable ada di `port/linux/platform/aerial_policy.h`. Pemanggilnya hanya di `Renderer.cpp`,
di bawah `#if defined(PLATFORM_LINUX)`, dengan baris PC tetap utuh di `#else`.

| Aturan | Nilai |
|---|---|
| Masuk mode udara | `ms_bInTheSky` menyala terus selama ≥ 400 ms. Hover di tepi 50 m tidak membuat flapping; sebelum itu berlaku aturan darat. |
| Keluar | Seketika. Setelah `ms_bInTheSky` mati, berlaku aturan darat. |
| Diminta | Entitas terlihat ≤ 140 m dari kamera, atau ≤ 110 m dari titik depan (posisi + kecepatan × 2,5 s, maks 220 m). |
| Budget | Maks 6 permintaan baru per frame. Model yang sudah dimuat cukup "disentuh" (tetap dipakai) tanpa memotong budget. |
| Memori | Memori streaming > 85 % budget → tidak ada permintaan baru; sentuhan tetap. |
| Prioritas | `m_loadingPriority` **tidak** dinaikkan di udara, supaya permintaan LOD milik `CStreaming::Update` tetap jalan. |
| Tidak diubah | Jarak pandang global, budget memori, occlusion, aturan LOD > 50 m di `streaming.cpp`. Memuat sektor utuh di ketinggian terlalu mahal; permintaan per entitas yang terlihat lebih terarah. |

Jatuh bebas dan parasut berjalan kaki, jadi tidak pernah "di udara" menurut tes PC; keduanya memakai aturan darat.

## Diagnostik (opt-in)

Plugin Manager → laporan → **"Diagnostik streaming udara (port.log)"** menulis `launcher.conf aerial_trace=1` →
`GTASA_PORT_AERIAL_TRACE`. Isi baris `[aerial]`:

- masuk/keluar mode udara, dengan posisi dan kecepatan;
- ringkasan tiap 2 detik selama di udara: jumlah jawaban near/ahead/touch/far/budget/memory/ground dan memori
  streaming MB.

Batas: maks 600 baris per sesi. Default OFF; saat OFF biayanya satu cek per frame.

## Test

- `tests/cpp/test_aerial_policy.cpp` (REG-246..249): kebijakan dasar, look-ahead dan memori, skenario terbang (lepas
  landas → atap → hover di tepi → mendarat → lompat/parasut), serta wiring guard.
- Mutasi: `tests/mutations/v56_p05_aerial.json`, 17 mutasi, semuanya tertangkap.

## Checklist HP (PENDING DEVICE TEST)

- Heli di atas Los Santos/San Fierro: gedung di depan dan di bawah tidak hilang.
- Hover sekitar 50 m: tidak ada kedip pop-in/pop-out.
- Pesawat cepat: tidak stutter berat.
- Parasut/jatuh bebas: tidak ada perubahan.
- Dengan `aerial_trace=1`, kirim `port.log` beserta baris `[aerial]`.
