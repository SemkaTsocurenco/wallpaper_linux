#include "graphics.hpp"

struct Program {
    GLuint id;
    GLint size, mouse, time, cpu;
    explicit Program(std::string mode) : id(glCreateProgram()) {
        auto vs = shader(GL_VERTEX_SHADER, vertex);
        auto fs = shader(GL_FRAGMENT_SHADER, "#version 330 core\n" + mode + "\n" + fragment);
        glAttachShader(id, vs);
        glAttachShader(id, fs);
        glLinkProgram(id);
        glDeleteShader(vs);
        glDeleteShader(fs);
        int ok;
        glGetProgramiv(id, GL_LINK_STATUS, &ok);
        if (!ok)
            throw std::runtime_error("Shader link failed");
        glUseProgram(id);
        size = glGetUniformLocation(id, "size");
        mouse = glGetUniformLocation(id, "mouse");
        time = glGetUniformLocation(id, "time");
        cpu = glGetUniformLocation(id, "cpu");
        glUniform2f(glGetUniformLocation(id, "tile"), cw, ch);
        glUniform1i(glGetUniformLocation(id, "atlas"), 0);
        glUniform1i(glGetUniformLocation(id, "grid"), 1);
    }
};

struct Frame {
    float seconds, load, x, y;
};

struct Renderer {
    Program direct{""}, generate{"#define MAKE_GRID"}, compose{"#define READ_GRID"};
    GLuint atlas = makeAtlas();
    Target grid{{192, 107}, GL_R8UI}; // reusable for landscape and portrait

    void render(Size s, GLuint output, bool twoPass, Frame f) {
        auto draw = [&](Program &p, GLuint dst, Size view) {
            glBindFramebuffer(GL_FRAMEBUFFER, dst);
            glViewport(0, 0, view.w, view.h);
            glUseProgram(p.id);
            glUniform2f(p.size, s.w, s.h);
            glUniform2f(p.mouse, f.x, f.y);
            glUniform1f(p.time, f.seconds);
            glUniform1f(p.cpu, f.load);
            glDrawArrays(GL_TRIANGLES, 0, 3);
        };
        if (twoPass) {
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, 0);
            draw(generate, grid.fbo, cells(s));
            glBindTexture(GL_TEXTURE_2D, grid.tex);
        }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, atlas);
        draw(twoPass ? compose : direct, output, s);
    }
};

void benchmark(Renderer &r) {
    constexpr Size landscape{1920, 1080}, portrait{1080, 1920};
    Target left(portrait, GL_RGBA8), main(landscape, GL_RGBA8), right(landscape, GL_RGBA8);
    auto renderAll = [&](bool twoPass, int i) {
        Frame f{i / 30.f, 0.25f, 540, 440};
        r.render(portrait, left.fbo, twoPass, f);
        r.render(landscape, main.fbo, twoPass, f);
        r.render(landscape, right.fbo, twoPass, f);
    };
    constexpr int samples = 240;
    std::array<GLuint, 2 * samples> queries;
    glGenQueries(queries.size(), queries.data());
    for (int i = 0; i < 40; ++i) {
        renderAll(false, i);
        renderAll(true, i);
    }
    glFinish();
    for (int i = 0; i < samples; i++) {
        for (int j : {0, 1}) {
            int mode = j ^ (i & 1);
            glBeginQuery(GL_TIME_ELAPSED, queries[2 * i + mode]);
            renderAll(mode, i);
            glEndQuery(GL_TIME_ELAPSED);
        }
    }
    for (int mode : {0, 1}) {
        std::vector<double> ms;
        for (int i = 0; i < samples; ++i) {
            GLuint64 ns;
            glGetQueryObjectui64v(queries[2 * i + mode], GL_QUERY_RESULT, &ns);
            ms.push_back(ns / 1e6);
        }
        std::sort(ms.begin(), ms.end());
        std::cout << (mode ? "grid  " : "direct") << " GPU ms (3 outputs): median "
                  << ms[samples / 2] << ", p95 " << ms[samples * 95 / 100 - 1] << '\n';
    }
    glDeleteQueries(queries.size(), queries.data());

    // Verify that both algorithms draw the same frame outside the timed section.
    for (Size s : {landscape, portrait}) {
        auto read = [&](bool mode) {
            r.render(s, s.w == 1920 ? main.fbo : left.fbo, mode, {2.f, .25f, 540, 440});
            std::vector<Uint32> pixels(s.w * s.h);
            glReadPixels(0, 0, s.w, s.h, GL_RGBA, GL_UNSIGNED_BYTE, pixels.data());
            return pixels;
        };
        auto a = read(false), b = read(true);
        if (std::all_of(a.begin(), a.end(), [&](auto v) { return v == a.front(); }))
            throw std::runtime_error("Flat output");
        int diff = 0;
        for (size_t i = 0; i < a.size(); ++i)
            diff += a[i] != b[i];
        std::cout << s.w << "x" << s.h << " different pixels: " << diff << '\n';
        if (diff > int(a.size() / 1000))
            throw std::runtime_error("Output mismatch > 0.1%");
    }
}

