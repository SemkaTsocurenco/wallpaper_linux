#pragma once
#include <cstring>
#include <gdk-pixbuf/gdk-pixbuf.h>

// GNOME 46 paints its own background behind the windows in Overview.
// Publish one spanned still on scene/layout changes, never a screen capture.
struct Overview {
    const fs::path directory = fs::path(g_get_user_cache_dir()) / "lumen";
    const fs::path saved = home / "original-background.ini";
    GSettings *desktop = g_settings_new("org.gnome.desktop.background");
    static constexpr std::array keys = {"picture-uri", "picture-uri-dark", "picture-options"};
    bool pending = true;

    ~Overview() { g_object_unref(desktop); }
    fs::path image(int n) const { return directory / (n ? "overview-b.jpg" : "overview-a.jpg"); }
    std::string uri(int n) const {
        auto value = g_filename_to_uri(image(n).c_str(), nullptr, nullptr);
        std::string result = value ? value : "";
        g_free(value);
        return result;
    }
    std::string current(const char *key) const {
        auto value = g_settings_get_string(desktop, key);
        std::string result = value;
        g_free(value);
        return result;
    }
    bool ours(const std::string &value) const { return value == uri(0) || value == uri(1); }
    // Keep an on-disk undo record across crashes, and never undo a user change.
    bool remember() {
        if (g_mkdir_with_parents(home.c_str(), 0700) != 0)
            return false;
        auto file = g_key_file_new();
        bool found = g_key_file_load_from_file(file, saved.c_str(), G_KEY_FILE_NONE, nullptr);
        bool inUse = ours(current(keys[0])) || ours(current(keys[1]));
        if (inUse && !found) {
            g_key_file_free(file);
            return false;
        }
        for (auto key : keys) {
            auto value = current(key);
            if ((key != keys[2] && ours(value)) || (key == keys[2] && inUse && value == "spanned"))
                continue;
            auto userValue = g_settings_get_user_value(desktop, key);
            g_key_file_set_boolean(file, "custom", key, userValue != nullptr);
            g_key_file_set_string(file, "values", key, value.c_str());
            if (userValue)
                g_variant_unref(userValue);
        }
        bool ok = g_key_file_save_to_file(file, saved.c_str(), nullptr);
        g_key_file_free(file);
        return ok;
    }
    void restore() {
        auto file = g_key_file_new();
        if (g_key_file_load_from_file(file, saved.c_str(), G_KEY_FILE_NONE, nullptr)) {
            bool inUse = ours(current(keys[0])) || ours(current(keys[1]));
            g_settings_delay(desktop);
            for (auto key : keys) {
                auto value = current(key);
                if (key == keys[2] ? (!inUse || value != "spanned") : !ours(value))
                    continue;
                auto old = g_key_file_get_string(file, "values", key, nullptr);
                if (!old)
                    continue;
                if (g_key_file_get_boolean(file, "custom", key, nullptr))
                    g_settings_set_string(desktop, key, old);
                else
                    g_settings_reset(desktop, key);
                g_free(old);
            }
            g_settings_apply(desktop);
            g_settings_sync();
            if (!ours(current(keys[0])) && !ours(current(keys[1]))) {
                std::error_code ec;
                fs::remove(saved, ec);
                for (int n : {0, 1})
                    fs::remove(image(n), ec);
            }
        }
        g_key_file_free(file);
    }
    void publish(Desktop &x, Engine &engine, const Settings &cfg, float time) {
        if (!pending)
            return;
        if (!cfg.overview) {
            pending = false;
            restore();
            return;
        }
        for (auto &o : x.outputs) {
            auto mode = cfg.get(o.name);
            if ((mode == Video || mode == VideoASCII) && !engine.videoSize.w &&
                engine.video.pipeline)
                return;
        }
        pending = false;
        for (auto key : keys)
            if (!g_settings_is_writable(desktop, key))
                return;
        if (g_mkdir_with_parents(directory.c_str(), 0700) != 0)
            return;
        int w = 0, h = 0;
        for (auto &o : x.outputs) {
            if (o.x < 0 || o.y < 0)
                return;
            w = std::max(w, o.x + o.size.w);
            h = std::max(h, o.y + o.size.h);
        }
        if (!w || !h || int64_t(w) * h > 48000000)
            return;
        auto img = gdk_pixbuf_new(GDK_COLORSPACE_RGB, false, 8, w, h);
        if (!img)
            return;
        gdk_pixbuf_fill(img, 0x081020ff);
        auto settings = cfg;
        settings.widgets = 0;
        glPixelStorei(GL_PACK_ALIGNMENT, 1);
        for (auto &o : x.outputs) {
            Size s = o.size;
            Target target(s, GL_RGBA8);
            Pets pose;
            pose.update(cfg.get(o.name), s, -5000, -5000, 0);
            engine.render(settings, cfg.get(o.name), s, time, -5000, -5000, target.fbo, pose);
            std::vector<unsigned char> data(s.w * s.h * 3);
            glReadPixels(0, 0, s.w, s.h, GL_RGB, GL_UNSIGNED_BYTE, data.data());
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glDeleteFramebuffers(1, &target.fbo);
            glDeleteTextures(1, &target.tex);
            auto first = gdk_pixbuf_get_pixels(img) + o.y * gdk_pixbuf_get_rowstride(img) + o.x * 3;
            for (int y = 0; y < s.h; y++)
                std::memcpy(first + y * gdk_pixbuf_get_rowstride(img),
                            data.data() + (s.h - 1 - y) * s.w * 3, s.w * 3);
        }
        glPixelStorei(GL_PACK_ALIGNMENT, 4);
        int next = current(keys[0]) == uri(0) ? 1 : 0;
        bool written =
            gdk_pixbuf_save(img, image(next).c_str(), "jpeg", nullptr, "quality", "95", nullptr);
        g_object_unref(img);
        if (!written || !remember()) {
            std::cerr << "Cannot save GNOME overview background\n";
            return;
        }
        g_settings_delay(desktop);
        for (auto key : keys)
            g_settings_set_string(desktop, key, key == keys[2] ? "spanned" : uri(next).c_str());
        g_settings_apply(desktop);
        g_settings_sync();
        std::cerr << "Overview updated " << w << "x" << h << '\n';
    }
};
