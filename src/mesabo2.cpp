// mesabo2.cpp — runtime tipis untuk NVK statis di Switch. Belum dikompilasi/diuji sebagai pustaka mandiri.
#include <mesabo2/mesabo2.h>
#include <vulkan/vulkan_vi.h>
#include <switch.h>
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct Fns {
#define FN(name) PFN_##name name = nullptr;
    FN(vkCreateInstance) FN(vkDestroyInstance) FN(vkEnumeratePhysicalDevices) FN(vkGetPhysicalDeviceProperties)
    FN(vkGetPhysicalDeviceQueueFamilyProperties) FN(vkGetPhysicalDeviceMemoryProperties)
    FN(vkGetPhysicalDeviceSurfaceSupportKHR) FN(vkGetPhysicalDeviceSurfaceCapabilitiesKHR)
    FN(vkGetPhysicalDeviceSurfaceFormatsKHR) FN(vkGetPhysicalDeviceSurfacePresentModesKHR)
    FN(vkCreateDevice) FN(vkGetDeviceProcAddr) FN(vkCreateViSurfaceNN) FN(vkDestroySurfaceKHR)
    FN(vkDestroyDevice) FN(vkGetDeviceQueue) FN(vkCreateSwapchainKHR) FN(vkDestroySwapchainKHR)
    FN(vkGetSwapchainImagesKHR) FN(vkAcquireNextImageKHR) FN(vkQueuePresentKHR) FN(vkQueueSubmit)
    FN(vkCreateCommandPool) FN(vkDestroyCommandPool) FN(vkAllocateCommandBuffers) FN(vkBeginCommandBuffer)
    FN(vkEndCommandBuffer) FN(vkResetCommandBuffer) FN(vkCmdPipelineBarrier) FN(vkCmdClearColorImage)
    FN(vkCmdCopyBufferToImage) FN(vkCreateSemaphore) FN(vkDestroySemaphore) FN(vkCreateFence)
    FN(vkDestroyFence) FN(vkWaitForFences) FN(vkResetFences) FN(vkCreateBuffer) FN(vkDestroyBuffer)
    FN(vkGetBufferMemoryRequirements) FN(vkAllocateMemory) FN(vkFreeMemory) FN(vkBindBufferMemory)
    FN(vkMapMemory) FN(vkDeviceWaitIdle) FN(vkCreatePipelineCache) FN(vkDestroyPipelineCache)
    FN(vkGetPipelineCacheData)
#undef FN
};

constexpr uint32_t kOverlayW = 256, kOverlayH = 96;

struct FrameSlot {
    VkCommandPool pool = VK_NULL_HANDLE;
    VkCommandBuffer cmd = VK_NULL_HANDLE;
    VkFence fence = VK_NULL_HANDLE;
    VkSemaphore acquired = VK_NULL_HANDLE;
    VkBuffer overlay = VK_NULL_HANDLE;
    VkDeviceMemory overlay_memory = VK_NULL_HANDLE;
    uint8_t *overlay_pixels = nullptr;
};

struct Priv {
    Fns f;
    MesaBo2Config cfg{};
    VkSemaphore render_done[MESABO2_MAX_IMAGES] = {};
    FrameSlot slots[MESABO2_FRAMES_IN_FLIGHT];
    uint32_t slot = 0;
    VkPhysicalDeviceMemoryProperties memory{};
    bool swapchain_ok = false;
};

uint32_t g_fps_shown = 0;

template <class T> T load_i(MesaBo2Context *c, VkInstance i, const char *n) {
    return reinterpret_cast<T>(c->gipa(i, n));
}

int fail(const char *step, VkResult r) {
    std::fprintf(stderr, "[mesabo2] gagal: %s (%d)\n", step, static_cast<int>(r));
    return 1;
}

// ---- penghitung FPS (a8nx64 / Pes2017-Switch): digit hijau tujuh segmen di kotak hitam pada (8, 8) ----
uint32_t fps_tick() {
    static std::chrono::steady_clock::time_point since{};
    static uint32_t frames = 0;
    const auto now = std::chrono::steady_clock::now();
    if (since == std::chrono::steady_clock::time_point{}) since = now;
    frames++;
    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(now - since).count();
    if (us >= 500000) {
        g_fps_shown = static_cast<uint32_t>((uint64_t(frames) * 1000000ull + uint64_t(us) / 2) / uint64_t(us));
        frames = 0;
        since = now;
    }
    return g_fps_shown;
}

