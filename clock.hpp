#pragma once
#include <cairo/cairo.h>
#include <ctime>
#include <cstdio>

struct ClockFace {
    static constexpr int width = 630, height = 300;
    GLuint tex = 0;
    int64_t stamp = -1;
    void update(int widgets, float cpu, float ram) {
        if (!widgets)
            return;
        auto now = std::time(nullptr);
        auto key = (now / (widgets == 1 ? 60 : 1)) * 3 + widgets;
        if (stamp == key)
            return;
        stamp = key;
        if (!tex) {
            tex = texture({width, height}, GL_RGBA8);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        }
        auto img = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
        auto ctx = cairo_create(img);
        auto text = [&](const char *str, int size, int x, int y, bool mono = false) {
            cairo_select_font_face(ctx, mono ? "DejaVu Sans Mono" : "Lato Light",
                                   CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
            cairo_set_font_size(ctx, size);
            cairo_text_extents_t ext;
            cairo_text_extents(ctx, str, &ext);
            for (int shadow = 1; shadow >= 0; --shadow) {
                if (shadow)
                    cairo_set_source_rgba(ctx, 0, 0, 0, .39);
                else
                    cairo_set_source_rgba(ctx, 1, 1, 1, .97);
                cairo_move_to(ctx, x - ext.width / 2 - ext.x_bearing, y + shadow * 2);
                cairo_show_text(ctx, str);
            }
        };
        std::tm local{};
        localtime_r(&now, &local);
        char buf[128];
        std::strftime(buf, sizeof(buf), "%H:%M", &local);
        text(buf, 146, 315, 144);
        const char *days[] = {"ВС", "ПН", "ВТ", "СР", "ЧТ", "ПТ", "СБ"};
        std::snprintf(buf, sizeof(buf), "%s  /  %02d . %02d . %04d", days[local.tm_wday],
                      local.tm_mday, local.tm_mon + 1, local.tm_year + 1900);
        text(buf, 24, 315, 194, true);
        if (widgets == 2) {
            std::snprintf(buf, sizeof(buf), "CPU %2d%%    ·    RAM %2d%%",
                          int(std::round(cpu * 100)), int(std::round(ram * 100)));
            text(buf, 21, 315, 243, true);
        }
        cairo_destroy(ctx);
        cairo_surface_flush(img);
        glBindTexture(GL_TEXTURE_2D, tex);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE,
                        cairo_image_surface_get_data(img));
        cairo_surface_destroy(img);
    }
};
