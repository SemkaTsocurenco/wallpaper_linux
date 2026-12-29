#pragma once
#define GL_GLEXT_PROTOTYPES
#include <SDL.h>
#include <SDL_opengl.h>
#include <ft2build.h>
#include FT_FREETYPE_H
#include <algorithm>
#include <array>
#include <chrono>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <thread>
#include <vector>
#include "scene.hpp"
#include <string>

constexpr int cw = 10, ch = 18;
constexpr int previewW = 960, previewH = 540;
constexpr std::string_view ramp = " .:-=+*ox%#@";
using Clock = std::chrono::steady_clock;

struct Size {
    int w, h;
};
constexpr Size cells(Size s) { return {(s.w + cw - 1) / cw, (s.h + ch - 1) / ch}; }

GLuint shader(GLenum type, const std::string &code) {
    GLuint id = glCreateShader(type);
    const char *text = code.c_str();
    glShaderSource(id, 1, &text, nullptr);
    glCompileShader(id);
    int ok;
    glGetShaderiv(id, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[4096];
        glGetShaderInfoLog(id, sizeof log, nullptr, log);
        glDeleteShader(id);
        throw std::runtime_error(log);
    }
    return id;
}

GLuint texture(Size s, GLenum format, const unsigned char *pixels = nullptr) {
    GLuint id;
    glGenTextures(1, &id);
    glBindTexture(GL_TEXTURE_2D, id);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    glTexImage2D(GL_TEXTURE_2D, 0, format, s.w, s.h, 0,
                 format == GL_R8UI ? GL_RED_INTEGER : (format == GL_R8 ? GL_RED : GL_RGBA),
                 GL_UNSIGNED_BYTE, pixels);
    return id;
}

GLuint makeAtlas(std::string_view glyphs = ramp) {
    FT_Library lib;
    FT_Face face;
    if (FT_Init_FreeType(&lib) ||
        FT_New_Face(lib, "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf", 0, &face) ||
        FT_Set_Pixel_Sizes(face, 0, 16))
        throw std::runtime_error("Missing DejaVu Sans Mono or FreeType error");
    int width = cw * glyphs.size();
    std::vector<unsigned char> data(width * ch);
    int start = 0;
    for (char c : glyphs) {
        if (FT_Load_Char(face, c, FT_LOAD_RENDER))
            throw std::runtime_error("Glyph error");
        auto g = face->glyph;
        auto &b = g->bitmap;
        for (int row = 0; row < int(b.rows); ++row)
            for (int col = 0; col < int(b.width); ++col) {
                int x = g->bitmap_left + col, y = 3 + g->bitmap_top - row;
                if (x >= 0 && x < cw && y >= 0 && y < ch)
                    data[y * width + start + x] = b.buffer[row * b.pitch + col];
            }
        start += cw;
    }
    FT_Done_Face(face);
    FT_Done_FreeType(lib);
    return texture({width, ch}, GL_R8, data.data());
}

struct Target {
    GLuint fbo, tex;
    explicit Target(Size s, GLenum format) : tex(texture(s, format)) {
        glGenFramebuffers(1, &fbo);
        glBindFramebuffer(GL_FRAMEBUFFER, fbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            throw std::runtime_error("Incomplete framebuffer");
    }
};