// Menulis piksel kotak ke `px` (box_w x box_h, 4 byte/piksel); mengembalikan false bila tidak muat.
bool fps_box(uint32_t fps, uint32_t width, uint32_t height, uint8_t *px, int &box_w, int &box_h) {
    int scale = static_cast<int>((height * 10 + 360) / 720);
    if (scale < 10) scale = 10;
    const int w = 12 * scale / 10, h = 20 * scale / 10;
    const int t = std::max(1, 4 * scale / 10), gap = 4 * scale / 10, pad = 3 * scale / 10;
    const int mid = (h - t) / 2;
    static const uint8_t seg[10] = { 0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f };
    fps = std::min<uint32_t>(fps, 999);
    int digits[3], n = 0;
    if (fps >= 100) digits[n++] = static_cast<int>(fps / 100);
    if (fps >= 10) digits[n++] = static_cast<int>(fps / 10 % 10);
    digits[n++] = static_cast<int>(fps % 10);
    box_w = n * (w + gap) - gap + 2 * pad;
    box_h = h + 2 * pad;
    if (box_w > static_cast<int>(kOverlayW) || box_h > static_cast<int>(kOverlayH) ||
        static_cast<uint32_t>(8 + box_w) > width || static_cast<uint32_t>(8 + box_h) > height)
        return false;
    for (int i = 0; i < box_w * box_h; i++) { px[i * 4] = 0; px[i * 4 + 1] = 0; px[i * 4 + 2] = 0; px[i * 4 + 3] = 255; }
    auto rect = [&](int x, int y, int rw, int rh) {   // hijau = byte 1 pada BGRA maupun RGBA
        for (int yy = y; yy < y + rh && yy < box_h; yy++)
            for (int xx = x; xx < x + rw && xx < box_w; xx++) px[(yy * box_w + xx) * 4 + 1] = 255;
    };
    for (int i = 0; i < n; i++) {
        const int x = pad + i * (w + gap), y = pad, m = seg[digits[i]];
        if (m & 1)  rect(x, y, w, t);
        if (m & 2)  rect(x + w - t, y, t, mid + t);
        if (m & 4)  rect(x + w - t, y + mid, t, h - mid);
        if (m & 8)  rect(x, y + h - t, w, t);
        if (m & 16) rect(x, y + mid, t, h - mid);
        if (m & 32) rect(x, y, t, mid + t);
        if (m & 64) rect(x, y + mid, w, t);
    }
    return true;
}

uint32_t find_memory(const VkPhysicalDeviceMemoryProperties &mp, uint32_t bits, VkMemoryPropertyFlags want) {
    for (uint32_t i = 0; i < mp.memoryTypeCount; i++)
        if ((bits & (1u << i)) && (mp.memoryTypes[i].propertyFlags & want) == want) return i;
    return UINT32_MAX;
}

void barrier(Priv *p, VkCommandBuffer cmd, VkImage image, VkImageLayout from, VkImageLayout to) {
    VkImageMemoryBarrier b{ VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER };
    b.srcAccessMask = VK_ACCESS_MEMORY_WRITE_BIT;
    b.dstAccessMask = VK_ACCESS_MEMORY_READ_BIT | VK_ACCESS_MEMORY_WRITE_BIT;
    b.oldLayout = from;
    b.newLayout = to;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = image;
    b.subresourceRange = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    p->f.vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, VK_PIPELINE_STAGE_ALL_COMMANDS_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
}

void destroy_swapchain(MesaBo2Context *c) {
    Priv *p = static_cast<Priv *>(c->priv);
    if (!p) return;
    if (c->swapchain) { p->f.vkDestroySwapchainKHR(c->device, c->swapchain, nullptr); c->swapchain = VK_NULL_HANDLE; }
    p->swapchain_ok = false;
}

