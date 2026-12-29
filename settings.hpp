#pragma once
#include <gio/gio.h>
#include <filesystem>
#include <map>
#include <sstream>
#include <cmath>

namespace fs = std::filesystem;
constexpr int columns = 80, rows = 24;
using Drawing = std::array<unsigned char, columns * rows>;
const fs::path home = g_getenv("LUMEN_CONFIG") ? fs::path(g_getenv("LUMEN_CONFIG"))
                                               : fs::path(g_get_user_config_dir()) / "lumen";
const fs::path options = home / "settings.ini";
const fs::path artwork = home / "art.txt";

enum Scene {
    Wave,
    Rain,
    Orbit,
    Landscape,
    Art,
    Video,
    VideoASCII,
    Script,
    Custom,
    Fjord,
    Neon,
    Singularity,
    Metropolis,
    Blossom,
    Saturn,
    Cat,
    Dog
};
constexpr std::array modes{"wave",        "rain",    "orbit",  "landscape", "art",  "video",
                           "ascii-video", "lua",     "glsl",   "fjord",     "neon", "singularity",
                           "metropolis",  "blossom", "saturn", "cat", "dog"};

struct Settings {
    Scene scene = Wave;
    std::map<std::string, Scene> displays;
    int fps = 30, palette = 0, animation = 4;
    float speed = 1.f;
    int widgets = 1, symbols = 24;
    bool cursor = true, system = true, audio = false, pause = false, autoPause = true,
         overview = true, overlay = false;
    std::string video, lua, glsl;
    std::vector<Drawing> frames;
    Scene get(const std::string &display) const {
        auto it = displays.find(display);
        return it == displays.end() ? scene : it->second;
    }
    Settings() {
        GKeyFile *file = g_key_file_new();
        g_key_file_load_from_file(file, options.c_str(), G_KEY_FILE_NONE, nullptr);
        auto str = [&](const char *key, const char *group = "main") {
            char *v = g_key_file_get_string(file, group, key, nullptr);
            std::string result = v ? v : "";
            g_free(v);
            return result;
        };
        auto number = [&](const char *key, int value, int low, int high) {
            if (!g_key_file_has_key(file, "main", key, nullptr))
                return value;
            return std::clamp(g_key_file_get_integer(file, "main", key, nullptr), low, high);
        };
        auto mode = [](std::string value) {
            auto pos = std::find(modes.begin(), modes.end(), value);
            return pos == modes.end() ? Wave : Scene(pos - modes.begin());
        };
        scene = mode(str("scene"));
        fps = number("fps", 30, 1, 60);
        widgets = number("widgets", 1, 0, 2);
        symbols = number("symbols", 24, 0, 100);
        palette = number("palette", 0, 0, 3);
        animation = number("animation", 4, 1, 15);
        speed = number("speed", 100, 10, 300) / 100.f;
        cursor = number("cursor", 1, 0, 1);
        system = number("system", 1, 0, 1);
        pause = number("pause", 0, 0, 1);
        autoPause = number("autopause", 1, 0, 1);
        overview = number("overview", 1, 0, 1);
        overlay = number("overlay", 0, 0, 1);
        audio = number("audio", 0, 0, 1);
        video = str("video");
        lua = str("lua");
        glsl = str("glsl");
        auto keys = g_key_file_get_keys(file, "displays", nullptr, nullptr);
        for (int i = 0; keys && keys[i]; ++i)
            displays[keys[i]] = mode(str(keys[i], "displays"));
        g_strfreev(keys);
        g_key_file_free(file);
        std::ifstream input(artwork);
        std::string line;
        frames.emplace_back();
        int y = 0;
        while (std::getline(input, line)) {
            if (line == "\f") {
                if (frames.size() >= 64)
                    break;
                frames.emplace_back();
                y = 0;
            } else if (y < rows) {
                for (int x = 0; x < std::min(columns, int(line.size())); ++x)
                    if (line[x] > 32 && line[x] <= 126)
                        frames.back()[y * columns + x] = line[x] - 32;
                ++y;
            }
        }
        if (!fs::exists(artwork)) {
            constexpr std::string_view welcome = "*   L U M E N   *";
            for (unsigned i = 0; i < welcome.size(); ++i)
                frames.front()[11 * columns + 32 + i] = welcome[i] - 32;
        }
    }
};

float memoryLoad() {
    std::ifstream info("/proc/meminfo");
    std::string line, key;
    float total = 0, value;
    while (std::getline(info, line)) {
        std::istringstream row(line);
        row >> key >> value;
        if (key == "MemTotal:")
            total = value;
        if (key == "MemAvailable:" && total > 0)
            return 1.f - value / total;
    }
    return 0;
}
