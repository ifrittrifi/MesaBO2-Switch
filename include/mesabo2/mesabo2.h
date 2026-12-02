/* mesabo2.h — runtime tipis untuk memakai NVK statis (SDK Mesa Horizon, rilis BO2) di port Switch.
 *
 * Menyediakan: entrypoint driver, pembuatan instance/device/swapchain lewat VK_NN_vi_surface, siklus frame
 * (acquire -> rekam -> present), penghitung FPS, simpan/muat VkPipelineCache, dan penjaga shader (jaring pengaman
 * bila kompiler shader NVK membunuh proses). Murni C API; dipakai dari C maupun C++.
 * Belum dikompilasi/diuji sebagai pustaka mandiri. */
#pragma once
#ifndef VK_NO_PROTOTYPES
#define VK_NO_PROTOTYPES
#endif
#ifndef VK_USE_PLATFORM_VI_NN
#define VK_USE_PLATFORM_VI_NN
#endif
#include <stdint.h>
#include <vulkan/vulkan.h>
#ifdef __cplusplus
extern "C" {
#endif

/* ---- driver ---------------------------------------------------------------------------------------------------- */

/* Entrypoint publik libvulkan.a (alias asm: tidak bentrok dengan penunjuk fungsi milik loader dinamis port). */
PFN_vkVoidFunction mesabo2_GetInstanceProcAddr(VkInstance instance, const char *name) __asm__("vkGetInstanceProcAddr");

/* Panggil sekali di awal main(), sebelum membuat instance. Aman diulang. */
void mesabo2_prepare(void);

/* ---- konteks --------------------------------------------------------------------------------------------------- */

#define MESABO2_MAX_IMAGES 8

typedef struct MesaBo2Config {
    const char *app_name;                  /* bawaan "MesaBO2" */
    uint32_t width, height;                /* 0 = ukuran jendela bawaan sistem (handheld/dock) */
    uint32_t min_images;                   /* 0 = 3 */
    int vsync;                             /* 1 (bawaan bila 0 dan immediate_ok=0) = FIFO */
    int immediate_ok;                      /* 1 = boleh IMMEDIATE/MAILBOX saat vsync=0 */
    int fps_counter;                       /* 1 = gambar penghitung FPS (hijau di kotak hitam, kiri atas) */
    VkImageUsageFlags extra_image_usage;   /* mis. VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT; TRANSFER_DST selalu diminta */
    const char *const *extra_instance_ext; uint32_t extra_instance_ext_count;
    const char *const *extra_device_ext;   uint32_t extra_device_ext_count;
    const VkPhysicalDeviceFeatures *features;   /* boleh NULL; fitur yang diminta port */
} MesaBo2Config;

typedef struct MesaBo2Context {
    VkInstance instance;
    VkPhysicalDevice physical_device;
    VkDevice device;
    VkQueue queue;
    uint32_t queue_family;
    VkSurfaceKHR surface;
    VkSwapchainKHR swapchain;
    VkFormat format;
    VkExtent2D extent;
    uint32_t image_count;
    VkImage images[MESABO2_MAX_IMAGES];
    PFN_vkGetInstanceProcAddr gipa;
    PFN_vkGetDeviceProcAddr gdpa;
    char gpu_name[256];
    void *priv;                            /* milik runtime */
} MesaBo2Context;

/* 0 = berhasil. Nilai lain = langkah yang gagal (dicetak ke stderr). */
int mesabo2_init(const MesaBo2Config *config, MesaBo2Context *ctx);
void mesabo2_shutdown(MesaBo2Context *ctx);

/* ---- siklus frame ---------------------------------------------------------------------------------------------- */

typedef struct MesaBo2Frame {
    VkCommandBuffer cmd;                   /* sudah dalam keadaan merekam */
    VkImage image;                         /* gambar swapchain yang diperoleh */
    uint32_t image_index;
    VkImageLayout layout;                  /* tata letak saat ini; awal TRANSFER_DST_OPTIMAL. Perbarui bila port mengubahnya */
    uint32_t frame_slot;                   /* 0..frames_in_flight-1, untuk sumber daya per frame milik port */
} MesaBo2Frame;

/* 0 = siap merekam; 1 = swapchain perlu dibuat ulang/lewati frame ini; <0 = gagal. */
int mesabo2_begin_frame(MesaBo2Context *ctx, MesaBo2Frame *frame);
/* Gambar penghitung FPS (bila aktif), ubah tata letak ke PRESENT, kirim, tampilkan. */
int mesabo2_end_frame(MesaBo2Context *ctx, MesaBo2Frame *frame);

/* Ubah tata letak gambar frame (barrier sederhana, semua stage); memperbarui frame->layout. */
void mesabo2_transition(MesaBo2Context *ctx, MesaBo2Frame *frame, VkImageLayout new_layout);
/* Isi seluruh gambar dengan satu warna (memakai TRANSFER_DST). */
void mesabo2_clear(MesaBo2Context *ctx, MesaBo2Frame *frame, float r, float g, float b, float a);

#define MESABO2_FRAMES_IN_FLIGHT 2

/* FPS dari penghitung (frame per setengah detik); 0 sebelum ada ukuran pertama. */
uint32_t mesabo2_fps(void);

/* ---- cache pipeline -------------------------------------------------------------------------------------------- */

/* Muat VkPipelineCache dari berkas (kosong bila tidak ada/rusak). Hasil selalu valid selama berhasil dibuat. */
VkPipelineCache mesabo2_pipeline_cache_load(MesaBo2Context *ctx, const char *path);
/* Simpan isi cache ke berkas (tulis ke berkas sementara lalu rename). Panggil berkala dan saat keluar. */
int mesabo2_pipeline_cache_save(MesaBo2Context *ctx, VkPipelineCache cache, const char *path);

/* ---- penjaga shader -------------------------------------------------------------------------------------------- */
/* Kompiler shader NVK (NAK) bisa panic dan mematikan proses pada shader tertentu. Bungkus pembuatan pipeline:
 *   if (mesabo2_guard_blocked(key)) { lewati draw }
 *   mesabo2_guard_begin(key); vkCreateGraphicsPipelines(...); mesabo2_guard_end();
 * Jika proses mati di antara begin dan end, start berikutnya memasukkan `key` ke daftar hitam (vk_bad.txt).
 * begin/end menyerialkan kompilasi (mutex) agar penanda tidak tertukar. key = teks tanpa spasi/baris baru (mis. hash shader). */
void mesabo2_guard_init(const char *dir);
int mesabo2_guard_blocked(const char *key);
void mesabo2_guard_begin(const char *key);
void mesabo2_guard_end(void);

#ifdef __cplusplus
}
#endif
