# MesaBO2-Switch

Paket integrasi untuk memakai **driver Vulkan NVK statis (Mesa Horizon SDK)** di port game Nintendo Switch (devkitA64/libnx).
Repo ini **menyimpan salinan SDK** (`sdk/`, zip rilis BO2 1.1.0 dipecah dua karena batas 100 MB GitHub, dicek SHA-256) supaya build tidak bergantung pada akun lain, lalu dipakai lewat modul CMake,
stub, dan penolong kecil di sini.

> Status: **belum dikompilasi dan belum diuji sebagai repo mandiri; runtime (`mesabo2.cpp`, `guard.cpp`) baru ditulis dan belum pernah dijalankan di konsol.** Bahan-bahannya berasal dari integrasi yang dipakai di
> Senran-Switch (NRO Vulkan) dan Pes2017-Switch; di Senran-Switch, SDK ini berhasil menjalankan renderer Vulkan di konsol.

## Isi

| Berkas | Fungsi |
|---|---|
| `tools/fetch-sdk.sh` | Unduh SDK rilis BO2 `Release-1.1.0`, cek SHA-256, ekstrak, cetak `MESA_SDK=...` |
| `action.yml` | Aksi komposit GitHub: `uses: <owner>/mesabo2-switch@main` mengunduh SDK dan mengekspor `MESA_SDK` |
| `cmake/MesaBO2Switch.cmake` | `MesaBO2::Vulkan` (hanya driver + tautan) dan `MesaBO2::Runtime` (driver + runtime) |
| `mk/mesabo2.mk` | Sama, untuk Makefile devkitPro |
| `include/mesabo2/mesabo2.h` | API C: init, frame, FPS, cache pipeline, penjaga shader |
| `src/mesabo2.cpp`, `src/guard.cpp`, `src/elf_stubs.c` | Implementasi runtime, penjaga shader, stub libelf |
| `examples/vulkan_probe/`, `examples/demo/` | NRO uji: probe instance; demo warna + FPS |
| `.github/workflows/build-example.yml` | Bangun kedua NRO di CI |

## Runtime siap pakai

`mesabo2_init` membuat instance (`VK_KHR_surface` + `VK_NN_vi_surface`), perangkat, permukaan dari `nwindowGetDefault()`, swapchain
(usage `TRANSFER_DST` + tambahan Anda), command buffer/fence/semaphore 2 frame, dan menangani swapchain usang. Lalu per frame:

```cpp
#include <mesabo2/mesabo2.h>
MesaBo2Config cfg{}; cfg.app_name = "Game"; cfg.vsync = 1; cfg.fps_counter = 1;
MesaBo2Context ctx;
mesabo2_guard_init("sdmc:/switch/Game");                 // opsional: penjaga shader
if (mesabo2_init(&cfg, &ctx)) return 1;                  // ctx.device, ctx.queue, ctx.gipa/gdpa untuk loader Anda
VkPipelineCache pc = mesabo2_pipeline_cache_load(&ctx, "sdmc:/switch/Game/pipeline.cache");
for (;;) {
    MesaBo2Frame f;
    if (mesabo2_begin_frame(&ctx, &f) != 0) continue;    // 1 = swapchain dibuat ulang
    // ... rekam ke f.cmd, gambar ke f.image (layout f.layout; gunakan mesabo2_transition) ...
    mesabo2_end_frame(&ctx, &f);                         // overlay FPS + submit + present
}
mesabo2_pipeline_cache_save(&ctx, pc, "sdmc:/switch/Game/pipeline.cache");
mesabo2_shutdown(&ctx);
```

Penghitung FPS meniru Pes2017-Switch: angka hijau tujuh segmen di kotak hitam, kiri atas (8,8), diperbarui tiap 0,5 detik.
Penjaga shader: bungkus pembuatan pipeline dengan `mesabo2_guard_blocked/begin/end`; bila proses mati saat kompilasi, kunci itu
masuk daftar hitam (`vk_bad.txt`) pada start berikutnya.

## Pemakaian

```sh
sh tools/fetch-sdk.sh sdk            # baris terakhir: MESA_SDK=/.../runtime/switch/portlibs
export MESA_SDK=<jalur itu>
```

CMake: `include(.../cmake/MesaBO2Switch.cmake)` lalu `target_link_libraries(game PRIVATE MesaBO2::Runtime)`
(atau `MesaBO2::Vulkan` bila hanya butuh driver, mis. `mesabo2_GetInstanceProcAddr` untuk loader sendiri seperti vulkan.hpp).
Makefile: `MESA_SDK := ...` lalu `include .../mk/mesabo2.mk` dan tambahkan `$(MESABO2_SRC)` ke sumber.
Tanpa keduanya: tautkan `libvulkan.a expat libzstd.a libz.a libnx.a` **dua kali berurutan** lalu `-lstdc++ -lm -pthread`,
`-Wl,-z,notext -Wl,-u,vkGetInstanceProcAddr`, dan kompilasi `src/elf_stubs.c`.

Panduan lengkap dan jebakan umum: [docs/INTEGRASI.md](docs/INTEGRASI.md). Lisensi dan sumber: [NOTICE.md](NOTICE.md).
