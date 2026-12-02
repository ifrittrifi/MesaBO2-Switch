/* mesabo2.h — penolong tipis untuk memakai NVK statis dari SDK Mesa Horizon (rilis BO2).
 * libvulkan.a mengekspor vkGetInstanceProcAddr publik; Horizon tidak punya loader Vulkan sistem.
 * Alias asm menghindari bentrok nama dengan penunjuk fungsi di vulkan.hpp / loader dinamis milik port.
 * Belum diuji lintas port. */
#pragma once
#include <vulkan/vulkan.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Entrypoint publik dari libvulkan.a (dipakai sebagai PFN_vkGetInstanceProcAddr). */
PFN_vkVoidFunction mesabo2_GetInstanceProcAddr(VkInstance instance, const char *name)
    __asm__("vkGetInstanceProcAddr");

/* Persiapan sebelum vkCreateInstance: panggil sekali di awal main(). Aman dipanggil berulang. */
void mesabo2_prepare(void);

#ifdef __cplusplus
}
#endif
