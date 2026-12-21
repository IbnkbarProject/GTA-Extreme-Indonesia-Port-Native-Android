# Kompatibilitas CLEO+ & NewOpcodes — GTA Extreme Indonesia v1.1.0 (55)

> Dibuat otomatis oleh `port/android/tools/gen_cleo_opcode_table.py` dari `cleo_ext_status.def`, `cleo.cpp`, dan tabel faktual Sanny Builder Library (sa.json 1.70, SHA-256 `8a408056619581baa5415a547435da8846fdc561e12b7230ab48fb7f87947168`, https://library.sannybuilder.com/#/sa; berkas JSON-nya tidak ada di repo). Jangan diedit manual.

Implementasi ini **kompatibel CLEO+**, ditulis clean-room dari daftar perintah publik dan engine native build ini; bukan port kode CLEO+ (JuniorDjjr) atau NewOpcodes. `CLEO+.cleo`/`NewOpcodes.cleo` Windows tidak pernah dijalankan. Status di bawah adalah status build ini, **bukan** bukti berjalan di HP: semua baris berstatus selain UNSUPPORTED/AMBIGUOUS teruji di host (`tests/cpp/test_cleo_ext*.cpp`), uji perangkat = PENDING DEVICE TEST.

## Ringkasan

| Ekstensi | Entri | NATIVE | TRANSLATED | EMULATED | UNSUPPORTED | AMBIGUOUS | Teruji host | Uji HP |
|---|---|---|---|---|---|---|---|---|
| CLEO+ | 318 | 38 | 9 | 16 | 226 | 29 | 63/318 | pending 63 |
| NewOpcodes | 115 | 4 | 3 | 0 | 79 | 29 | 7/115 | pending 7 |
| **Gabungan (ID unik)** | 397 | 38 | 12 | 16 | 302 | 29 | 66/397 | pending 66 |

- Total entri 433 = CLEO+ 318 + NewOpcodes 115; ID unik 397; ID bersama 36, di antaranya 5 identik nama + operand (0D0F, 0D10, 0D32, 0D39, 0D59). ID bersama tidak dihitung ganda di baris gabungan.
- Persentase didukung (ID unik): 66 dari 397 (16.6%).
- Perintah CLEO yang sudah ditangani `cleo.cpp` (0A8C–0B1D, 0DD5–0DDE, dst.) **selalu** diprioritaskan: dispatcher ekstensi hanya dipanggil dari `default:` sehingga tidak pernah melihat perintah itu (mis. 0A9D READ_FILE di MPACK5/MPACK9).
- Konteks `NEEDS_THREAD`: dari main.scm / mission pack / DYOM perintah itu ditolak dengan alasan `needs_cleo_thread` (tanpa owner palsu). Konteks `ANY` juga berjalan untuk skrip game.

## Arti status

- **NATIVE**: fungsi/field engine itu sendiri.
- **TRANSLATED**: data engine dibentuk ulang (enum, satuan, urutan operand).
- **EMULATED**: state disimpan build ini sendiri (list), dibebaskan saat skrip berhenti / New Game.
- **UNSUPPORTED**: tidak ada di build ini. Skrip CLEO berhenti, skrip game di-park, log `[cleo-ext] … status=unsupported reason=…`. Tidak pernah sukses palsu.
- **AMBIGUOUS**: ID didefinisikan berbeda oleh CLEO+ dan NewOpcodes; tidak ditebak.

## Alasan UNSUPPORTED

- `engine_events_not_ported` (19 entri): event engine (callback skrip) belum diport
- `needs_entity_lifetime_hook` (9 entri): butuh hook umur entitas (variabel tambahan per entitas) yang belum ada
- `not_implemented` (148 entri): belum diimplementasikan: semantik belum diverifikasi untuk build ini
- `pc_input` (2 entri): input khusus PC (clipboard, mouse)
- `pc_memory` (74 entri): butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini
- `render_not_ported` (53 entri): jalur gambar/tekstur/objek render khusus PC belum diport
- `shared_id_differs` (58 entri): ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak

## Panduan pengguna: mod mana yang masih butuh dukungan tambahan

1. Buka **MODS › KELOLA MOD › PLUGIN & KOMPATIBILITAS**. Bagian SCRIPT SYSTEMS menampilkan setiap skrip `.cs` dengan status hasil pindai: `BUILT-IN`, `NATIVE PARTIAL`, `POTENTIALLY COMPATIBLE`, `UNSUPPORTED COMMAND DETECTED`, `ANALYSIS INCOMPLETE` atau `DISABLED`.
2. `UNSUPPORTED COMMAND DETECTED` menyebut ID perintahnya. Cari ID itu di tabel di bawah untuk alasannya. Skrip seperti ini akan berhenti saat mencapai perintah itu.
3. `ANALYSIS INCOMPLETE` berarti pemindai tidak bisa membaca skrip sampai habis tanpa menebak (perintah tak dikenal, data tertanam, enkripsi lain). Skrip itu belum tentu rusak.
4. Status pindai bukan bukti berjalan. Status LOADED/RUNNING/RUNTIME ERROR hanya datang dari sesi terakhir (`runtime_status.json`).
5. Perintah yang butuh memori PC (`pc_memory`) tidak akan dibuka di build ini demi keamanan.

## Matriks per perintah

| ID | Nama | Ekstensi | Input | Output | Kondisi | Konteks | Status | Catatan / alasan |
|---|---|---|---|---|---|---|---|---|
| 0B20 | READ_CLIPBOARD_DATA | CLEO+ | address:int, number:int | - | - | ANY | UNSUPPORTED | input khusus PC (clipboard, mouse) |
| 0B21 | WRITE_CLIPBOARD_DATA | CLEO+ | address:int, number:int | - | - | ANY | UNSUPPORTED | input khusus PC (clipboard, mouse) |
| 0D00 | MULTIPLY_MATRICES | NewOpcodes | matrixA:Matrix, matrixB:Matrix | handle:Matrix | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D01 | ROTATE_MATRIX_ON_AXIS | CLEO+ | matrix:int, x:float, y:float, z:float, angle:float, rwCombine:RwCombine | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D01 | ROTATE_MATRIX_ON_AXIS | NewOpcodes | self:Matrix, axisX:float, axisY:float, axisZ:float, angle:float, combineOp:RwCombine | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D02 | GET_MATRIX_X_ANGLE | CLEO+ | matrix:int | angle:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D02 | GET_MATRIX_X_ANGLE | NewOpcodes | self:Matrix | xAngle:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D03 | GET_MATRIX_Y_ANGLE | CLEO+ | matrix:int | angle:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D03 | GET_MATRIX_Y_ANGLE | NewOpcodes | self:Matrix | yAngle:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D04 | GET_MATRIX_Z_ANGLE | CLEO+ | matrix:int | angle:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D04 | GET_MATRIX_Z_ANGLE | NewOpcodes | self:Matrix | zAngle:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D05 | SET_MATRIX_POSITION | NewOpcodes | self:Matrix, x:float, y:float, z:float | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D06 | GET_MATRIX_POSITION | NewOpcodes | matrix:Matrix | x:float, y:float, z:float | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D07 | GET_COORDS_OFFSETS_RELATIVE_TO_MATRIX | NewOpcodes | x:float, y:float, z:float, matrix:Matrix | x:float, y:float, z:float | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D08 | SET_MATRIX_ROTATION | NewOpcodes | self:Matrix, x:float, y:float, z:float | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D09 | COPY_MATRIX | NewOpcodes | self:Matrix, destination:Matrix | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D0A | GET_OFFSET_FROM_MATRIX_IN_WORLD_COORDS | CLEO+ | matrix:int, x:float, y:float, z:float | x:float, y:float, z:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D0A | GET_OFFSET_FROM_MATRIX_IN_WORLD_COORDS | NewOpcodes | self:Matrix, x:float, y:float, z:float | x:float, y:float, z:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D0B | GET_CHAR_BONE_MATRIX | CLEO+ | self:Char, pedBone:PedBone | matrix:int | ya | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D0B | GET_CHAR_BONE_MATRIX | NewOpcodes | char:Char, bone:PedBone | matrix:any | ya | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D0C | GET_CAR_COMPONENT_MATRIX | NewOpcodes | self:Car, componentName:string | handle:Matrix | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D0D | GET_CAR_COMPONENT | NewOpcodes | self:Car, name:string | handle:Component | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D0E | SET_CAR_COMPONENT_STATE | NewOpcodes | car:Car, component:string, state:ComponentStates | - | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D0F | SET_CAR_MODEL_ALPHA | CLEO+ | self:Car, alpha:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D0F | SET_CAR_MODEL_ALPHA | NewOpcodes | car:Car, alpha:int | - | ya | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D10 | SET_CHAR_MODEL_ALPHA | CLEO+ | self:Char, alpha:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D10 | SET_CHAR_MODEL_ALPHA | NewOpcodes | char:Char, alpha:int | - | ya | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D11 | SET_OBJECT_MODEL_ALPHA | CLEO+ | self:Object, alpha:int | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D11 | SET_OBJECT_MODEL_ALPHA | NewOpcodes | object:Object, alpha:any | - | ya | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D12 | SET_CAR_COMPONENT_MODEL_ALPHA | NewOpcodes | self:Car, componentName:string, alpha:int | - | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D13 | SET_MATRIX_X_ROTATION | NewOpcodes | matrix:any, angle:float | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D14 | SET_MATRIX_Y_ROTATION | NewOpcodes | matrix:any, angle:float | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D15 | SET_MATRIX_Z_ROTATION | NewOpcodes | matrix:any, angle:float | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D16 | SET_MATRIX_ROTATION_FROM_QUAT | CLEO+ | matrix:int, quat:int | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D16 | SET_MATRIX_ROTATION_FROM_QUAT | NewOpcodes | matrix:any, quat:any | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D17 | SET_QUAT_FROM_MATRIX | CLEO+ | quat:int, matrix:int | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D17 | SET_QUAT_FROM_MATRIX | NewOpcodes | matrix:any, quat:any | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D18 | ROTATE_QUAT_ON_AXIS | CLEO+ | quat:int, x:float, y:float, z:float, angle:float, rwCombine:RwCombine | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D18 | ROTATE_QUAT_ON_AXIS | NewOpcodes | quat:any, x:float, y:float, z:float, angle:float, combineOp:RwCombine | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D19 | GET_NORMALISED_QUAT | CLEO+ | quat:int | quat:int | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D19 | GET_NORMALISED_QUAT | NewOpcodes | quat:any | quat:any | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D1A | MULTIPLY_QUATS | CLEO+ | quat1:int, quat2:int | quatResult:int | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D1A | MULTIPLY_QUATS | NewOpcodes | quat1:any, quat2:any | quat:any | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D1B | GET_ENTITY_TYPE_AND_CLASS | NewOpcodes | entity:any | type:EntityTypes, class:EntityClasses | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D1C | NORMALISE_VECTOR | NewOpcodes | vector:any | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D1D | INTERPOLATE_MATRIX | NewOpcodes | slerp:any, matrix1:any, matrix2:any, t:float | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D1E | QUAT_SLERP | CLEO+ | from:int, to:int, lambda:float | result:int | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D1E | QUAT_SLERP | NewOpcodes | quatSlerp:any, fromQuat:any, toQuat:any, t:float | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D1F | GET_COMPONENT_CHILD_COMPONENT | NewOpcodes | self:Component | child:Component | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D20 | GET_COMPONENT_NEXT_COMPONENT | NewOpcodes | self:Component | nextComponent:Component | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D21 | GET_COMPONENT_NAME | NewOpcodes | self:Component | name:string | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D22 | GET_COMPONENT_WORLD_MATRIX | NewOpcodes | self:Component | worldMatrix:any | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D23 | GET_COMPONENT_MODELLING_MATRIX | NewOpcodes | self:Component | modellingMatrix:any | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D24 | INITIALISE_QUAT | CLEO+ | quat:int, x:float, y:float, z:float, real:float | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D24 | INITIALISE_QUAT | NewOpcodes | quat:any, x:float, y:float, z:float, angle:float | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D25 | INITIALISE_MATRIX | NewOpcodes | matrix:any, a:float, b:float, c:float, d:int, e:float, f:float, g:float, h:int, i:float, j:float, k:float, l:int, m:float, n:float, o:float, p:int | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D26 | INITIALISE_VECTOR | NewOpcodes | vector:any, x:float, y:float, z:float | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D27 | COPY_MEMORY | CLEO+ | src:int, dest:int, size:int | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D27 | MEMCPY | NewOpcodes | source:any, destination:any, size:int | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D28 | GET_VECTOR_ELEMENTS | NewOpcodes | vector:any | x:float, y:float, z:float | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D29 | GET_QUAT_ELEMENTS | CLEO+ | quat:int | x:float, y:float, z:float, real:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D29 | GET_QUAT_ELEMENTS | NewOpcodes | quat:any | x:float, y:float, z:float, angle:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D2A | GET_CAR_NUM_COLLIDED_ENTITIES | NewOpcodes | car:Car | numCollidedEntities:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D2B | GET_CHAR_NUM_COLLIDED_ENTITIES | NewOpcodes | char:Char | numCollidedEntities:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D2C | GET_OBJECT_NUM_COLLIDED_ENTITIES | NewOpcodes | object:Object | numCollidedEntities:any | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D2D | GET_LOCAL_TIME | CLEO+ | - | year:int, month:int, weekDay:int, day:int, hour:int, minute:int, second:int, millisecond:int | - | ANY | NATIVE | local time of the device |
| 0D2D | GET_LOCAL_TIME | NewOpcodes | - | year:any, month:any, dayOfWeek:any, day:any, hour:any, minute:any, second:any, milliseconds:any | - | ANY | NATIVE | local time of the device |
| 0D2E | SET_SCRIPT_VAR | CLEO+ | scriptPointer:int, varIndex:int, value:any | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D2E | SET_THREAD_VAR | NewOpcodes | thread:any, var:int, value:any | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D2F | GET_SCRIPT_VAR | CLEO+ | scriptPointer:int, varIndex:int | result:any | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D2F | GET_THREAD_VAR | NewOpcodes | thread:any, var:int | result:any | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D30 | GET_CHAR_BONE | CLEO+ | self:Char, pedBone:PedBone | address:int | ya | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D30 | GET_CHAR_BONE | NewOpcodes | char:Char, bone:PedBone | bone:PedBone | ya | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D31 | GET_BONE_OFFSET_VECTOR | CLEO+ | pedBone:PedBone | offsetVector:int | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D31 | GET_BONE_OFFSET | NewOpcodes | bone:any | offsetVector:any | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D32 | GET_BONE_QUAT | CLEO+ | bone:int | quat:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D32 | GET_BONE_QUAT | NewOpcodes | bone:int | quat:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D33 | SET_CAR_DOOR_WINDOW_STATE | CLEO+ | self:Car, door:CarNodeDoor, state:bool | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D33 | SET_CAR_DOOR_WINDOW_STATE | NewOpcodes | car:Car, door:VehicleDoors, windowState:WeaponState | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D34 | GET_CAR_COLLIDED_ENTITIES | NewOpcodes | car:Car | entity0:int, entity1:int, entity2:int, entity3:int, entity4:int, entity5:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D35 | GET_CHAR_COLLIDED_ENTITIES | NewOpcodes | char:Char | entity0:int, entity1:int, entity2:int, entity3:int, entity4:int, entity5:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D36 | GET_OBJECT_COLLIDED_ENTITIES | NewOpcodes | object:Object | entity0:int, entity1:int, entity2:int, entity3:int, entity4:int, entity5:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D37 | WRITE_STRUCT_PARAM | CLEO+ | address:int, index:int, value:int | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D37 | SET_STRUCT_PARAM | NewOpcodes | struct:int, param:int, value:any | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D38 | READ_STRUCT_PARAM | CLEO+ | address:int, index:int | value:int | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D38 | GET_STRUCT_PARAM | NewOpcodes | struc:int, param:int | value:any | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D39 | GET_CHAR_MAX_HEALTH | CLEO+ | self:Char | maxHealth:float | - | ANY | NATIVE | CPed max health |
| 0D39 | GET_CHAR_MAX_HEALTH | NewOpcodes | char:Char | maxHealth:float | - | ANY | NATIVE | CPed max health |
| 0D3A | GET_COLLISION_BETWEEN_POINTS | CLEO+ | fromX:float, fromY:float, fromZ:float, toX:float, toY:float, toZ:float, buildings:bool, vehicles:bool, peds:bool, objects:bool, dummies:bool, seeThroughCheck:bool, cameraIgnoreCheck:bool, shotThroughCheck:bool, entityToIgnore:int, colPoint:int | outX:float, outY:float, outZ:float, entity:int | ya | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D3A | GET_COLLISION_BETWEEN_POINTS | NewOpcodes | fromX:float, fromY:float, fromZ:float, toX:float, toY:float, toZ:float, buildings:bool, vehicles:bool, peds:bool, objects:bool, dummies:bool, seeThroughCheck:bool, cameraIgnoreCheck:bool, shotThroughCheck:bool, entityToIgnore:int, colPoint:int | outX:float, outY:float, outZ:float, entity:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D3B | GET_COLPOINT_NORMAL_VECTOR | CLEO+ | colPoint:int | x:float, y:float, z:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D3B | GET_COL_DATA_NORMAL_VECTOR | NewOpcodes | colPoint:int | x:float, y:float, z:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D3C | GET_COLPOINT_SURFACE | CLEO+ | colPoint:int | surfaceType:SurfaceType | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D3C | GET_COL_DATA_SURFACE | NewOpcodes | colpoint:int | surface:SurfaceType | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D3D | GET_COL_DATA_LIGHTING | NewOpcodes | colPoint:int | lighting:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D3E | GET_COLPOINT_DEPTH | CLEO+ | colPoint:int | depth:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D3E | GET_COL_DATA_DEPTH | NewOpcodes | colPoint:int | depth:float | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D3F | FIND_INTERSECTION_BETWEEN_CIRCLES | NewOpcodes | x1:float, y1:float, r1:float, x2:float, y2:float, r2:float | p1X:float, p1Y:float, p2X:float, p2Y:float | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D40 | DRAW_SHAPE | NewOpcodes | type:int, texture:int, numVerts:int, pVerts:int, vertexAlpha:int, srcBlend:BlendValues, dstBlend:BlendValues, unused:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D41 | SETUP_SHAPE_VERTEX | NewOpcodes | shape:any, vertex:int, x:float, y:float, z:float, rhw:float, r:int, g:int, b:int, a:int, u:float, v:float, invertX:bool, invertY:bool | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D42 | LOAD_TXD | NewOpcodes | txd:string, path:string | - | ya | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D43 | GET_TXD_ID | NewOpcodes | txd:string | id:int | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D44 | FIND_TEXTURE_IN_TXD_WITH_NAME | NewOpcodes | texture:string, dictionary:string | texture:int | ya | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D45 | ROTATE_SHAPE_VERTICES | NewOpcodes | shape:any, numVerts:int, x:float, y:float, angle:float | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D46 | FIND_TEXTURE_IN_TXD_WITH_ID | NewOpcodes | texture:string, dictionary:int | texture:int | ya | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D47 | GET_MODEL_TXD_ID | NewOpcodes | model:model_any | txdId:int | ya | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D48 | GET_MODEL_CRC | NewOpcodes | model:model_any | crc32Key:int | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D49 | STRING_CMP | NewOpcodes | strA:string, strB:string | result:bool | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D4A | STRING_CAT | NewOpcodes | string:string, append:string | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D4B | STRING_STR | NewOpcodes | string:string, substring:string | result:int | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D4C | GET_STRING_LENGTH | CLEO+ | text:string | length:int | - | ANY | NATIVE | strlen of the string operand |
| 0D4C | STRING_LEN | NewOpcodes | string:string | length:int | - | ANY | NATIVE | strlen of the string operand |
| 0D4D | COPY_STRING | CLEO+ | string:string, address:int | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D4D | STRING_CPY | NewOpcodes | source:string, destination:string | - | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D4E | READ_STRUCT_OFFSET | CLEO+ | address:int, offset:int, size:int | result:any | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D4E | GET_STRUCT_FIELD | NewOpcodes | struct:any, offset:int, size:int | result:any | - | ANY | AMBIGUOUS | ID sama di CLEO+ dan NewOpcodes dengan arti berbeda: tidak ditebak |
| 0D4F | SET_STRUCT_FIELD | NewOpcodes | struct:int, offset:int, size:int, value:any | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D50 | DRAW_TEMPORARY_SHADOW | NewOpcodes | type:ShadowTypes, x:float, y:float, z:float, width:float, height:float, rotation:float, distance:float, texture:ShadowTextures, intensity:int, red:int, blue:int, green:int, shadowData:any | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D51 | DRAW_PERMANENT_SHADOW | NewOpcodes | type:ShadowTypes, x:float, y:float, z:float, width:float, height:float, rotation:float, distance:float, texture:ShadowTextures, intensity:int, red:int, green:int, blue:int, time:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D52 | DRAW_TEMPORARY_LIGHT | NewOpcodes | type:LightTypes, x:float, y:float, z:float, dirX:float, dirY:float, dirZ:float, radius:float, red:int, blue:int, green:int, affectEntity:int | - | - | ANY | TRANSLATED | CPointLights::AddLight; operands red, blue, green; affectEntity = shadows from player car and ped |
| 0D53 | DRAW_TEMPORARY_CORONA | NewOpcodes | texture:CoronaType, red:int, blue:int, green:int, alpha:int, entity:int, x:float, y:float, z:float, size:float | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D54 | DRAW_TEMPORARY_CORONA_EX | NewOpcodes | texture:CoronaType, red:int, green:int, blue:int, alpha:int, entity:int, x:float, y:float, z:float, size:float, farClip:float, nearClip:float, flare:int, enableReflection:bool, checkObstacles:bool, flashWhileFading:bool, fadeSpeed:float, onlyFromBelow:bool | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D55 | GET_SUN_COLORS | NewOpcodes | - | coreRed:int, coreBlue:int, coreGreen:int, glowRed:int, glowBlue:int, glowGreen:int | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D56 | GET_SUN_SCREEN_COORS | NewOpcodes | - | x:float, y:float | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D57 | GET_SUN_WORLD_COORS | NewOpcodes | - | x:float, y:float, z:float | ya | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D58 | GET_SUN_SIZE | NewOpcodes | - | core:float, glow:float | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D59 | GET_CURRENT_WEATHER | CLEO+ | - | type:WeatherType | - | ANY | NATIVE | CWeather::OldWeatherType |
| 0D59 | GET_CURRENT_WEATHER | NewOpcodes | - | currentWeather:WeatherType | - | ANY | NATIVE | CWeather::OldWeatherType |
| 0D5A | GET_TRAFFICLIGHTS_CURRENT_COLOR | NewOpcodes | - | ns:TrafficLightColors, we:TrafficLightColors | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D5B | DRAW_SPOTLIGHT | NewOpcodes | fromX:float, fromY:float, fromZ:float, toX:float, toY:float, toZ:float, baseRadius:float, targetRadius:float, enableShadow:bool, shadowIntensity:int, flag1:bool, flag2:bool | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D5C | GET_CAR_LIGHT_DAMAGE_STATUS | NewOpcodes | car:Car, light:LightTypesCar | damageState:bool | - | ANY | TRANSLATED | CDamageManager light index 0..3 as the PC function takes it; vehicles without one answer false |
| 0D5D | SET_CAR_LIGHT_DAMAGE_STATUS | NewOpcodes | car:Car, light:CarLights, damageState:bool | - | - | ANY | TRANSLATED | CDamageManager light index 0..3 (the database types it CarLights); vehicles without one are left alone |
| 0D5E | GET_VEHICLE_CLASS_AND_SUBCLASS | NewOpcodes | vehicle:Car | class:VehicleClasses, subclass:VehicleSubclass | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D5F | GET_VEHICLE_DUMMY_POSN | NewOpcodes | vehicle:Car, dummyElement:VehicleDummy, position:PositionTypes, invertX:bool | x:float, y:float, z:float | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D60 | CREATE_PROJECTILE | NewOpcodes | type:ProjectileTypes, launchedFromEntity:int, originX:float, originY:float, originZ:float, targetX:float, targetY:float, targetZ:float, targetEntity:int, force:float | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D61 | LOAD_TEXTURE_FROM_BMP_FILE | NewOpcodes | bmp:string, mask:string | texture:any | ya | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D64 | LOAD_TEXTURE_FROM_PNG_FILE | NewOpcodes | png:string | texture:any | ya | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D65 | PRINT_TEMPORARY_TEXT | NewOpcodes | text:string, x:float, y:float, widthScale:float, heightScale:float, style:Font | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D66 | PRINT_TEMPORARY_TEXT_EX | NewOpcodes | text:string, x:float, y:float, widthScale:float, heightScale:float, style:Font, prop:bool, align:Align, wrap:float, justify:int, red:int, green:int, blue:int, alpha:int, outline:int, shadow:int, dropRed:int, dropGreen:int, dropBlue:int, dropAlpha:int, background:int, backRed:int, backGreen:int, backBlue:int, backAlpha:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D72 | GET_GAME_VOLUME | NewOpcodes | type:ParamTypes | sfxVolume:float, radioVolume:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D73 | GET_SCREEN_WIDTH_AND_HEIGHT | NewOpcodes | type:ParamTypes | width:float, height:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0D74 | GET_COMPONENT_PARENT_COMPONENT | NewOpcodes | self:Component | parentComponent:Component | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D75 | GET_COMPONENT_NUM_OBJECTS | NewOpcodes | self:Component | numObjects:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D76 | GET_COMPONENT_OBJECT | NewOpcodes | component:any, object:any | componentObject:any | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D77 | HIDE_OBJECT_ATOMIC | NewOpcodes | objectAtomic:any, hide:bool | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D78 | GET_OBJECT_ATOMIC_FLAG | NewOpcodes | object:Object, atomicFlag:int | state:bool | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D79 | SET_OBJECT_ATOMIC_FLAG | NewOpcodes | object:any, atomicFlag:int, state:bool | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D7A | GET_OBJECT_ATOMIC_NUM_MATERIALS | NewOpcodes | object:any | numMaterials:int | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D7B | GET_OBJECT_ATOMIC_MATERIAL_TEXTURE | NewOpcodes | object:any, material:int | texture:any | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0D7C | LOAD_TEXTURE_FROM_DDS_FILE | NewOpcodes | dds:string | texture:any | ya | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D7D | CLEAN_LOADED_TEXTURE | NewOpcodes | self:Texture | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D7E | DRAW_2D_SPRITE | NewOpcodes | texture:int, cornerAx:float, cornerAy:float, cornerBx:float, cornerBy:float, red:int, blue:int, green:int, aplha:int, angle:float | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0D7F | DRAW_2D_SPRITE_WITH_GRADIENT | NewOpcodes | texture:int, cornerAx:float, cornerAy:float, cornerBx:float, cornerBy:float, red0:int, green0:int, blue0:int, alpha0:int, red1:int, green1:int, blue1:int, alpha1:int, red2:int, green2:int, blue2:int, alpha2:int, red3:int, green3:int, blue3:int, alpha3:int, angle:float | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E00 | GET_CAR_ALARM | CLEO+ | self:Car | status:CarAlarm | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E01 | CREATE_OBJECT_NO_SAVE | CLEO+ | modelId:model_object, x:float, y:float, z:float, useOffset:bool, useGround:bool | handle:Object | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E02 | SET_CAR_GENERATOR_NO_SAVE | CLEO+ | self:CarGenerator | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E03 | PERLIN_NOISE | CLEO+ | x:float | result:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E04 | GET_NEXT_WEATHER | CLEO+ | - | type:WeatherType | - | ANY | NATIVE | CWeather::NewWeatherType |
| 0E05 | SET_NEXT_WEATHER | CLEO+ | type:WeatherType | - | - | ANY | NATIVE | CWeather::NewWeatherType; values outside 0..22 are ignored |
| 0E06 | GET_RAIN_INTENSITY | CLEO+ | - | intensity:float | - | ANY | NATIVE | CWeather::Rain |
| 0E07 | SET_RAIN_INTENSITY | CLEO+ | intensity:float | - | - | ANY | NATIVE | CWeather::Rain clamped to 0..1; the game recomputes it each frame |
| 0E08 | IS_CAR_SCRIPT_CONTROLLED | CLEO+ | self:Car | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E09 | MARK_CAR_AS_NEEDED | CLEO+ | self:Car | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E0A | IS_CHAR_SCRIPT_CONTROLLED | CLEO+ | self:Char | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E0B | MARK_CHAR_AS_NEEDED | CLEO+ | self:Char | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E0C | IS_OBJECT_SCRIPT_CONTROLLED | CLEO+ | self:Object | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E0D | MARK_OBJECT_AS_NEEDED | CLEO+ | self:Object | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E0E | GET_CURRENT_RESOLUTION | CLEO+ | - | width:int, height:int | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E0F | GET_FIXED_XY_ASPECT_RATIO | CLEO+ | x:float, y:float | x:float, y:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E10 | IS_MOUSE_WHEEL_UP | CLEO+ | - | - | ya | ANY | NATIVE | CPad mouse wheel moved up this frame (NewMouseControllerState) |
| 0E11 | IS_MOUSE_WHEEL_DOWN | CLEO+ | - | - | ya | ANY | NATIVE | CPad mouse wheel moved down this frame (NewMouseControllerState) |
| 0E12 | GET_VEHICLE_SUBCLASS | CLEO+ | self:Car | subclass:VehicleSubclass | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E13 | GET_ENTITY_TYPE | CLEO+ | entity:any | type:EntityType | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E14 | INIT_EXTENDED_CHAR_VARS | CLEO+ | self:Char, identifier:string, totalVars:int | - | ya | ANY | UNSUPPORTED | butuh hook umur entitas (variabel tambahan per entitas) yang belum ada |
| 0E15 | SET_EXTENDED_CHAR_VAR | CLEO+ | self:Char, identifier:string, varNumber:int, value:any | - | ya | ANY | UNSUPPORTED | butuh hook umur entitas (variabel tambahan per entitas) yang belum ada |
| 0E16 | GET_EXTENDED_CHAR_VAR | CLEO+ | self:Char, identifier:string, varNumber:int | value:any | ya | ANY | UNSUPPORTED | butuh hook umur entitas (variabel tambahan per entitas) yang belum ada |
| 0E17 | INIT_EXTENDED_CAR_VARS | CLEO+ | self:Car, identifier:string, totalVars:int | - | ya | ANY | UNSUPPORTED | butuh hook umur entitas (variabel tambahan per entitas) yang belum ada |
| 0E18 | SET_EXTENDED_CAR_VAR | CLEO+ | self:Car, identifier:string, varNumber:int, value:any | - | ya | ANY | UNSUPPORTED | butuh hook umur entitas (variabel tambahan per entitas) yang belum ada |
| 0E19 | GET_EXTENDED_CAR_VAR | CLEO+ | self:Car, identifier:string, varNumber:int | value:any | ya | ANY | UNSUPPORTED | butuh hook umur entitas (variabel tambahan per entitas) yang belum ada |
| 0E1A | INIT_EXTENDED_OBJECT_VARS | CLEO+ | self:Object, identifier:string, totalVars:int | - | ya | ANY | UNSUPPORTED | butuh hook umur entitas (variabel tambahan per entitas) yang belum ada |
| 0E1B | SET_EXTENDED_OBJECT_VAR | CLEO+ | self:Object, identifier:string, varNumber:int, value:any | - | ya | ANY | UNSUPPORTED | butuh hook umur entitas (variabel tambahan per entitas) yang belum ada |
| 0E1C | GET_EXTENDED_OBJECT_VAR | CLEO+ | self:Object, identifier:string, varNumber:int | value:any | ya | ANY | UNSUPPORTED | butuh hook umur entitas (variabel tambahan per entitas) yang belum ada |
| 0E1D | IS_ON_MISSION | CLEO+ | - | - | ya | ANY | NATIVE | the 0180 on-mission variable is not zero |
| 0E1E | DRAW_TEXTURE_PLUS | CLEO+ | rwTextureOrSprite:int, drawEvent:DrawEvent, posX:float, posY:float, sizeX:float, sizeY:float, angle:float, depth:float, fixAr:bool, maskVertCount:int, maskVertArray:int, red:int, green:int, blue:int, alpha:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E1F | EASE | CLEO+ | k:float, mode:EaseMode, way:EaseWay | result:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E20 | IS_ON_SAMP | CLEO+ | - | - | ya | ANY | NATIVE | always false: no SA-MP on Android |
| 0E21 | GET_AUDIO_SFX_VOLUME | CLEO+ | - | volume:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E22 | GET_AUDIO_RADIO_VOLUME | CLEO+ | - | volume:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E23 | GET_MOUSE_SENSIBILITY | CLEO+ | - | sensibility:float | - | ANY | NATIVE | CCamera::m_fMouseAccelHorzntl (the menu mouse sensitivity) |
| 0E24 | FIX_CHAR_GROUND_BRIGHTNESS_AND_FADE_IN | CLEO+ | self:Char, fixGround:bool, fixBrightness:bool, fadeIn:bool | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E25 | IS_ON_CUTSCENE | CLEO+ | - | - | ya | ANY | NATIVE | CCutsceneMgr::ms_running |
| 0E26 | IS_WEAPON_FIRE_TYPE | CLEO+ | weaponType:WeaponType, weaponFire:WeaponFire | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E27 | GET_ANGLE_FROM_TWO_COORDS | CLEO+ | x1:float, y1:float, x2:float, y2:float | angle:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E28 | WRITE_STRUCT_OFFSET | CLEO+ | address:int, offset:int, size:int, value:int | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E29 | PERLIN_NOISE_FRACTAL | CLEO+ | x:float, octaves:int, frequency:float, amplitude:float, lacunarity:float, persistence:float | result:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E2A | ADD_CLEO_BLIP | CLEO+ | rwTextureOrRadarSprite:any, x:float, y:float, short:bool, red:int, green:int, blue:int, alpha:int | handle:CleoBlip | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E2B | REMOVE_CLEO_BLIP | CLEO+ | self:CleoBlip | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E2C | GET_CURRENT_SAVE_SLOT | CLEO+ | - | slot:int | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E2D | IS_GAME_FIRST_START | CLEO+ | - | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E2E | CREATE_RENDER_OBJECT_TO_CHAR_BONE | CLEO+ | char:Char, modelId:model_object, pedBone:PedBone, x:float, y:float, z:float, rx:float, ry:float, rz:float | handle:RenderObject | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E2F | DELETE_RENDER_OBJECT | CLEO+ | self:RenderObject | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E30 | SET_RENDER_OBJECT_AUTO_HIDE | CLEO+ | self:Char, dead:bool, weapon:bool, car:bool | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E31 | SET_RENDER_OBJECT_VISIBLE | CLEO+ | self:RenderObject, visible:bool | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E32 | SET_CHAR_COORDINATES_SIMPLE | CLEO+ | self:Char, x:float, y:float, z:float | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E33 | GET_PICKUP_THIS_COORD | CLEO+ | x:float, y:float, z:float, onlyValid:bool | handle:Pickup | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E34 | GET_PICKUP_MODEL | CLEO+ | self:Pickup | modelId:model_any | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E35 | SET_RENDER_OBJECT_POSITION | CLEO+ | self:RenderObject, x:float, y:float, z:float | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E36 | SET_RENDER_OBJECT_ROTATION | CLEO+ | self:RenderObject, x:float, y:float, z:float | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E37 | SET_RENDER_OBJECT_SCALE | CLEO+ | self:RenderObject, x:float, y:float, z:float | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E38 | GET_PICKUP_POINTER | CLEO+ | self:Pickup | pointer:int | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E39 | GET_PICKUP_TYPE | CLEO+ | self:Pickup | type:PickupType | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E3A | SET_RENDER_OBJECT_DISTORTION | CLEO+ | self:RenderObject, x:float, y:float, z:float, w:float | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E3B | GET_AUDIOSTREAM_INTERNAL | CLEO+ | self:AudioStream | address:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E3C | GET_TEXTURE_FROM_SPRITE | CLEO+ | spriteSlot:int | rwTexture:int | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E3D | IS_KEY_JUST_PRESSED | CLEO+ | keyCode:KeyCode | - | ya | ANY | EMULATED | key_state.h virtual key: down now and not in the last frame |
| 0E3E | IS_BUTTON_JUST_PRESSED | CLEO+ | pad:PadId, buttonId:Button | - | ya | ANY | NATIVE | CPad NewState and not OldState; 00E1 numbering 4..19, sticks never |
| 0E3F | CONVERT_3D_TO_SCREEN_2D | CLEO+ | x:float, y:float, z:float, nearClip:bool, farClip:bool | x:float, y:float, sizeX:float, sizeY:float | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E40 | GET_CURRENT_HOUR | CLEO+ | - | hour:int | - | ANY | NATIVE | CClock hours |
| 0E41 | GET_CURRENT_MINUTE | CLEO+ | - | minute:int | - | ANY | NATIVE | CClock minutes |
| 0E42 | IS_CHAR_DOING_TASK_ID | CLEO+ | self:Char, taskId:TaskId | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E43 | GET_CHAR_TASK_POINTER_BY_ID | CLEO+ | self:Char, taskId:TaskId | address:int | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E44 | GET_CHAR_KILL_TARGET_CHAR | CLEO+ | self:Char | killTarget:Char | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E45 | FRAME_MOD | CLEO+ | mod:int | - | ya | ANY | NATIVE | CTimer frame counter % mod == 0; mod <= 0 is false |
| 0E46 | IS_CHAR_USING_GUN | CLEO+ | self:Char | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E47 | IS_CHAR_FIGHTING | CLEO+ | self:Char | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E48 | IS_CHAR_FALLEN_ON_GROUND | CLEO+ | self:Char | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E49 | IS_CHAR_ENTERING_ANY_CAR | CLEO+ | self:Char | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E4A | IS_CHAR_EXITING_ANY_CAR | CLEO+ | self:Char | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E4B | IS_CHAR_PLAYING_ANY_SCRIPT_ANIMATION | CLEO+ | self:Char, includeAnims:bool | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E4C | IS_CHAR_DOING_ANY_IMPORTANT_TASK | CLEO+ | self:Char, includeAnims:bool | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E4D | RANDOM_PERCENT | CLEO+ | percent:int | - | ya | ANY | NATIVE | CGeneral random 0..99 below percent |
| 0E4E | DISPLAY_ONSCREEN_TIMER_LOCAL | CLEO+ | timer:int, direction:TimerDirection | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E4F | DISPLAY_ONSCREEN_TIMER_WITH_STRING_LOCAL | CLEO+ | timer:int, direction:TimerDirection, text:gxt_key | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E50 | DISPLAY_ONSCREEN_COUNTER_LOCAL | CLEO+ | timer:int, display:CounterDisplay | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E51 | DISPLAY_ONSCREEN_COUNTER_WITH_STRING_LOCAL | CLEO+ | counter:int, display:CounterDisplay, text:gxt_key | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E52 | DISPLAY_TWO_ONSCREEN_COUNTERS_LOCAL | CLEO+ | leftCounter:int, rightCounter:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E53 | DISPLAY_TWO_ONSCREEN_COUNTERS_WITH_STRING_LOCAL | CLEO+ | leftCounter:int, rightCounter:int, text:gxt_key | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E54 | CLEAR_ONSCREEN_TIMER_LOCAL | CLEO+ | timer:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E55 | CLEAR_ONSCREEN_COUNTER_LOCAL | CLEO+ | counter:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E56 | SET_ONSCREEN_COUNTER_FLASH_WHEN_FIRST_DISPLAYED_LOCAL | CLEO+ | counter:int, state:bool | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E57 | SET_TIMER_BEEP_COUNTDOWN_TIME_LOCAL | CLEO+ | timer:int, timeInSec:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E58 | SET_ONSCREEN_COUNTER_COLOUR_LOCAL | CLEO+ | counter:int, color:HudColors | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E59 | GET_TRAILER_FROM_CAR | CLEO+ | self:Car | trailer:Car | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E5A | GET_CAR_FROM_TRAILER | CLEO+ | self:Car | tractor:Car | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E5B | GET_CAR_DUMMY_COORD | CLEO+ | self:Car, vehicleDummy:VehicleDummy, worldCoords:bool, invertX:bool | x:float, y:float, z:float | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E5C | GET_CHAR_HEALTH_PERCENT | CLEO+ | self:Char | healthPercent:float | - | ANY | NATIVE | health / max health * 100; max health 0 gives 0 |
| 0E5D | IS_CHEAT_ACTIVE | CLEO+ | cheat:Cheats | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E5E | CHANGE_PLAYER_MONEY | CLEO+ | self:Player, mode:ChangeMoney, value:int | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E5F | CAR_HORN | CLEO+ | self:Car | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E60 | SET_CAMERA_CONTROL | CLEO+ | state:bool | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E61 | SET_CAR_ALARM | CLEO+ | self:Car, status:CarAlarm | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E62 | DRAW_STRING | CLEO+ | string:string, drawEvent:DrawEvent, posX:float, posY:float, sizeX:float, sizeY:float, fixAr:bool, font:Font | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E63 | DRAW_STRING_EXT | CLEO+ | string:string, drawEvent:DrawEvent, posX:float, posY:float, sizeX:float, sizeY:float, fixAr:bool, font:Font, prop:bool, align:Align, wrap:float, justify:bool, red:int, green:int, blue:int, alpha:int, edge:int, shadow:int, dropRed:int, dropGreen:int, dropBlue:int, dropAlpha:int, background:bool, backRed:int, backGreen:int, backBlue:int, backAlpha:int | - | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0E64 | GET_CURRENT_CAMERA_MODE | CLEO+ | - | mode:CameraMode | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E65 | GET_CAR_COLLISION_INTENSITY | CLEO+ | self:Car | intensity:float | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E66 | GET_CAR_COLLISION_COORDINATES | CLEO+ | self:Car | x:float, y:float, z:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E67 | IS_AIM_BUTTON_PRESSED | CLEO+ | pad:PadId | - | ya | ANY | NATIVE | CPad::GetTarget |
| 0E68 | SET_PLAYER_CONTROL_PAD | CLEO+ | pad:PadId, enabled:bool | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E69 | SET_PLAYER_CONTROL_PAD_MOVEMENT | CLEO+ | pad:PadId, movement:bool | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E6A | MAKE_NOP | CLEO+ | address:int, size:int | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E6B | GET_COLPOINT_LIGHTING | CLEO+ | colPoint:int, fromNight:bool | lighting:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E6C | GET_DAY_NIGHT_BALANCE | CLEO+ | - | intensity:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E6D | GET_UNDERWATERNESS | CLEO+ | - | intensity:float | - | ANY | NATIVE | CWeather::UnderWaterness |
| 0E6E | IS_SELECT_MENU_JUST_PRESSED | CLEO+ | - | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E6F | STREAM_CUSTOM_SCRIPT_FROM_LABEL | CLEO+ | label:label, params:arguments | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E70 | GET_LAST_CREATED_CUSTOM_SCRIPT | CLEO+ | - | address:int | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E71 | GET_OBJECT_CENTRE_OF_MASS_TO_BASE_OF_MODEL | CLEO+ | self:Object | distance:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E72 | CREATE_LIST | CLEO+ | type:ListType | handle:List | - | NEEDS_THREAD | EMULATED | list store of this build (int 0, float 1, string 2); freed when the script ends |
| 0E73 | DELETE_LIST | CLEO+ | self:List | - | - | NEEDS_THREAD | EMULATED | list store |
| 0E74 | LIST_ADD | CLEO+ | self:List, value:any | - | - | NEEDS_THREAD | EMULATED | list store |
| 0E75 | LIST_REMOVE_VALUE | CLEO+ | self:List, value:any | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E76 | LIST_REMOVE_INDEX | CLEO+ | self:List, index:int | - | - | NEEDS_THREAD | EMULATED | list store |
| 0E77 | GET_LIST_SIZE | CLEO+ | self:List | entries:int | - | NEEDS_THREAD | EMULATED | list store |
| 0E78 | GET_LIST_VALUE_BY_INDEX | CLEO+ | self:List, index:int | value:any | - | NEEDS_THREAD | EMULATED | list store; an index outside the list gives 0 |
| 0E79 | RESET_LIST | CLEO+ | self:List | - | - | NEEDS_THREAD | EMULATED | list store |
| 0E7A | GET_LIST_STRING_VALUE_BY_INDEX | CLEO+ | self:List, index:int | string:string | - | NEEDS_THREAD | EMULATED | list store; an index outside the list gives an empty string |
| 0E7B | LIST_ADD_STRING | CLEO+ | self:List, string:string | - | - | NEEDS_THREAD | EMULATED | list store; strings up to 127 bytes |
| 0E7C | LIST_REMOVE_STRING_VALUE | CLEO+ | self:List, string:string | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E7D | LIST_REMOVE_INDEX_RANGE | CLEO+ | self:List, start:int, stop:int | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E7E | REVERSE_LIST | CLEO+ | self:List | - | - | NEEDS_THREAD | EMULATED | list store |
| 0E7F | GET_MODEL_TYPE | CLEO+ | model:model_any | type:ModelInfoType | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E80 | IS_STRING_EQUAL | CLEO+ | string1:string, string2:string, maxSize:int, caseSensitive:bool, ignoreCharacter:string | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E81 | IS_STRING_COMMENT | CLEO+ | string:string | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E82 | DOES_CAR_HAVE_PART_NODE | CLEO+ | self:Car, carNode:CarNode | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E83 | GET_CURRENT_CHAR_WEAPONINFO | CLEO+ | self:Char | handle:WeaponInfo | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E84 | GET_WEAPONINFO | CLEO+ | weaponType:WeaponType, weaponSkill:WeaponSkill | handle:WeaponInfo | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E85 | GET_WEAPONINFO_MODELS | CLEO+ | self:WeaponInfo | model1:model_any, model2:model_any | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E86 | GET_WEAPONINFO_FLAGS | CLEO+ | self:WeaponInfo | flags:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E87 | GET_WEAPONINFO_ANIMGROUP | CLEO+ | self:WeaponInfo | animGroup:AnimGrp | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E88 | GET_WEAPONINFO_TOTAL_CLIP | CLEO+ | self:WeaponInfo | totalClip:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E89 | GET_WEAPONINFO_FIRE_TYPE | CLEO+ | self:WeaponInfo | fireType:WeaponFire | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E8A | GET_WEAPONINFO_SLOT | CLEO+ | self:WeaponInfo | weaponSlot:WeaponSlot | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0E8B | GET_CHAR_WEAPON_STATE | CLEO+ | self:Char | weaponState:WeaponState | - | ANY | NATIVE | the current weapon slot state |
| 0E8C | GET_CHAR_WEAPON_CLIP | CLEO+ | self:Char | weaponClip:int | - | ANY | NATIVE | the current weapon slot ammo in clip |
| 0E8D | IS_ANY_FIRE_BUTTON_PRESSED | CLEO+ | pad:PadId | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E8E | GET_CHAR_COLLISION_SURFACE | CLEO+ | self:Char | surfaceType:SurfaceType | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E8F | GET_CHAR_COLLISION_LIGHTING | CLEO+ | self:Char | lighting:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E90 | GET_CAR_COLLISION_SURFACE | CLEO+ | self:Car | surfaceType:SurfaceType | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E91 | GET_CAR_COLLISION_LIGHTING | CLEO+ | self:Car | lighting:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E92 | IS_CHAR_REALLY_IN_AIR | CLEO+ | self:Char | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E93 | IS_CAR_REALLY_IN_AIR | CLEO+ | self:Car | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E94 | IS_OBJECT_REALLY_IN_AIR | CLEO+ | self:Object | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E95 | SIMULATE_OBJECT_DAMAGE | CLEO+ | self:Object, damage:float, weaponType:WeaponType | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E96 | CLEAR_CHAR_PRIMARY_TASKS | CLEO+ | self:Char | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E97 | CLEAR_CHAR_SECONDARY_TASKS | CLEO+ | self:Char | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E98 | REQUEST_PRIORITY_MODEL | CLEO+ | modelId:model_any | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E99 | LOAD_ALL_PRIORITY_MODELS_NOW | CLEO+ | - | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E9A | LOAD_SPECIAL_CHARACTER_FOR_ID | CLEO+ | id:int, name:string | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E9B | UNLOAD_SPECIAL_CHARACTER_FROM_ID | CLEO+ | id:int | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E9C | GET_MODEL_BY_NAME | CLEO+ | name:string | modelId:model_any | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E9D | IS_MODEL_AVAILABLE_BY_NAME | CLEO+ | name:string | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E9E | GET_MODEL_DOESNT_EXIST_IN_RANGE | CLEO+ | start:int, end:int | modelId:model_any | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0E9F | REMOVE_ALL_UNUSED_MODELS | CLEO+ | - | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EA0 | SET_CHAR_SECOND_PLAYER | CLEO+ | self:Char, enableCamera:bool, separateCars:bool | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EA1 | DISABLE_SECOND_PLAYER | CLEO+ | restoreCamera:bool | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EA2 | FIX_TWO_PLAYERS_SEPARATED_CARS | CLEO+ | - | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EA3 | REMOVE_MODEL_IF_UNUSED | CLEO+ | modelId:model_any | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EA4 | IS_CHAR_ON_FIRE | CLEO+ | self:Char | - | ya | ANY | NATIVE | CPed fire pointer set |
| 0EA5 | GET_CLOSEST_COP_NEAR_CHAR | CLEO+ | self:Char, radius:float, alive:bool, inCar:bool, onFoot:bool, seenInFront:bool | closestCop:Char | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EA6 | GET_CLOSEST_COP_NEAR_POS | CLEO+ | x:float, y:float, z:float, radius:float, alive:bool, inCar:bool, onFoot:bool | closestCop:Char | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EA7 | GET_ANY_CHAR_NO_SAVE_RECURSIVE | CLEO+ | progress:int | progress:int, anyChar:Char | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EA8 | GET_ANY_CAR_NO_SAVE_RECURSIVE | CLEO+ | progress:int | progress:int, anyCar:Car | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EA9 | GET_ANY_OBJECT_NO_SAVE_RECURSIVE | CLEO+ | progress:int | progress:int, anyObject:Object | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EAA | SET_CHAR_ARRESTED | CLEO+ | self:Char | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EAB | GET_CHAR_PEDSTATE | CLEO+ | self:Char | pedState:PedState | - | ANY | NATIVE | CPed state |
| 0EAC | GET_CHAR_PROOFS | CLEO+ | self:Char | bullet:bool, fire:bool, explosion:bool, collision:bool, melee:bool | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EAD | GET_CAR_PROOFS | CLEO+ | self:Car | bullet:bool, fire:bool, explosion:bool, collision:bool, melee:bool | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EAE | GET_OBJECT_PROOFS | CLEO+ | self:Object | bullet:bool, fire:bool, explosion:bool, collision:bool, melee:bool | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EAF | IS_CHAR_WEAPON_VISIBLE_SET | CLEO+ | self:Char | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EB0 | GET_FORCED_WEATHER | CLEO+ | - | weather:WeatherType | - | ANY | NATIVE | CWeather::ForcedWeatherType |
| 0EB1 | GET_CHAR_STAT_ID | CLEO+ | self:Char | pedStat:PedStat | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EB2 | GET_OFFSET_FROM_CAMERA_IN_WORLD_COORDS | CLEO+ | offsetX:float, offsetY:float, offsetZ:float | x:float, y:float, z:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EB3 | CONVERT_DIRECTION_TO_QUAT | CLEO+ | quat:int, x:float, y:float, z:float | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EB4 | SET_CAR_COORDINATES_SIMPLE | CLEO+ | self:Car, x:float, y:float, z:float | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EB5 | GET_CHAR_DAMAGE_LAST_FRAME | CLEO+ | self:Char | entity:Char, weaponType:WeaponType, bodyPart:BodyPart, intensity:float | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EB6 | GET_CAR_WEAPON_DAMAGE_LAST_FRAME | CLEO+ | self:Car | char:Char, weaponType:WeaponType, intensity:float | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EB7 | IS_ON_SCRIPTED_CUTSCENE | CLEO+ | - | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EB8 | IS_RADAR_VISIBLE | CLEO+ | - | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EB9 | IS_HUD_VISIBLE | CLEO+ | - | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EBA | GET_MODEL_PED_TYPE_AND_STAT | CLEO+ | modelId:model_char | pedType:PedType, pedStat:PedStat | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EBB | PASS_TIME | CLEO+ | minutes:int | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EBC | GENERATE_RANDOM_INT_IN_RANGE_WITH_SEED | CLEO+ | seed:int, min:int, max:int | randomInteger:int | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EBD | GENERATE_RANDOM_FLOAT_IN_RANGE_WITH_SEED | CLEO+ | seed:int, min:float, max:float | randomFloat:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EBE | LOCATE_CAMERA_DISTANCE_TO_COORDINATES | CLEO+ | x:float, y:float, z:float, radius:float | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EBF | GET_FX_SYSTEM_POINTER | CLEO+ | particle:Particle | address:int | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EC0 | ADD_FX_SYSTEM_PARTICLE | CLEO+ | particle:Particle, posX:float, posY:float, posZ:float, velX:float, velY:float, velZ:float, size:float, brightness:float, r:float, g:float, b:float, a:float, lastFactor:float | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EC1 | IS_FX_SYSTEM_AVAILABLE_WITH_NAME | CLEO+ | name:string | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EC2 | SET_STRING_UPPER | CLEO+ | stringAddress:int | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EC3 | SET_STRING_LOWER | CLEO+ | stringAddress:int | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EC4 | STRING_FIND | CLEO+ | stringFind:StringFind, stringOrigin:string, strFind:string | index:int | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EC5 | CUT_STRING_AT | CLEO+ | stringAddress:int, index:int | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EC6 | IS_STRING_CHARACTER_AT | CLEO+ | string:string, characters:string, index:int | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EC7 | GET_FADE_ALPHA | CLEO+ | - | alpha:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EC8 | GET_CHAR_RANDOM_SEED | CLEO+ | self:Char | randomSeed:int | - | ANY | NATIVE | CEntity RandomSeed |
| 0EC9 | GET_CAR_RANDOM_SEED | CLEO+ | self:Car | randomSeed:int | - | ANY | NATIVE | CEntity RandomSeed |
| 0ECA | GET_OBJECT_RANDOM_SEED | CLEO+ | self:Object | randomSeed:int | - | ANY | NATIVE | CEntity RandomSeed |
| 0ECB | GET_CHAR_MOVE_STATE | CLEO+ | self:Char | moveState:MoveState | - | ANY | NATIVE | CPed move state (the MoveState enum is the engine one) |
| 0ECC | DONT_DELETE_CHAR_UNTIL_TIME | CLEO+ | self:Char, msFromNow:int | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0ECD | DONT_DELETE_CAR_UNTIL_TIME | CLEO+ | self:Car, msFromNow:int | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0ECE | GET_TIME_CHAR_IS_DEAD | CLEO+ | self:Char | timeIsDead:int | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0ECF | GET_TIME_CAR_IS_DEAD | CLEO+ | self:Car | timeIsDead:int | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0ED0 | RETURN_SCRIPT_EVENT | CLEO+ | - | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0ED1 | SET_SCRIPT_EVENT_SAVE_CONFIRMATION | CLEO+ | add:bool, label:label, saveSlot:int | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0ED2 | SET_SCRIPT_EVENT_CHAR_DELETE | CLEO+ | add:bool, label:label, char:Char | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0ED3 | SET_SCRIPT_EVENT_CHAR_CREATE | CLEO+ | add:bool, label:label, char:Char | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0ED4 | SET_SCRIPT_EVENT_CAR_DELETE | CLEO+ | add:bool, label:label, car:Car | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0ED5 | SET_SCRIPT_EVENT_CAR_CREATE | CLEO+ | add:bool, label:label, car:Car | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0ED6 | SET_SCRIPT_EVENT_OBJECT_DELETE | CLEO+ | add:bool, label:label, object:Object | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0ED7 | SET_SCRIPT_EVENT_OBJECT_CREATE | CLEO+ | add:bool, label:label, object:Object | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0ED8 | SET_SCRIPT_EVENT_ON_MENU | CLEO+ | add:bool, label:label, justPaused:bool | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0ED9 | SET_CHAR_IGNORE_DAMAGE_ANIMS | CLEO+ | self:Char, state:bool | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EDA | SET_SCRIPT_EVENT_CHAR_PROCESS | CLEO+ | add:bool, label:label, char:Char | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0EDB | SET_SCRIPT_EVENT_CAR_PROCESS | CLEO+ | add:bool, label:label, car:Car | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0EDC | SET_SCRIPT_EVENT_OBJECT_PROCESS | CLEO+ | add:bool, label:label, object:Object | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0EDD | SET_SCRIPT_EVENT_BUILDING_PROCESS | CLEO+ | add:bool, label:label, entityPtr:int | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0EDE | SET_SCRIPT_EVENT_CHAR_DAMAGE | CLEO+ | add:bool, label:label, char:Char | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0EDF | SET_SCRIPT_EVENT_CAR_WEAPON_DAMAGE | CLEO+ | add:bool, label:label, car:Car | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0EE0 | SET_SCRIPT_EVENT_BULLET_IMPACT | CLEO+ | add:bool, label:label, ownerPtr:int, victimPtr:int, weaponType:WeaponType, colPoint:int | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0EE1 | GET_COLPOINT_COORDINATES | CLEO+ | colPoint:int | x:float, y:float, z:float | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EE2 | READ_STRUCT_OFFSET_MULTI | CLEO+ | address:int, offset:int, count:int, size:int | results:arguments | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EE3 | WRITE_STRUCT_OFFSET_MULTI | CLEO+ | address:int, offset:int, count:int, size:int, params:arguments | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EE4 | LOCATE_CHAR_DISTANCE_TO_CHAR | CLEO+ | self:Char, character:Char, radius:float | - | ya | ANY | TRANSLATED | 3D distance <= radius |
| 0EE5 | LOCATE_CHAR_DISTANCE_TO_CAR | CLEO+ | self:Char, car:Car, radius:float | - | ya | ANY | TRANSLATED | 3D distance <= radius |
| 0EE6 | LOCATE_CHAR_DISTANCE_TO_OBJECT | CLEO+ | self:Char, object:Object, radius:float | - | ya | ANY | TRANSLATED | 3D distance <= radius |
| 0EE7 | LOCATE_CAR_DISTANCE_TO_OBJECT | CLEO+ | self:Car, object:Object, radius:float | - | ya | ANY | TRANSLATED | 3D distance <= radius |
| 0EE8 | LOCATE_CAR_DISTANCE_TO_CAR | CLEO+ | self:Car, car:Car, radius:float | - | ya | ANY | TRANSLATED | 3D distance <= radius |
| 0EE9 | LOCATE_OBJECT_DISTANCE_TO_OBJECT | CLEO+ | self:Object, object:Object, radius:float | - | ya | ANY | TRANSLATED | 3D distance <= radius |
| 0EEA | LOCATE_CHAR_DISTANCE_TO_COORDINATES | CLEO+ | self:Char, x:float, y:float, z:float, radius:float | - | ya | ANY | TRANSLATED | 3D distance <= radius |
| 0EEB | LOCATE_CAR_DISTANCE_TO_COORDINATES | CLEO+ | self:Car, x:float, y:float, z:float, radius:float | - | ya | ANY | TRANSLATED | 3D distance <= radius |
| 0EEC | LOCATE_OBJECT_DISTANCE_TO_COORDINATES | CLEO+ | self:Object, x:float, y:float, z:float, radius:float | - | ya | ANY | TRANSLATED | 3D distance <= radius |
| 0EED | LOCATE_ENTITY_DISTANCE_TO_ENTITY | CLEO+ | entityA:int, entityB:int, radius:float | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EEE | GET_ENTITY_COORDINATES | CLEO+ | address:int | x:float, y:float, z:float | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EEF | GET_ENTITY_HEADING | CLEO+ | address:int | heading:float | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EF0 | GET_COORD_FROM_ANGLED_DISTANCE | CLEO+ | x:float, y:float, angle:float, distance:float | x:float, y:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EF1 | PERLIN_NOISE_FRACTAL_2D | CLEO+ | x:float, y:float, octaves:int, frequency:float, amplitude:float, lacunarity:float, persistence:float | result:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EF2 | PERLIN_NOISE_FRACTAL_3D | CLEO+ | x:float, y:float, z:float, octaves:int, frequency:float, amplitude:float, lacunarity:float, persistence:float | result:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EF3 | LERP | CLEO+ | a:float, b:float, t:float | result:float | - | ANY | NATIVE | a + (b - a) * t |
| 0EF4 | CLAMP_FLOAT | CLEO+ | float:float, min:float, max:float | clamped:float | - | ANY | NATIVE | clamp |
| 0EF5 | IS_CAR_OWNED_BY_PLAYER | CLEO+ | self:Car | - | ya | ANY | NATIVE | CVehicle bHasBeenOwnedByPlayer |
| 0EF6 | SET_CAR_OWNED_BY_PLAYER | CLEO+ | self:Car, ownedByPlayer:bool | - | - | ANY | NATIVE | CVehicle bHasBeenOwnedByPlayer |
| 0EF7 | CLAMP_INT | CLEO+ | integer:int, min:int, max:int | clamped:int | - | ANY | NATIVE | clamp |
| 0EF8 | GET_MODEL_INFO | CLEO+ | modelId:model_any | modelInfo:int | ya | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0EF9 | GET_CAR_ANIMGROUP | CLEO+ | self:Car | carAnimGroup:CarAnimGroup | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EFA | GET_CHAR_FEAR | CLEO+ | self:Char | fear:int | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EFB | IS_CAR_CONVERTIBLE | CLEO+ | self:Car | - | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EFC | GET_CAR_VALUE | CLEO+ | self:Car | value:int | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0EFD | GET_CAR_PEDALS | CLEO+ | self:Car | gas:float, brake:float | - | ANY | NATIVE | CVehicle gas and brake pedals |
| 0EFE | GET_LOADED_LIBRARY | CLEO+ | fileName:string | handle:DynamicLibrary | ya | ANY | EMULATED | Handle virtual CLEO.asi, user32.dll dan kernel32.dll saja. Pustaka lain mengembalikan 0 dan false. |
| 0EFF | GET_CHAR_SIMPLEST_ACTIVE_TASK | CLEO+ | self:Char | taskId:TaskId, address:int | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0F00 | LOAD_SPECIAL_MODEL | CLEO+ | dff:string, txd:string | specialModel:int | ya | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0F01 | REMOVE_SPECIAL_MODEL | CLEO+ | specialModel:int | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0F02 | CREATE_RENDER_OBJECT_TO_CHAR_BONE_FROM_SPECIAL | CLEO+ | self:Char, specialModel:int, pedBone:PedBone, x:float, y:float, z:float, rx:float, ry:float, rz:float | renderobject:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0F03 | CREATE_RENDER_OBJECT_TO_OBJECT | CLEO+ | self:Object, modelId:model_any, x:float, y:float, z:float, rx:float, ry:float, rz:float | renderobject:int | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0F04 | CREATE_RENDER_OBJECT_TO_OBJECT_FROM_SPECIAL | CLEO+ | self:Object, specialModel:int, x:float, y:float, z:float, rx:float, ry:float, rz:float | renderobject:int | - | ANY | UNSUPPORTED | jalur gambar/tekstur/objek render khusus PC belum diport |
| 0F05 | GET_SPECIAL_MODEL_DATA | CLEO+ | specialModel:int | clump:int, atomic:int, txdIndex:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0F06 | REPLACE_LIST_VALUE_BY_INDEX | CLEO+ | self:List, index:int, value:any | - | - | NEEDS_THREAD | EMULATED | list store |
| 0F07 | REPLACE_LIST_STRING_VALUE_BY_INDEX | CLEO+ | self:List, index:int, string:string | - | - | NEEDS_THREAD | EMULATED | list store |
| 0F08 | INSERT_LIST_VALUE_BY_INDEX | CLEO+ | self:List, index:int, value:any | - | - | NEEDS_THREAD | EMULATED | list store; index == size appends |
| 0F09 | INSERT_LIST_STRING_VALUE_BY_INDEX | CLEO+ | self:List, index:int, string:string | - | - | NEEDS_THREAD | EMULATED | list store; index == size appends |
| 0F0A | RETURN_TIMES | CLEO+ | numReturns:int | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0F0B | SET_SCRIPT_EVENT_BEFORE_GAME_PROCESS | CLEO+ | add:int, label:label | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0F0C | SET_SCRIPT_EVENT_AFTER_GAME_PROCESS | CLEO+ | add:int, label:label | - | - | ANY | UNSUPPORTED | event engine (callback skrip) belum diport |
| 0F0D | SET_MATRIX_LOOK_DIRECTION | CLEO+ | matrix:int, originX:float, originY:float, originZ:float, dirX:float, dirY:float, dirZ:float | - | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0F0E | GET_THIRD_PERSON_CAMERA_TARGET | CLEO+ | range:float, sourceX:float, sourceY:float, sourceZ:float | startX:float, startY:float, startZ:float, endX:float, endY:float, endZ:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0F0F | GET_DISTANCE_MULTIPLIER | CLEO+ | - | drawing:float, generating:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0F10 | GET_ACTIVE_CAMERA_ROTATION | CLEO+ | - | x:float, y:float, z:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0F11 | GET_CLOSEST_WATER_DISTANCE | CLEO+ | - | distance:float, closestZ:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0F12 | GET_CAMERA_STRUCT | CLEO+ | - | cCamera:int, activeCCam:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
| 0F13 | GET_TIME_NOT_TOUCHING_PAD | CLEO+ | pad:PadId | timeInMs:int | - | ANY | NATIVE | CPad::InputHowLongAgo in ms; pad outside 0..1 gives 0 |
| 0F14 | GET_CAMERA_ROTATION_INPUT_VALUES | CLEO+ | - | x:float, y:float | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0F15 | SET_CAMERA_ROTATION_INPUT_VALUES | CLEO+ | x:float, y:float | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0F16 | SET_ON_MISSION | CLEO+ | status:bool | - | - | ANY | UNSUPPORTED | belum diimplementasikan: semantik belum diverifikasi untuk build ini |
| 0F17 | GET_MODEL_NAME_POINTER | CLEO+ | modelId:model_any | address:int | - | ANY | UNSUPPORTED | butuh alamat/struktur memori PC (pointer, struct, matriks di memori); tidak dibuka di build ini |
