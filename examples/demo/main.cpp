// Demo runtime: layar berganti warna + penghitung FPS hijau di kiri atas. Tutup dengan tombol +. Belum diuji.
#include <switch.h>
#include <cmath>
#include <cstdio>
#include <mesabo2/mesabo2.h>

int main() {
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    PadState pad;
    padInitializeDefault(&pad);
    mesabo2_guard_init("sdmc:/switch/mesabo2-demo");
    MesaBo2Config cfg{};
    cfg.app_name = "MesaBO2 Demo";
    cfg.vsync = 1;
    cfg.fps_counter = 1;
    MesaBo2Context ctx;
    if (mesabo2_init(&cfg, &ctx)) return 1;
    VkPipelineCache cache = mesabo2_pipeline_cache_load(&ctx, "sdmc:/switch/mesabo2-demo/pipeline.cache");
    float t = 0;
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        MesaBo2Frame f;
        const int r = mesabo2_begin_frame(&ctx, &f);
        if (r != 0) continue;   // 1 = swapchain dibuat ulang, <0 = galat
        t += 0.016f;
        mesabo2_clear(&ctx, &f, 0.5f + 0.5f * std::sin(t), 0.5f + 0.5f * std::sin(t * 0.7f), 0.5f + 0.5f * std::sin(t * 1.3f), 1.f);
        if (mesabo2_end_frame(&ctx, &f) < 0) break;
    }
    mesabo2_pipeline_cache_save(&ctx, cache, "sdmc:/switch/mesabo2-demo/pipeline.cache");
    mesabo2_shutdown(&ctx);
    return 0;
}
