# Sumber dan lisensi

Repo ini hanya berisi skrip, modul CMake, header kecil, stub, dan contoh (lihat `LICENSE`, MIT).
Salinan SDK ada di `sdk/` (dua bagian zip; `tools/fetch-sdk.sh` menyusunnya). Sumber aslinya:

- Rilis `Release-1.1.0` repo `AlvaroEPena/bo2-360-nx` (aset `bo2-360-nx-release-1.1.0-switch+windows-build-kit.zip`,
  SHA-256 `5c973a38b0921650ebfddf47fd9064f46f5aefa60d019a84371cfb0af328a26f`). Repo BO2 berlisensi GPL-3.0.
- Basis Mesa menurut manifest rilis: `danfromtico/mesa-switch` commit `1a8c1a66d6f`. Mesa berlisensi MIT (lihat `licenses/` hasil unduhan).
- Kit juga memuat zstd (BSD) dan header Vulkan (Apache-2.0/MIT).

Jika Anda mendistribusikan NRO yang menautkan SDK ini, ikuti syarat lisensi tiap komponen (termasuk teks lisensi dalam `licenses/`
hasil `fetch-sdk.sh`). Ini bukan nasihat hukum.

`src/elf_stubs.c` berasal dari repo Pes2017-Switch (GPL-3.0, pemilik yang sama dengan repo ini).