#include "cpu.hpp"
void preview(Renderer &r, SDL_Window *window) {
    using namespace std::chrono;
    SDL_GL_SetSwapInterval(0);
    auto start = Clock::now(), nextSample = start;
    float load = 0;
    while (true) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE))
                return;
        }
        if (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED) {
            SDL_WaitEventTimeout(nullptr, 500);
            continue;
        }
        auto now = Clock::now();
        if (now >= nextSample) {
            load = sampleCpu();
            nextSample = now + 1s;
        }
        int x, y;
        SDL_GetMouseState(&x, &y);
        if (!SDL_GetMouseFocus())
            x = -2000;
        r.render({previewW, previewH}, 0, true,
                 {duration<float>(now - start).count(), load, float(x), float(previewH - y)});
        SDL_GL_SwapWindow(window);
        std::this_thread::sleep_until(now + 33333us);
    }
}

void snapshot(Renderer &r) {
    constexpr Size s{previewW, previewH};
    Target image(s, GL_RGBA8);
    r.render(s, image.fbo, true, {3.5f, .25f, 630, 290});
    std::vector<unsigned char> pixels(s.w * s.h * 3);
    glReadPixels(0, 0, s.w, s.h, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
    std::cout << "P6\n" << s.w << " " << s.h << "\n255\n";
    for (int y = s.h - 1; y >= 0; --y)
        std::cout.write(reinterpret_cast<char *>(pixels.data() + y * s.w * 3), s.w * 3);
}

int main(int argc, char **argv) try {
    bool demo = argc == 2 && std::string_view(argv[1]) == "--preview";
    bool still = argc == 2 && std::string_view(argv[1]) == "--snapshot";
    if (argc != 1 && !demo && !still) {
        std::cerr << "Usage: ascii-probe [--preview | --snapshot]\n";
        return 2;
    }
    if (SDL_Init(SDL_INIT_VIDEO))
        throw std::runtime_error(SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto window =
        SDL_CreateWindow("ASCII / preview", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                         previewW, previewH, SDL_WINDOW_OPENGL | (demo ? 0 : SDL_WINDOW_HIDDEN));
    if (!window)
        throw std::runtime_error(SDL_GetError());
    auto context = SDL_GL_CreateContext(window);
    if (!context)
        throw std::runtime_error(SDL_GetError());
    std::cerr << glGetString(GL_RENDERER) << " / " << glGetString(GL_VERSION) << '\n';
    GLuint vao;
    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);
    glDisable(GL_DITHER);
    Renderer renderer;
    if (demo)
        preview(renderer, window);
    else if (still)
        snapshot(renderer);
    else
        benchmark(renderer);
    auto error = glGetError();
    if (error != GL_NO_ERROR)
        throw std::runtime_error("GL error " + std::to_string(error));
    SDL_GL_DeleteContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    SDL_Quit();
    return 1;
}
