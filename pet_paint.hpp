#pragma once
#include <array>
#include <string_view>

// A coloured ASCII mosaic. Keep a solid base under the glyphs so even a
// two-pixel cell in the preview has the same silhouette as on the desktop.
struct PetGlyphs {
    static constexpr int width = 44, height = 36;
    using Cells = std::array<unsigned char, width * height * 4>;
    Cells cells{};
    bool flipped;

    unsigned (*color)(char);
    PetGlyphs(bool mirror, unsigned (*palette)(char)) : flipped(mirror), color(palette) {}

    void paint(int x, int y, std::string_view art) {
        int col = x;
        for (char g : art) {
            if (g == '\n') {
                col = x;
                y++;
                continue;
            }
            int i = flipped ? width - 1 - col : col;
            ++col;
            if (g == ' ' || i < 0 || i >= width || y < 0 || y >= height)
                continue;
            unsigned rgb = color(g);
            int at = (y * width + i) * 4;
            cells[at] = rgb >> 16;
            cells[at + 1] = (rgb >> 8) & 255;
            cells[at + 2] = rgb & 255;
            cells[at + 3] = g - 32;
        }
    }
};

struct PetTexture {
    GLuint tex = 0;
    PetGlyphs::Cells previous{};
    void draw(const PetGlyphs &frame) {
        if (!tex)
            tex = texture({PetGlyphs::width, PetGlyphs::height}, GL_RGBA8);
        glBindTexture(GL_TEXTURE_2D, tex);
        if (frame.cells == previous)
            return;
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, PetGlyphs::width, PetGlyphs::height, GL_RGBA,
                        GL_UNSIGNED_BYTE, frame.cells.data());
        previous = frame.cells;
    }
};
