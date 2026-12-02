// guard.cpp — penjaga shader: catat pasangan yang sedang dikompilasi; bila proses mati, masuk daftar hitam. Belum diuji.
#include <mesabo2/mesabo2.h>
#include <cstdio>
#include <mutex>
#include <set>
#include <string>

namespace {
std::mutex g_serial;        // dipegang antara begin dan end
std::mutex g_state;
std::set<std::string> g_bad;
std::string g_bad_path, g_pending_path;
bool g_ready = false;

std::string trim(std::string s) {
    while (!s.empty() && (s.back() == '\n' || s.back() == '\r' || s.back() == ' ')) s.pop_back();
    return s;
}
}  // namespace

extern "C" {

void mesabo2_guard_init(const char *dir) {
    std::lock_guard<std::mutex> lock(g_state);
    const std::string base = std::string(dir && *dir ? dir : ".") + "/";
    g_bad_path = base + "vk_bad.txt";
    g_pending_path = base + "vk_pending.txt";
    g_bad.clear();
    char line[512];
    if (FILE *pf = std::fopen(g_pending_path.c_str(), "r")) {
        std::string key;
        if (std::fgets(line, sizeof line, pf)) key = trim(line);
        std::fclose(pf);
        std::remove(g_pending_path.c_str());
        if (!key.empty()) {
            if (FILE *bf = std::fopen(g_bad_path.c_str(), "a")) { std::fprintf(bf, "%s\n", key.c_str()); std::fclose(bf); }
            std::fprintf(stderr, "[mesabo2] penjaga shader: kunci penyebab mati sebelumnya masuk daftar hitam: %s\n", key.c_str());
        }
    }
    if (FILE *bf = std::fopen(g_bad_path.c_str(), "r")) {
        while (std::fgets(line, sizeof line, bf)) {
            const std::string key = trim(line);
            if (!key.empty()) g_bad.insert(key);
        }
        std::fclose(bf);
    }
    g_ready = true;
    std::fprintf(stderr, "[mesabo2] penjaga shader: %zu kunci di daftar hitam\n", g_bad.size());
}

int mesabo2_guard_blocked(const char *key) {
    std::lock_guard<std::mutex> lock(g_state);
    return g_ready && g_bad.count(key) ? 1 : 0;
}

void mesabo2_guard_begin(const char *key) {
    g_serial.lock();
    std::lock_guard<std::mutex> lock(g_state);
    if (!g_ready) return;
    if (FILE *pf = std::fopen(g_pending_path.c_str(), "w")) {
        std::fprintf(pf, "%s\n", key);
        std::fflush(pf);
        std::fclose(pf);
    }
}

void mesabo2_guard_end(void) {
    {
        std::lock_guard<std::mutex> lock(g_state);
        if (g_ready) std::remove(g_pending_path.c_str());
    }
    g_serial.unlock();
}

}  // extern "C"
