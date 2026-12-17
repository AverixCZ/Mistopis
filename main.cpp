#include "src/app.hpp"
#include "src/gtk3_dyn.hpp"

#include <cstring>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#endif

namespace {

#ifdef _WIN32
void gio_warning_filter(const char* log_domain, int log_level, const char* message, gtk3::gpointer user_data) {
    if (message && std::strstr(message, "Unexpectedly, UWP app") != nullptr) {
        return;
    }
    auto* api = static_cast<gtk3::Api*>(user_data);
    if (api && api->g_log_default_handler) {
        api->g_log_default_handler(log_domain, log_level, message, nullptr);
    }
}
#endif

std::string find_assets_dir(const char* argv0) {
    namespace fs = std::filesystem;
    std::vector<fs::path> candidates;

    if (argv0 && argv0[0] != '\0') {
        std::error_code ec;
        fs::path exe_dir = fs::weakly_canonical(argv0, ec).parent_path();
        if (!exe_dir.empty()) {
            candidates.push_back(exe_dir / "assets");
            candidates.push_back(exe_dir.parent_path() / "assets");
        }
    }
    candidates.push_back(fs::current_path() / "assets");
#ifdef MISTOPIS_ASSETS_DIR
    candidates.push_back(fs::path(MISTOPIS_ASSETS_DIR));
#endif

    for (const auto& dir : candidates) {
        std::error_code ec;
        if (fs::exists(dir / "maps" / "cr.jpg", ec) &&
            fs::exists(dir / "maps" / "evropa.jpg", ec) &&
            fs::exists(dir / "maps" / "svet.jpg", ec)) {
            return dir.string();
        }
    }
    return {};
}

} // namespace

int main(int argc, char** argv) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    gtk3::Api api{};
    const char* err = nullptr;
    if (!gtk3::load_api(api, &err)) {
        std::cerr << "Nepodařilo se načíst knihovny GTK3/Cairo: "
                  << (err ? err : "neznámá chyba") << "\n";
        return 1;
    }

#ifdef _WIN32
    if (api.g_log_set_handler) {
        api.g_log_set_handler("GLib-GIO", gtk3::G_LOG_LEVEL_WARNING, &gio_warning_filter, &api);
    }
#endif

    api.gtk_init(&argc, &argv);

    std::string assets_dir = find_assets_dir(argc > 0 ? argv[0] : nullptr);
    if (assets_dir.empty()) {
        std::cerr << "Nepodařilo se najít složku assets/maps/ s mapami (cr.jpg, evropa.jpg, svet.jpg).\n";
        return 1;
    }

    mistopis::MistopisApp app(api, assets_dir);
    if (!app.init()) {
        return 1;
    }

    app.run();
    return 0;
}
