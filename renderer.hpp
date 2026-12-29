#pragma once
#include "effects.hpp"
#include "media.hpp"
#include "clock.hpp"
#include "themes.hpp"
#include "cat_paint.hpp"

struct Pass {
    GLuint id = 0;
    GLint size, mouse, time, cpu, ram, audio, mode, palette, overlay, crop, widgets, asciiMix,
        petCenter;
    void load(std::string code) {
        auto fs = shader(GL_FRAGMENT_SHADER, "#version 330 core\n" + code);
        auto vs = shader(GL_VERTEX_SHADER, vertex);
        auto program = glCreateProgram();
        glAttachShader(program, vs);
        glAttachShader(program, fs);
        glLinkProgram(program);
        glDeleteShader(vs);
        glDeleteShader(fs);
        int ok;
        glGetProgramiv(program, GL_LINK_STATUS, &ok);
        if (!ok) {
            glDeleteProgram(program);
            throw std::runtime_error("Shader link failed");
        }
        if (id)
            glDeleteProgram(id);
        id = program;
        glUseProgram(id);
        auto loc = [&](const char *name) { return glGetUniformLocation(id, name); };
        size = loc("size");
        petCenter = loc("petCenter");
        glUniform1i(loc("petTex"), 5);
        mouse = loc("mouse");
        time = loc("time");
        cpu = loc("cpu");
        ram = loc("ram");
        audio = loc("audio");
        mode = loc("mode");
        palette = loc("palette");
        overlay = loc("overlay");
        crop = loc("crop");
        widgets = loc("widgets");
        asciiMix = loc("asciiMix");
        glUniform1i(loc("clockFace"), 4);
        glUniform1i(loc("atlas"), 0);
        glUniform1i(loc("grid"), 1);
        glUniform1i(loc("drawing"), 2);
        glUniform1i(loc("movie"), 3);
    }
};

