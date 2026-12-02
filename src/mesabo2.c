/* mesabo2.c — persiapan lingkungan untuk NVK statis (belum diuji lintas port). */
#include <stdlib.h>
#include <mesabo2/mesabo2.h>

void mesabo2_prepare(void) {
    /* Driver Mesa untuk Switch dipakai sebagai aplikasi homebrew; tanpa ini sebagian build NVK menolak jalan. */
    setenv("NVK_I_WANT_A_BROKEN_VULKAN_DRIVER", "1", 0);
}
