// Probe minimal: membuat VkInstance lewat NVK statis, mencetak perangkat dan versi API. Untuk NRO uji di Switch.
#include <switch.h>
#include <cstdio>
#include <vector>
#include <mesabo2/mesabo2.h>

int main() {
    consoleInit(nullptr);
    mesabo2_prepare();
    auto gipa = mesabo2_GetInstanceProcAddr;
    auto enumVersion = reinterpret_cast<PFN_vkEnumerateInstanceVersion>(gipa(nullptr, "vkEnumerateInstanceVersion"));
    auto createInstance = reinterpret_cast<PFN_vkCreateInstance>(gipa(nullptr, "vkCreateInstance"));
    uint32_t ver = 0;
    if (enumVersion) enumVersion(&ver);
    std::printf("API instance: %u.%u.%u\n", VK_VERSION_MAJOR(ver), VK_VERSION_MINOR(ver), VK_VERSION_PATCH(ver));
    VkApplicationInfo app{ VK_STRUCTURE_TYPE_APPLICATION_INFO };
    app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ci{ VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
    ci.pApplicationInfo = &app;
    VkInstance inst = VK_NULL_HANDLE;
    const VkResult r = createInstance ? createInstance(&ci, nullptr, &inst) : VK_ERROR_INITIALIZATION_FAILED;
    std::printf("vkCreateInstance: %d\n", static_cast<int>(r));
    if (r == VK_SUCCESS) {
        auto enumDev = reinterpret_cast<PFN_vkEnumeratePhysicalDevices>(gipa(inst, "vkEnumeratePhysicalDevices"));
        auto getProps = reinterpret_cast<PFN_vkGetPhysicalDeviceProperties>(gipa(inst, "vkGetPhysicalDeviceProperties"));
        uint32_t n = 0;
        enumDev(inst, &n, nullptr);
        std::vector<VkPhysicalDevice> devs(n);
        enumDev(inst, &n, devs.data());
        for (auto d : devs) {
            VkPhysicalDeviceProperties p{};
            getProps(d, &p);
            std::printf("GPU: %s (Vulkan %u.%u)\n", p.deviceName, VK_VERSION_MAJOR(p.apiVersion), VK_VERSION_MINOR(p.apiVersion));
        }
    }
    std::printf("\nTekan + untuk keluar\n");
    PadState pad;
    padConfigureInput(1, HidNpadStyleSet_NpadStandard);
    padInitializeDefault(&pad);
    while (appletMainLoop()) {
        padUpdate(&pad);
        if (padGetButtonsDown(&pad) & HidNpadButton_Plus) break;
        consoleUpdate(nullptr);
    }
    consoleExit(nullptr);
    return 0;
}