int create_swapchain(MesaBo2Context *c) {
    Priv *p = static_cast<Priv *>(c->priv);
    VkSurfaceCapabilitiesKHR caps{};
    VkResult r = p->f.vkGetPhysicalDeviceSurfaceCapabilitiesKHR(c->physical_device, c->surface, &caps);
    if (r != VK_SUCCESS) return fail("vkGetPhysicalDeviceSurfaceCapabilitiesKHR", r);

    uint32_t nf = 0;
    p->f.vkGetPhysicalDeviceSurfaceFormatsKHR(c->physical_device, c->surface, &nf, nullptr);
    std::vector<VkSurfaceFormatKHR> formats(nf);
    p->f.vkGetPhysicalDeviceSurfaceFormatsKHR(c->physical_device, c->surface, &nf, formats.data());
    if (formats.empty()) return fail("tidak ada format permukaan", VK_ERROR_FORMAT_NOT_SUPPORTED);
    VkSurfaceFormatKHR chosen = formats[0];
    for (const auto &sf : formats)
        if (sf.format == VK_FORMAT_B8G8R8A8_UNORM || sf.format == VK_FORMAT_R8G8B8A8_UNORM) { chosen = sf; break; }

    uint32_t np = 0;
    p->f.vkGetPhysicalDeviceSurfacePresentModesKHR(c->physical_device, c->surface, &np, nullptr);
    std::vector<VkPresentModeKHR> modes(np);
    p->f.vkGetPhysicalDeviceSurfacePresentModesKHR(c->physical_device, c->surface, &np, modes.data());
    VkPresentModeKHR mode = VK_PRESENT_MODE_FIFO_KHR;
    if (!p->cfg.vsync && p->cfg.immediate_ok) {
        for (auto m : modes) if (m == VK_PRESENT_MODE_IMMEDIATE_KHR) mode = m;
        if (mode == VK_PRESENT_MODE_FIFO_KHR)
            for (auto m : modes) if (m == VK_PRESENT_MODE_MAILBOX_KHR) mode = m;
    }

    VkExtent2D extent = caps.currentExtent;
    if (extent.width == 0xFFFFFFFFu) {
        extent.width = p->cfg.width ? p->cfg.width : 1280;
        extent.height = p->cfg.height ? p->cfg.height : 720;
    }
    extent.width = std::clamp(extent.width, caps.minImageExtent.width, caps.maxImageExtent.width);
    extent.height = std::clamp(extent.height, caps.minImageExtent.height, caps.maxImageExtent.height);

    uint32_t count = std::max<uint32_t>(p->cfg.min_images ? p->cfg.min_images : 3, caps.minImageCount);
    if (caps.maxImageCount && count > caps.maxImageCount) count = caps.maxImageCount;
    if (count > MESABO2_MAX_IMAGES) count = MESABO2_MAX_IMAGES;

    VkImageUsageFlags usage = (VK_IMAGE_USAGE_TRANSFER_DST_BIT | p->cfg.extra_image_usage) & caps.supportedUsageFlags;
    if (!(usage & VK_IMAGE_USAGE_TRANSFER_DST_BIT)) return fail("swapchain tanpa TRANSFER_DST", VK_ERROR_FEATURE_NOT_PRESENT);

    VkCompositeAlphaFlagBitsKHR alpha = VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    if (!(caps.supportedCompositeAlpha & alpha)) {
        for (uint32_t bit = 1; bit <= 8; bit <<= 1)
            if (caps.supportedCompositeAlpha & bit) { alpha = static_cast<VkCompositeAlphaFlagBitsKHR>(bit); break; }
    }

    VkSwapchainCreateInfoKHR sc{ VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR };
    sc.surface = c->surface;
    sc.minImageCount = count;
    sc.imageFormat = chosen.format;
    sc.imageColorSpace = chosen.colorSpace;
    sc.imageExtent = extent;
    sc.imageArrayLayers = 1;
    sc.imageUsage = usage;
    sc.imageSharingMode = VK_SHARING_MODE_EXCLUSIVE;
    sc.preTransform = caps.currentTransform;
    sc.compositeAlpha = alpha;
    sc.presentMode = mode;
    sc.clipped = VK_TRUE;
    VkSwapchainKHR old = c->swapchain;
    sc.oldSwapchain = old;
    VkSwapchainKHR created = VK_NULL_HANDLE;
    r = p->f.vkCreateSwapchainKHR(c->device, &sc, nullptr, &created);
    if (old) p->f.vkDestroySwapchainKHR(c->device, old, nullptr);
    c->swapchain = created;
    if (r != VK_SUCCESS) return fail("vkCreateSwapchainKHR", r);

    c->format = chosen.format;
    c->extent = extent;
    uint32_t n = 0;
    p->f.vkGetSwapchainImagesKHR(c->device, c->swapchain, &n, nullptr);
    n = std::min<uint32_t>(n, MESABO2_MAX_IMAGES);
    c->image_count = n;
    p->f.vkGetSwapchainImagesKHR(c->device, c->swapchain, &n, c->images);
    for (uint32_t i = 0; i < c->image_count; i++) {
        if (!p->render_done[i]) {
            VkSemaphoreCreateInfo si{ VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
            if ((r = p->f.vkCreateSemaphore(c->device, &si, nullptr, &p->render_done[i])) != VK_SUCCESS) return fail("semaphore", r);
        }
    }
    p->swapchain_ok = true;
    return 0;
}

}  // namespace