struct Engine {
    Pass field, compose, themes;
    ClockFace face;
    CatTexture catGlyphs;
    GLuint atlas, art, scriptArt, movie;
    Target grid{{1, 1}, GL_R8UI};
    Size capacity{1, 1}, videoSize{};
    Stream video, sound;
    ScriptLayer script;
    float cpu = 0, ram = 0, audio = 0;
    int lastFrame = -1;
    std::string videoPath, luaPath, shaderCode;
    Engine() {
        GLuint vao;
        glGenVertexArrays(1, &vao);
        glBindVertexArray(vao);
        glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
        std::string ascii;
        for (int ch = 32; ch <= 126; ++ch)
            ascii += char(ch);
        atlas = makeAtlas(ascii);
        art = texture({columns, rows}, GL_R8UI);
        scriptArt = texture({columns, rows}, GL_R8UI);
        unsigned char blank[] = {0, 0, 0, 255};
        movie = texture({1, 1}, GL_RGBA8, blank);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        compose.load(compositeShader);
    }
    void configure(const Settings &cfg, const std::vector<Scene> &scenes, bool force = false) {
        auto has = [&](Scene s) {
            return std::find(scenes.begin(), scenes.end(), s) != scenes.end();
        };
        lastFrame = -1;
        std::string path = has(Video) || has(VideoASCII) ? cfg.video : "";
        if (path != videoPath || force) {
            video.close();
            videoPath = path;
            videoSize = {};
            if (!path.empty())
                video.video(path);
        }
        if (cfg.audio && !sound.pipeline)
            sound.audio();
        if (!cfg.audio) {
            sound.close();
            audio = 0;
        }
        path = has(Script) ? cfg.lua : "";
        if (path != luaPath || force) {
            luaPath = path;
            script.open(path);
        }
        const std::string fallback = "float customField(vec2 p,float t,float c,float r,float "
                                     "a){return 0.5+0.5*cos(30.0*length(p)-t); }\n";
        std::string code = fallback;
        if (has(Custom) && fs::is_regular_file(cfg.glsl) && fs::file_size(cfg.glsl) < 131072) {
            std::ifstream input(cfg.glsl);
            code = std::string(std::istreambuf_iterator<char>(input), {}) + "\n";
        }
        if (code != shaderCode) {
            try {
                field.load(code + fieldShader);
                shaderCode = code;
            } catch (const std::exception &e) {
                std::cerr << e.what() << '\n';
                if (!field.id)
                    field.load(fallback + fieldShader);
            }
        }
    }
    void frame(const Settings &cfg, float time, bool needScript, bool needVideo) {
        video.active(needVideo);
        sound.active(cfg.audio && !cfg.pause);
        audio = sound.volume(audio);
        glActiveTexture(GL_TEXTURE3);
        video.update(movie, videoSize);
        auto upload = [](GLuint tex, const Drawing &pixels) {
            glBindTexture(GL_TEXTURE_2D, tex);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, columns, rows, GL_RED_INTEGER, GL_UNSIGNED_BYTE,
                            pixels.data());
        };
        int index = int(time * cfg.animation) % cfg.frames.size();
        if (lastFrame != index) {
            upload(art, cfg.frames[index]);
            lastFrame = index;
        }
        if (needScript)
            upload(scriptArt, script.draw(time, cfg.system ? cpu : 0, cfg.system ? ram : 0, audio));
    }
    void render(const Settings &cfg, Scene mode, Size s, float t, float mx, float my,
                GLuint output = 0, const Kitten *kitty = nullptr) {
        if (mode >= Fjord) {
            if (!themes.id)
                themes.load(themesShader);
            if (mode == Cat && kitty) {
                glActiveTexture(GL_TEXTURE5);
                catGlyphs.draw(*kitty);
            }
            glActiveTexture(GL_TEXTURE4);
            face.update(cfg.widgets, cpu, ram);
            glBindTexture(GL_TEXTURE_2D, face.tex);
            glActiveTexture(GL_TEXTURE0);
        }
        auto c = cells(s);
        if (c.w > capacity.w || c.h > capacity.h) {
            capacity = {std::max(c.w, capacity.w), std::max(c.h, capacity.h)};
            glBindTexture(GL_TEXTURE_2D, grid.tex);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_R8UI, capacity.w, capacity.h, 0, GL_RED_INTEGER,
                         GL_UNSIGNED_BYTE, nullptr);
        }
        float ratio = videoSize.w ? float(s.w) * videoSize.h / (s.h * float(videoSize.w)) : 1.f;
        auto bind = [](int unit, GLuint tex) {
            glActiveTexture(GL_TEXTURE0 + unit);
            glBindTexture(GL_TEXTURE_2D, tex);
        };
        bind(0, atlas);
        bind(1, 0);
        bind(2, mode == Script ? scriptArt : art);
        bind(3, movie);
        auto run = [&](Pass &p, GLuint dst, Size view) {
            glBindFramebuffer(GL_FRAMEBUFFER, dst);
            glViewport(0, 0, view.w, view.h);
            glUseProgram(p.id);
            glUniform2f(p.size, s.w, s.h);
            if (kitty)
                glUniform2f(p.petCenter, kitty->x, kitty->y);
            glUniform1f(p.time, t);
            glUniform2f(p.mouse, mx, my);
            glUniform1f(p.cpu, cfg.system ? cpu : 0);
            glUniform1f(p.ram, cfg.system ? ram : 0);
            glUniform1f(p.audio, audio);
            glUniform1i(p.mode, mode);
            glUniform1i(p.widgets, cfg.widgets);
            float density = cfg.symbols / 100.f;
            glUniform1f(p.asciiMix, mode == Singularity ? std::pow(density, .27f) : density);
            glUniform1i(p.palette, cfg.palette);
            glUniform1i(p.overlay, cfg.overlay);
            glUniform2f(p.crop, std::min(1.f, ratio), std::min(1.f, 1.f / ratio));
            glDrawArrays(GL_TRIANGLES, 0, 3);
        };
        if (mode >= Fjord) {
            run(themes, output, s);
            return;
        }
        run(field, grid.fbo, c);
        bind(1, grid.tex);
        run(compose, output, s);
    }
};
