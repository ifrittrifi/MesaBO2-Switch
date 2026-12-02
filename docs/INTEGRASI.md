# Integrasi NVK statis di port Switch

Catatan dari pemakaian di Senran-Switch dan Pes2017-Switch. Hal yang belum terbukti ditandai.

## Prinsip

- Horizon tidak punya loader Vulkan sistem. Driver ada di `libvulkan.a` dan diekspor sebagai `vkGetInstanceProcAddr` publik.
  Beri pointer itu ke loader dinamis port (mis. `VULKAN_HPP_DEFAULT_DISPATCHER.init(gipa)`), jangan memanggil `vkGetInstanceProcAddr` bawaan header
  bila port Anda memakai `VK_NO_PROTOTYPES`.
- Hanya satu tumpukan Mesa per berkas. **Mesa OpenGL (EGL/GL) dan NVK tidak boleh tertaut dalam satu NRO.**
  Jika game punya jalur GL dan Vulkan, bangun dua NRO.
- Permukaan: `VK_KHR_surface` + `VK_NN_vi_surface`; `vkCreateViSurfaceNN` dengan `nwindowGetDefault()`.

## Jebakan yang sudah ditemui

1. **`vkEnumerateInstanceLayerProperties` tidak ada.** Fungsi global itu tidak diekspor (hasilnya `nullptr`; `vulkan.hpp` menjawab dengan assertion).
   Lewati pencarian layer validasi di Switch.
2. **Urutan tautan.** Arsip saling merujuk; ulangi rantai dua kali (sudah dilakukan modul CMake).
3. **libelf.** `libvulkan.a` menyeret parser CUBIN; sediakan `src/elf_stubs.c`.
4. **Header Vulkan ganda.** devkitPro punya `libvulkan.a`/header generik yang lebih tua di `portlibs/switch`; tautkan arsip SDK lewat **jalur absolut** (modul CMake sudah begitu).
5. **Ekstensi yang tidak ada** (terukur pada NVK gm20b di Senran-Switch): `VK_EXT_external_memory_host`, `VK_EXT_fragment_shader_interlock`.
   Port yang bergantung padanya harus punya jalur cadangan (mis. salin data alih-alih memetakan memori tamu).
6. **Kompiler shader (NAK).** Pada paket nxvk `v26.2.2-nx1`, kompilasi satu pasangan shader membuat NAK panic (`sm50.rs:342`) dan proses mati.
   Pada SDK ini, uji Senran-Switch berjalan ~586 detik tanpa panic. Itu satu pengamatan, bukan jaminan; sediakan jaring pengaman bila memungkinkan
   (catat pasangan shader yang sedang dikompilasi ke berkas, dan lewati pada start berikutnya bila proses mati).
7. **Kompilasi pipeline di CPU Tegra X1 lambat.** Simpan `VkPipelineCache` ke SD dan kompilasi pipeline di thread latar.

## Variabel lingkungan

`NVK_I_WANT_A_BROKEN_VULKAN_DRIVER=1` dibutuhkan paket nxvk; `mesabo2_prepare()` mengaturnya dengan nilai bawaan (`setenv(..., 0)`).
Pada SDK BO2, PES tidak memakainya. Apakah tetap diperlukan belum diuji terpisah.
Opsi tambahan dari patch BO2 (aktif bawaan; untuk mematikan isi `false`): `NVK_SWITCH_DRAW`, `NVK_SWITCH_DYN_UBO_DELTA`, `NVK_SWITCH_NO_UBO_CBUF`.

## Aplikasi vs applet

Pada pemakaian Senran-Switch, `u32 __nx_applet_type = AppletType_Application;` di berkas utama dipakai agar memori aplikasi penuh (nxvk).
Untuk SDK ini belum dibandingkan terpisah.

## Memakai runtime di port yang sudah punya renderer sendiri (Senran-Switch, Pes2017-Switch)

Port dengan renderer Vulkan sendiri (mis. Vita3K) cukup memakai `MesaBO2::Vulkan` + `mesabo2_GetInstanceProcAddr`, dan menaruh
`mesabo2_guard_*` di sekitar pembuatan pipeline. `mesabo2_init` ditujukan untuk port baru yang belum punya swapchain; ia memakai
`VK_NN_vi_surface` dan satu antrean grafis+present, sehingga tidak otomatis cocok dengan renderer yang mengatur swapchain sendiri.
Catatan: overlay FPS memakai `vkCmdCopyBufferToImage` (butuh `TRANSFER_DST`), tidak memakai render pass.
