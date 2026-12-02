# MesaBO2-Switch

Paket integrasi untuk memakai **driver Vulkan NVK statis (Mesa Horizon SDK)** di port game Nintendo Switch (devkitA64/libnx).
Repo ini **tidak menyimpan arsip biner**: SDK diunduh dari rilis BO2 yang dipin dengan SHA-256, lalu dipakai lewat modul CMake,
stub, dan penolong kecil di sini.

> Status: **belum dikompilasi dan belum diuji sebagai repo mandiri.** Bahan-bahannya berasal dari integrasi yang dipakai di
> Senran-Switch (NRO Vulkan) dan Pes2017-Switch; di Senran-Switch, SDK ini berhasil menjalankan renderer Vulkan di konsol.

## Isi

| Berkas | Fungsi |
|---|---|
| `tools/fetch-sdk.sh` | Unduh SDK rilis BO2 `Release-1.1.0`, cek SHA-256, ekstrak, cetak `MESA_SDK=...` |
| `cmake/MesaBO2Switch.cmake` | Target `MesaBO2::Vulkan`: header, `libvulkan.a`, zstd, expat, zlib, libnx, rantai tautan, stub libelf |
| `include/mesabo2/mesabo2.h` | `mesabo2_GetInstanceProcAddr` (alias ke `vkGetInstanceProcAddr` publik) dan `mesabo2_prepare()` |
| `src/elf_stubs.c` | Stub libelf (SDK menyertakan parser CUBIN yang tidak dipakai di Tegra X1) |
| `examples/vulkan_probe/` | NRO uji: buat `VkInstance`, tampilkan GPU |
| `.github/workflows/build-example.yml` | Bangun NRO uji di CI |

## Pemakaian singkat

```sh
sh tools/fetch-sdk.sh sdk            # baris terakhir: MESA_SDK=/.../runtime/switch/portlibs
export MESA_SDK=<jalur itu>
```

CMake di port Anda:

```cmake
set(MESA_SDK $ENV{MESA_SDK})
include(path/ke/MesaBO2-Switch/cmake/MesaBO2Switch.cmake)
target_link_libraries(game PRIVATE MesaBO2::Vulkan)
```

Kode:

```cpp
#include <mesabo2/mesabo2.h>
mesabo2_prepare();                                   // sekali di awal main()
PFN_vkGetInstanceProcAddr gipa = mesabo2_GetInstanceProcAddr;   // beri ke loader dinamis / vulkan.hpp
```

Tanpa CMake: tautkan `libvulkan.a expat libzstd.a libz.a libnx.a` **dua kali berurutan** lalu `-lstdc++ -lm -pthread`,
tambahkan `-Wl,-z,notext -Wl,-u,vkGetInstanceProcAddr`, dan kompilasi `src/elf_stubs.c`.

Panduan lengkap dan jebakan umum: [docs/INTEGRASI.md](docs/INTEGRASI.md). Lisensi dan sumber: [NOTICE.md](NOTICE.md).
