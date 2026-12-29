#pragma once
#include "cat.hpp"
#include <array>
#include <string_view>

// A sprite is a 32 x 18 character terminal. The last byte is an index in
// Lumen's printable ASCII atlas, the other three are the foreground colour.
struct CatGlyphs {
    static constexpr int width = 32, height = 18;
    static constexpr unsigned fur = 0xffb560, cream = 0xffefbf, eyes = 0x9cfff1, pink = 0xff92aa;
    using Cells = std::array<unsigned char, width * height * 4>;
    Cells cells{};
    bool flipped = false;
    static char flip(char g) {
        constexpr std::string_view pairs = "/\\()[]{}<>`'";
        auto i = pairs.find(g);
        return i == pairs.npos ? g : pairs[i ^ 1];
    }
    void put(int col, int row, std::string_view text, unsigned rgb = fur, bool reflect = true) {
        for (char g : text) {
            int x = flipped ? width - 1 - col : col;
            ++col;
            if (g <= 32 || g > 126 || x < 0 || x >= width || row < 0 || row >= height)
                continue;
            auto at = (row * width + x) * 4;
            cells[at] = rgb >> 16;
            cells[at + 1] = (rgb >> 8) & 255;
            cells[at + 2] = rgb & 255;
            cells[at + 3] = (flipped && reflect ? flip(g) : g) - 32;
        }
    }
    void rows(int x, int y, std::string_view block, unsigned rgb = fur) {
        while (!block.empty()) {
            auto n = block.find('\n');
            put(x, y++, block.substr(0, n), rgb);
            if (n == block.npos)
                break;
            block.remove_prefix(n + 1);
        }
    }
    explicit CatGlyphs(const Kitten &cat) : flipped(cat.dir < 0) {
        using A = Kitten::Action;
        bool nap = cat.action == A::Nap, run = cat.action == A::Run, jump = cat.action == A::Pounce;
        bool bat = cat.action == A::Bat, stretch = cat.action == A::Stretch,
             purr = cat.action == A::Purr;
        float phase = std::sin(cat.stride);
        int y = 4 - (jump ? int(std::round(2 * std::sin(cat.age * 7.66f))) : 0);
        if (nap) {
            rows(4, 8, R"(       _______ /\_____/\
     .'   ' ' /  ' ' '  \
    /    ___ |           |
   (   .'  `-=\    ^    /=
    \  (____   `--(w)--'
     `------'  (___)(___))");
            put(20, 10, "-     -", eyes);
            for (int i = 0; i < 3; i++) {
                int n = (int(cat.clock * 3) + i * 2) % 7;
                put(24 + n / 2, 7 - n, n >= 4 ? "Z" : "z", eyes, false);
            }
            return;
        }
        if (run || jump) {
            if (phase > .35f || jump) {
                rows(1, y + 3, R"( ___       ____
( __`-.__.' ' '
    `--./   /\___   
     __/   /     `--. \
    /   _.'          \ `---.
   (___/              `-(___))");
            } else if (phase < -.35f) {
                rows(2, y + 3, R"(   .-.    ____
   \  `-.' ' '
    `--/  /\___   
      (  (     \   /
       \  `-.  /  /
        (___)(___))");
            } else {
                rows(2, y + 3, R"(  ___       ___
 (___`-.__.' ' '
     `--./  /\___  
        (  (     \  \
        /   )     \  `.
       (___/       (___))");
            }
            put(0, y + 6, "- -", eyes);
        } else if (stretch) {
            rows(3, y + 1, R"(  __    _____
 / /  .'  '  `-.
 \ \ /   /\     `.
  \ /   /  `-.
   (   /      `-.
    | |          \
   /  |           `----.
  (___)          (______))");
        } else {
            if (std::sin(cat.clock * 3) > .1f)
                rows(4, y + 3, R"(  __
 / /
 \ \
  \ `-.
   `--)");
            else
                rows(3, y + 3, R"( __
 \ \
  \ \
   \ `-.
    `--)");
            rows(9, y + 4, R"(    ___
  .'   `---<@>/
 /  /\ /  .  /
:  (  '  /| |
 \__\_  / | |
  (___)(__)__))");
            if (bat) {
                if (cat.age < .12f || cat.age > .41f)
                    rows(21, y + 6, R"(  _
 / )
(_/)",
                         cream);
                else
                    rows(21, y + 5, R"(     ___
 ___/ o )
(____.-')",
                         cream);
            }
        }
        int headY = y + (stretch ? 2 : 0);
        // Keep the face clear where the arched back overlaps the head.
        for (int row = 0; row < 5; row++)
            for (int col = 17; col < 26; col++)
                cells[4 * ((headY + row) * width + (flipped ? width - 1 - col : col)) + 3] = 0;
        rows(15, headY, R"(  /\_____/\
 /  ' ' '  \
|           |
=\    ^    /=
  `--(w)--')",
             cream);
        put(19, headY + 1, "' ' '", fur);
        bool blink = purr || stretch || std::fmod(cat.clock, 4.7f) > 4.55f;
        int look = cat.tracking && !blink
                       ? int(std::clamp(((cat.mx - cat.x) * cat.dir - 45) / 65.f, -1.f, 1.f))
                       : 0;
        put(18 + look, headY + 2,
            blink ? (purr ? "^     ^" : "-     -") : (jump ? "O     O" : "o     o"), eyes);
        put(21, headY + 3, "^", pink);
        put(21, headY + 4, "w", pink);
        if (!stretch)
            put(20, y + 5, "<@>", eyes);
        if (purr)
            put(26, y - 1, "<3", pink, false);
        else if (bat)
            put(28, y + 4, "*", cream);
        else if (jump)
            put(26, y - 1, "!", cream);
    }
};

struct CatTexture {
    GLuint tex = 0;
    CatGlyphs::Cells previous{};
    void draw(const Kitten &cat) {
        CatGlyphs frame(cat);
        if (!tex)
            tex = texture({CatGlyphs::width, CatGlyphs::height}, GL_RGBA8);
        glBindTexture(GL_TEXTURE_2D, tex);
        if (frame.cells == previous)
            return;
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, CatGlyphs::width, CatGlyphs::height, GL_RGBA,
                        GL_UNSIGNED_BYTE, frame.cells.data());
        previous = frame.cells;
    }
};