extern "C" {

void mesabo2_prepare(void) {
    // paket nxvk menolak berjalan tanpa ini; pada SDK BO2 belum dibuktikan perlu (tidak merusak)
    setenv("NVK_I_WANT_A_BROKEN_VULKAN_DRIVER", "1", 0);
}

uint32_t mesabo2_fps(void) { return g_fps_shown; }

int mesabo2_init(const MesaBo2Config *config, MesaBo2Context *c) {
    std::memset(c, 0, sizeof *c);
    Priv *p = new Priv();
    c->priv = p;
    if (config) p->cfg = *config;
    if (!p->cfg.app_name) p->cfg.app_name = "MesaBO2";
    if (!p->cfg.vsync && !p->cfg.immediate_ok) p->cfg.vsync = 1;
    mesabo2_prepare();

    c->gipa = mesabo2_GetInstanceProcAddr;
    p->f.vkCreateInstance = load_i<PFN_vkCreateInstance>(c, VK_NULL_HANDLE, "vkCreateInstance");
    if (!p->f.vkCreateInstance) return fail("vkCreateInstance tidak ada", VK_ERROR_INITIALIZATION_FAILED);

    std::vector<const char *> iext = { "VK_KHR_surface", "VK_NN_vi_surface" };
    for (uint32_t i = 0; i < p->cfg.extra_instance_ext_count; i++) iext.push_back(p->cfg.extra_instance_ext[i]);
    VkApplicationInfo app{ VK_STRUCTURE_TYPE_APPLICATION_INFO };
    app.pApplicationName = p->cfg.app_name;
    app.pEngineName = "MesaBO2-Switch";
    app.apiVersion = VK_API_VERSION_1_1;
    VkInstanceCreateInfo ici{ VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO };
    ici.pApplicationInfo = &app;
    ici.enabledExtensionCount = static_cast<uint32_t>(iext.size());
    ici.ppEnabledExtensionNames = iext.data();
    VkResult r = p->f.vkCreateInstance(&ici, nullptr, &c->instance);
    if (r != VK_SUCCESS) return fail("vkCreateInstance", r);

#define LI(name) p->f.name = load_i<PFN_##name>(c, c->instance, #name)
    LI(vkDestroyInstance); LI(vkEnumeratePhysicalDevices); LI(vkGetPhysicalDeviceProperties);
    LI(vkGetPhysicalDeviceQueueFamilyProperties); LI(vkGetPhysicalDeviceMemoryProperties);
    LI(vkGetPhysicalDeviceSurfaceSupportKHR); LI(vkGetPhysicalDeviceSurfaceCapabilitiesKHR);
    LI(vkGetPhysicalDeviceSurfaceFormatsKHR); LI(vkGetPhysicalDeviceSurfacePresentModesKHR);
    LI(vkCreateDevice); LI(vkGetDeviceProcAddr); LI(vkCreateViSurfaceNN); LI(vkDestroySurfaceKHR);
#undef LI
    c->gdpa = p->f.vkGetDeviceProcAddr;
    if (!p->f.vkCreateViSurfaceNN || !p->f.vkEnumeratePhysicalDevices) return fail("fungsi instance tidak lengkap", VK_ERROR_INITIALIZATION_FAILED);

    uint32_t nd = 0;
    p->f.vkEnumeratePhysicalDevices(c->instance, &nd, nullptr);
    if (!nd) return fail("tidak ada GPU", VK_ERROR_INITIALIZATION_FAILED);
    nd = 1;
    p->f.vkEnumeratePhysicalDevices(c->instance, &nd, &c->physical_device);
    VkPhysicalDeviceProperties props{};
    p->f.vkGetPhysicalDeviceProperties(c->physical_device, &props);
    std::snprintf(c->gpu_name, sizeof c->gpu_name, "%s", props.deviceName);
    p->f.vkGetPhysicalDeviceMemoryProperties(c->physical_device, &p->memory);

    NWindow *win = nwindowGetDefault();
    if (p->cfg.width && p->cfg.height) nwindowSetDimensions(win, p->cfg.width, p->cfg.height);
    VkViSurfaceCreateInfoNN si{ VK_STRUCTURE_TYPE_VI_SURFACE_CREATE_INFO_NN };
    si.window = win;
    if ((r = p->f.vkCreateViSurfaceNN(c->instance, &si, nullptr, &c->surface)) != VK_SUCCESS) return fail("vkCreateViSurfaceNN", r);

    uint32_t nq = 0;
    p->f.vkGetPhysicalDeviceQueueFamilyProperties(c->physical_device, &nq, nullptr);
    std::vector<VkQueueFamilyProperties> qf(nq);
    p->f.vkGetPhysicalDeviceQueueFamilyProperties(c->physical_device, &nq, qf.data());
    c->queue_family = UINT32_MAX;
    for (uint32_t i = 0; i < nq; i++) {
        VkBool32 present = VK_FALSE;
        p->f.vkGetPhysicalDeviceSurfaceSupportKHR(c->physical_device, i, c->surface, &present);
        if ((qf[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) && present) { c->queue_family = i; break; }
    }
    if (c->queue_family == UINT32_MAX) return fail("tidak ada antrean grafis+present", VK_ERROR_INITIALIZATION_FAILED);

    float prio = 1.0f;
    VkDeviceQueueCreateInfo qi{ VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO };
    qi.queueFamilyIndex = c->queue_family;
    qi.queueCount = 1;
    qi.pQueuePriorities = &prio;
    std::vector<const char *> dext = { "VK_KHR_swapchain" };
    for (uint32_t i = 0; i < p->cfg.extra_device_ext_count; i++) dext.push_back(p->cfg.extra_device_ext[i]);
    VkDeviceCreateInfo dci{ VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO };
    dci.queueCreateInfoCount = 1;
    dci.pQueueCreateInfos = &qi;
    dci.enabledExtensionCount = static_cast<uint32_t>(dext.size());
    dci.ppEnabledExtensionNames = dext.data();
    dci.pEnabledFeatures = p->cfg.features;
    if ((r = p->f.vkCreateDevice(c->physical_device, &dci, nullptr, &c->device)) != VK_SUCCESS) return fail("vkCreateDevice", r);

#define LD(name) p->f.name = reinterpret_cast<PFN_##name>(c->gdpa(c->device, #name))
    LD(vkDestroyDevice); LD(vkGetDeviceQueue); LD(vkCreateSwapchainKHR); LD(vkDestroySwapchainKHR);
    LD(vkGetSwapchainImagesKHR); LD(vkAcquireNextImageKHR); LD(vkQueuePresentKHR); LD(vkQueueSubmit);
    LD(vkCreateCommandPool); LD(vkDestroyCommandPool); LD(vkAllocateCommandBuffers); LD(vkBeginCommandBuffer);
    LD(vkEndCommandBuffer); LD(vkResetCommandBuffer); LD(vkCmdPipelineBarrier); LD(vkCmdClearColorImage);
    LD(vkCmdCopyBufferToImage); LD(vkCreateSemaphore); LD(vkDestroySemaphore); LD(vkCreateFence);
    LD(vkDestroyFence); LD(vkWaitForFences); LD(vkResetFences); LD(vkCreateBuffer); LD(vkDestroyBuffer);
    LD(vkGetBufferMemoryRequirements); LD(vkAllocateMemory); LD(vkFreeMemory); LD(vkBindBufferMemory);
    LD(vkMapMemory); LD(vkDeviceWaitIdle); LD(vkCreatePipelineCache); LD(vkDestroyPipelineCache);
    LD(vkGetPipelineCacheData);
#undef LD
    p->f.vkGetDeviceQueue(c->device, c->queue_family, 0, &c->queue);

    for (auto &s : p->slots) {
        VkCommandPoolCreateInfo pi{ VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO };
        pi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
        pi.queueFamilyIndex = c->queue_family;
        if ((r = p->f.vkCreateCommandPool(c->device, &pi, nullptr, &s.pool)) != VK_SUCCESS) return fail("command pool", r);
        VkCommandBufferAllocateInfo ai{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO };
        ai.commandPool = s.pool;
        ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
        ai.commandBufferCount = 1;
        if ((r = p->f.vkAllocateCommandBuffers(c->device, &ai, &s.cmd)) != VK_SUCCESS) return fail("command buffer", r);
        VkFenceCreateInfo fi{ VK_STRUCTURE_TYPE_FENCE_CREATE_INFO };
        fi.flags = VK_FENCE_CREATE_SIGNALED_BIT;
        if ((r = p->f.vkCreateFence(c->device, &fi, nullptr, &s.fence)) != VK_SUCCESS) return fail("fence", r);
        VkSemaphoreCreateInfo smi{ VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO };
        if ((r = p->f.vkCreateSemaphore(c->device, &smi, nullptr, &s.acquired)) != VK_SUCCESS) return fail("semaphore", r);
    }
    if (create_swapchain(c)) return 2;
    std::fprintf(stderr, "[mesabo2] siap: %s, swapchain %ux%u x%u format %d\n", c->gpu_name, c->extent.width, c->extent.height,
                 c->image_count, static_cast<int>(c->format));
    return 0;
}

int mesabo2_begin_frame(MesaBo2Context *c, MesaBo2Frame *frame) {
    Priv *p = static_cast<Priv *>(c->priv);
    if (!p->swapchain_ok && create_swapchain(c)) return -1;
    FrameSlot &s = p->slots[p->slot];
    p->f.vkWaitForFences(c->device, 1, &s.fence, VK_TRUE, UINT64_MAX);
    uint32_t index = 0;
    VkResult r = p->f.vkAcquireNextImageKHR(c->device, c->swapchain, UINT64_MAX, s.acquired, VK_NULL_HANDLE, &index);
    if (r == VK_ERROR_OUT_OF_DATE_KHR || r == VK_SUBOPTIMAL_KHR) {
        if (r == VK_ERROR_OUT_OF_DATE_KHR) { p->f.vkDeviceWaitIdle(c->device); p->swapchain_ok = false; return 1; }
    } else if (r != VK_SUCCESS) {
        return -fail("vkAcquireNextImageKHR", r);
    }
    p->f.vkResetFences(c->device, 1, &s.fence);
    p->f.vkResetCommandBuffer(s.cmd, 0);
    VkCommandBufferBeginInfo bi{ VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO };
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    p->f.vkBeginCommandBuffer(s.cmd, &bi);
    frame->cmd = s.cmd;
    frame->image = c->images[index];
    frame->image_index = index;
    frame->frame_slot = p->slot;
    frame->layout = VK_IMAGE_LAYOUT_UNDEFINED;
    barrier(p, s.cmd, frame->image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    frame->layout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL;
    return 0;
}

void mesabo2_transition(MesaBo2Context *c, MesaBo2Frame *frame, VkImageLayout to) {
    Priv *p = static_cast<Priv *>(c->priv);
    if (frame->layout == to) return;
    barrier(p, frame->cmd, frame->image, frame->layout, to);
    frame->layout = to;
}

void mesabo2_clear(MesaBo2Context *c, MesaBo2Frame *frame, float r, float g, float b, float a) {
    Priv *p = static_cast<Priv *>(c->priv);
    mesabo2_transition(c, frame, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkClearColorValue color;
    color.float32[0] = r; color.float32[1] = g; color.float32[2] = b; color.float32[3] = a;
    VkImageSubresourceRange range{ VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1 };
    p->f.vkCmdClearColorImage(frame->cmd, frame->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, &color, 1, &range);
}

static void draw_overlay(MesaBo2Context *c, Priv *p, MesaBo2Frame *frame) {
    FrameSlot &s = p->slots[frame->frame_slot];
    if (!s.overlay) {
        VkBufferCreateInfo bi{ VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO };
        bi.size = VkDeviceSize(kOverlayW) * kOverlayH * 4;
        bi.usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT;
        if (p->f.vkCreateBuffer(c->device, &bi, nullptr, &s.overlay) != VK_SUCCESS) { s.overlay = VK_NULL_HANDLE; return; }
        VkMemoryRequirements need{};
        p->f.vkGetBufferMemoryRequirements(c->device, s.overlay, &need);
        VkMemoryAllocateInfo mai{ VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO };
        mai.allocationSize = need.size;
        mai.memoryTypeIndex = find_memory(p->memory, need.memoryTypeBits, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        void *mapped = nullptr;
        if (mai.memoryTypeIndex == UINT32_MAX ||
            p->f.vkAllocateMemory(c->device, &mai, nullptr, &s.overlay_memory) != VK_SUCCESS ||
            p->f.vkBindBufferMemory(c->device, s.overlay, s.overlay_memory, 0) != VK_SUCCESS ||
            p->f.vkMapMemory(c->device, s.overlay_memory, 0, VK_WHOLE_SIZE, 0, &mapped) != VK_SUCCESS) {
            p->f.vkDestroyBuffer(c->device, s.overlay, nullptr);
            s.overlay = VK_NULL_HANDLE;
            if (s.overlay_memory) { p->f.vkFreeMemory(c->device, s.overlay_memory, nullptr); s.overlay_memory = VK_NULL_HANDLE; }
            p->cfg.fps_counter = 0;   // tidak didukung: matikan
            return;
        }
        s.overlay_pixels = static_cast<uint8_t *>(mapped);
    }
    int bw = 0, bh = 0;
    if (!fps_box(fps_tick(), c->extent.width, c->extent.height, s.overlay_pixels, bw, bh)) return;
    mesabo2_transition(c, frame, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    VkBufferImageCopy copy{};
    copy.bufferRowLength = static_cast<uint32_t>(bw);
    copy.bufferImageHeight = static_cast<uint32_t>(bh);
    copy.imageSubresource = { VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1 };
    copy.imageOffset = { 8, 8, 0 };
    copy.imageExtent = { static_cast<uint32_t>(bw), static_cast<uint32_t>(bh), 1 };
    p->f.vkCmdCopyBufferToImage(frame->cmd, s.overlay, frame->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &copy);
}

int mesabo2_end_frame(MesaBo2Context *c, MesaBo2Frame *frame) {
    Priv *p = static_cast<Priv *>(c->priv);
    FrameSlot &s = p->slots[frame->frame_slot];
    if (p->cfg.fps_counter) draw_overlay(c, p, frame);
    mesabo2_transition(c, frame, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR);
    p->f.vkEndCommandBuffer(frame->cmd);

    const VkPipelineStageFlags wait_stage = VK_PIPELINE_STAGE_ALL_COMMANDS_BIT;
    VkSubmitInfo si{ VK_STRUCTURE_TYPE_SUBMIT_INFO };
    si.waitSemaphoreCount = 1;
    si.pWaitSemaphores = &s.acquired;
    si.pWaitDstStageMask = &wait_stage;
    si.commandBufferCount = 1;
    si.pCommandBuffers = &frame->cmd;
    si.signalSemaphoreCount = 1;
    si.pSignalSemaphores = &p->render_done[frame->image_index];
    VkResult r = p->f.vkQueueSubmit(c->queue, 1, &si, s.fence);
    if (r != VK_SUCCESS) return -fail("vkQueueSubmit", r);

    VkPresentInfoKHR pi{ VK_STRUCTURE_TYPE_PRESENT_INFO_KHR };
    pi.waitSemaphoreCount = 1;
    pi.pWaitSemaphores = &p->render_done[frame->image_index];
    pi.swapchainCount = 1;
    pi.pSwapchains = &c->swapchain;
    pi.pImageIndices = &frame->image_index;
    r = p->f.vkQueuePresentKHR(c->queue, &pi);
    p->slot = (p->slot + 1) % MESABO2_FRAMES_IN_FLIGHT;
    if (r == VK_ERROR_OUT_OF_DATE_KHR) { p->swapchain_ok = false; return 1; }
    if (r != VK_SUCCESS && r != VK_SUBOPTIMAL_KHR) return -fail("vkQueuePresentKHR", r);
    return 0;
}

void mesabo2_shutdown(MesaBo2Context *c) {
    Priv *p = static_cast<Priv *>(c->priv);
    if (!p) return;
    if (c->device) {
        p->f.vkDeviceWaitIdle(c->device);
        for (auto &s : p->slots) {
            if (s.overlay) p->f.vkDestroyBuffer(c->device, s.overlay, nullptr);
            if (s.overlay_memory) p->f.vkFreeMemory(c->device, s.overlay_memory, nullptr);
            if (s.acquired) p->f.vkDestroySemaphore(c->device, s.acquired, nullptr);
            if (s.fence) p->f.vkDestroyFence(c->device, s.fence, nullptr);
            if (s.pool) p->f.vkDestroyCommandPool(c->device, s.pool, nullptr);
        }
        for (auto sem : p->render_done) if (sem) p->f.vkDestroySemaphore(c->device, sem, nullptr);
        destroy_swapchain(c);
        p->f.vkDestroyDevice(c->device, nullptr);
    }
    if (c->instance) {
        if (c->surface) p->f.vkDestroySurfaceKHR(c->instance, c->surface, nullptr);
        p->f.vkDestroyInstance(c->instance, nullptr);
    }
    delete p;
    std::memset(c, 0, sizeof *c);
}

VkPipelineCache mesabo2_pipeline_cache_load(MesaBo2Context *c, const char *path) {
    Priv *p = static_cast<Priv *>(c->priv);
    std::vector<uint8_t> data;
    if (FILE *f = std::fopen(path, "rb")) {
        std::fseek(f, 0, SEEK_END);
        const long n = std::ftell(f);
        std::fseek(f, 0, SEEK_SET);
        if (n > 0) {
            data.resize(static_cast<size_t>(n));
            if (std::fread(data.data(), 1, data.size(), f) != data.size()) data.clear();
        }
        std::fclose(f);
    }
    VkPipelineCacheCreateInfo ci{ VK_STRUCTURE_TYPE_PIPELINE_CACHE_CREATE_INFO };
    ci.initialDataSize = data.size();
    ci.pInitialData = data.empty() ? nullptr : data.data();
    VkPipelineCache cache = VK_NULL_HANDLE;
    VkResult r = p->f.vkCreatePipelineCache(c->device, &ci, nullptr, &cache);
    if (r != VK_SUCCESS && !data.empty()) {   // data lama tak cocok: mulai dari kosong
        ci.initialDataSize = 0;
        ci.pInitialData = nullptr;
        r = p->f.vkCreatePipelineCache(c->device, &ci, nullptr, &cache);
    }
    return r == VK_SUCCESS ? cache : VK_NULL_HANDLE;
}

int mesabo2_pipeline_cache_save(MesaBo2Context *c, VkPipelineCache cache, const char *path) {
    Priv *p = static_cast<Priv *>(c->priv);
    size_t size = 0;
    if (!cache || p->f.vkGetPipelineCacheData(c->device, cache, &size, nullptr) != VK_SUCCESS || !size) return 1;
    std::vector<uint8_t> data(size);
    if (p->f.vkGetPipelineCacheData(c->device, cache, &size, data.data()) != VK_SUCCESS) return 1;
    std::string tmp = std::string(path) + ".tmp";
    FILE *f = std::fopen(tmp.c_str(), "wb");
    if (!f) return 1;
    const bool ok = std::fwrite(data.data(), 1, size, f) == size;
    std::fclose(f);
    if (!ok) { std::remove(tmp.c_str()); return 1; }
    std::remove(path);
    return std::rename(tmp.c_str(), path) == 0 ? 0 : 1;
}

}  // extern "C"
