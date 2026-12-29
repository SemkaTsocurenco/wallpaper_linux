#include "graphics.hpp"
#include "cpu.hpp"
#include "settings.hpp"
#include "renderer.hpp"
#include <GL/glx.h>
#include <X11/Xatom.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/shape.h>
#include <csignal>
#include <unistd.h>
#include <poll.h>

using namespace std::chrono_literals;
volatile sig_atomic_t quit = 0, reload = 0;
struct ScreenArea {
    std::string name;
    int x, y;
    Size size;
    Window window = 0;
    Kitten kitty{};
    bool covered = false, dirty = true;
};

struct Session {
    GDBusProxy *proxy = nullptr;
    Session() {
        auto bus = g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, nullptr);
        if (!bus)
            return;
        auto get = [&](const char *path, const char *iface) {
            return g_dbus_proxy_new_sync(bus, G_DBUS_PROXY_FLAGS_NONE, nullptr,
                                         "org.freedesktop.login1", path, iface, nullptr, nullptr);
        };
        auto user = get("/org/freedesktop/login1/user/self", "org.freedesktop.login1.User");
        if (user) {
            auto display = g_dbus_proxy_get_cached_property(user, "Display");
            if (display) {
                const char *id, *path;
                g_variant_get(display, "(&s&o)", &id, &path);
                if (*id)
                    proxy = get(path, "org.freedesktop.login1.Session");
                g_variant_unref(display);
            }
            g_object_unref(user);
        }
        g_object_unref(bus);
        if (!proxy)
            std::cerr << "No logind session\n";
    }
    bool locked() {
        if (!proxy)
            return false;
        auto flag = [&](const char *key, bool fallback) {
            auto prop = g_dbus_proxy_get_cached_property(proxy, key);
            if (!prop)
                return fallback;
            bool v = g_variant_get_boolean(prop);
            g_variant_unref(prop);
            return v;
        };
        return flag("LockedHint", false) || !flag("Active", true);
    }
    ~Session() {
        if (proxy)
            g_object_unref(proxy);
    }
};

struct Desktop {
    Display *d = XOpenDisplay(nullptr);
    Window root;
    XVisualInfo *vi;
    GLXContext context;
    Colormap colors;
    std::map<std::string, Atom> atoms;
    int rr = 0;
    std::vector<ScreenArea> outputs;
    Atom atom(const std::string &name) {
        auto &a = atoms[name];
        if (!a)
            a = XInternAtom(d, name.c_str(), False);
        return a;
    }
    std::vector<unsigned long> read(Window w, const std::string &key, Atom type) {
        Atom actual;
        int bits;
        unsigned long count, rest;
        unsigned char *buf = nullptr;
        std::vector<unsigned long> values;
        if (XGetWindowProperty(d, w, atom(key), 0, 8192, False, type, &actual, &bits, &count, &rest,
                               &buf) == Success &&
            buf && bits == 32 && type == actual)
            values.assign((unsigned long *)buf, (unsigned long *)buf + count);
        if (buf)
            XFree(buf);
        return values;
    }
    Desktop() {
        if (!d)
            throw std::runtime_error("Need an active X11 session");
        if (auto t = g_getenv("XDG_SESSION_TYPE"); t && std::string_view(t) == "wayland")
            throw std::runtime_error("Select Ubuntu on Xorg");
        XSetErrorHandler([](Display *, XErrorEvent *e) {
            if (e->error_code != BadWindow)
                std::cerr << "X11 error " << int(e->error_code) << " request "
                          << int(e->request_code) << '\n';
            return 0;
        });
        root = DefaultRootWindow(d);
        int error;
        if (!XRRQueryExtension(d, &rr, &error))
            throw std::runtime_error("RandR unavailable");
        XRRSelectInput(
            d, root, RRScreenChangeNotifyMask | RRCrtcChangeNotifyMask | RROutputChangeNotifyMask);
        XSelectInput(d, root, PropertyChangeMask | SubstructureNotifyMask);
        int attrs[] = {GLX_RGBA, GLX_RED_SIZE,     8,   GLX_GREEN_SIZE, 8, GLX_BLUE_SIZE,
                       8,        GLX_DOUBLEBUFFER, None};
        vi = glXChooseVisual(d, DefaultScreen(d), attrs);
        if (!vi)
            throw std::runtime_error("GLX visual unavailable");
        colors = XCreateColormap(d, root, vi->visual, AllocNone);
        context = glXCreateContext(d, vi, nullptr, True);
        if (!context)
            throw std::runtime_error("GLX unavailable");
        rebuild();
        if (outputs.empty())
            throw std::runtime_error("No monitors");
        auto selection = atom("_LUMEN_WALLPAPER_S0");
        if (XGetSelectionOwner(d, selection))
            throw std::runtime_error("Lumen is already running");
        XSetSelectionOwner(d, selection, outputs.front().window, CurrentTime);
        std::cerr << "OpenGL " << glGetString(GL_RENDERER) << '\n';
    }
    ~Desktop() {
        glXMakeCurrent(d, None, nullptr);
        glXDestroyContext(d, context);
        XFree(vi);
        XCloseDisplay(d);
    }
    void current(ScreenArea &o) {
        if (!glXMakeCurrent(d, o.window, context))
            throw std::runtime_error("Cannot activate GLX");
    }
    void rebuild() {
        int n = 0;
        auto monitors = XRRGetMonitors(d, root, True, &n);
        if (!monitors || n <= 0)
            return;
        auto previous = std::move(outputs);
        outputs.clear();
        for (int i = 0; i < n; ++i) {
            auto &m = monitors[i];
            auto name = XGetAtomName(d, m.name);
            ScreenArea o{name ? name : "X11", m.x, m.y, {m.width, m.height}};
            if (name)
                XFree(name);
            XSetWindowAttributes a{};
            a.colormap = colors;
            a.event_mask = StructureNotifyMask | ExposureMask;
            o.window = XCreateWindow(d, root, o.x, o.y, m.width, m.height, 0, vi->depth,
                                     InputOutput, vi->visual,
                                     CWBackPixel | CWBorderPixel | CWColormap | CWEventMask, &a);
            auto prop = [&](const char *key, Atom type,
                            std::initializer_list<unsigned long> values) {
                XChangeProperty(d, o.window, atom(key), type, 32, PropModeReplace,
                                reinterpret_cast<const unsigned char *>(values.begin()),
                                values.size());
            };
            // BELOW is a separate layer in Mutter, higher than the desktop.
            prop("_NET_WM_WINDOW_TYPE", XA_ATOM, {atom("_NET_WM_WINDOW_TYPE_DESKTOP")});
            prop("_NET_WM_STATE", XA_ATOM,
                 {atom("_NET_WM_STATE_SKIP_TASKBAR"), atom("_NET_WM_STATE_SKIP_PAGER")});
            prop("_NET_WM_DESKTOP", XA_CARDINAL, {0xffffffff});
            prop("_NET_WM_USER_TIME", XA_CARDINAL, {0});
            prop("_NET_WM_PID", XA_CARDINAL, {static_cast<unsigned long>(getpid())});
            XWMHints hints{};
            hints.flags = InputHint;
            hints.input = False;
            XSetWMHints(d, o.window, &hints);
            XSizeHints pos{};
            pos.flags = PPosition | PSize;
            pos.x = o.x;
            pos.y = o.y;
            pos.width = m.width;
            pos.height = m.height;
            XSetWMNormalHints(d, o.window, &pos);
            XStoreName(d, o.window, ("Lumen • " + o.name).c_str());
            auto region = XFixesCreateRegion(d, nullptr, 0);
            XFixesSetWindowShapeRegion(d, o.window, ShapeInput, 0, 0, region);
            XFixesDestroyRegion(d, region);
            XMapWindow(d, o.window);
            current(o);
            using Swap = void (*)(Display *, GLXDrawable, int);
            if (auto swap = reinterpret_cast<Swap>(
                    glXGetProcAddress((const GLubyte *)"glXSwapIntervalEXT"));
                swap &&
                strstr(glXQueryExtensionsString(d, DefaultScreen(d)), "GLX_EXT_swap_control"))
                swap(d, o.window, 0);
            outputs.push_back(o);
            std::cerr << o.name << " " << m.width << "x" << m.height << "+" << o.x << "+" << o.y
                      << '\n';
        }
        XRRFreeMonitors(monitors);
        if (!previous.empty())
            XSetSelectionOwner(d, atom("_LUMEN_WALLPAPER_S0"), outputs.front().window, CurrentTime);
        for (auto &o : previous)
            XDestroyWindow(d, o.window);
        XFlush(d);
    }
    void lower(Window w) {
        XEvent e{};
        e.xclient.type = ClientMessage;
        e.xclient.display = d;
        e.xclient.window = w;
        e.xclient.message_type = atom("_NET_RESTACK_WINDOW");
        e.xclient.format = 32;
        e.xclient.data.l[0] = 2;
        e.xclient.data.l[2] = Below;
        XSendEvent(d, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &e);
    }
    void visibility() {
        auto stack = read(root, "_NET_CLIENT_LIST_STACKING", XA_WINDOW);
        auto workspace = read(root, "_NET_CURRENT_DESKTOP", XA_CARDINAL);
        std::vector<bool> covered(outputs.size(), false);
        bool seenDesktop = false;
        for (auto w : stack) {
            if (std::any_of(outputs.begin(), outputs.end(),
                            [&](auto &o) { return w == o.window; })) {
                if (seenDesktop)
                    lower(w);
                continue;
            }
            auto type = read(w, "_NET_WM_WINDOW_TYPE", XA_ATOM);
            if (!type.empty() && type[0] == atom("_NET_WM_WINDOW_TYPE_DESKTOP")) {
                seenDesktop = true;
                continue;
            }
            auto states = read(w, "_NET_WM_STATE", XA_ATOM);
            auto has = [&](const char *name) {
                return std::find(states.begin(), states.end(), atom(name)) != states.end();
            };
            if (has("_NET_WM_STATE_HIDDEN"))
                continue;
            bool max = has("_NET_WM_STATE_MAXIMIZED_VERT") && has("_NET_WM_STATE_MAXIMIZED_HORZ");
            auto desk = read(w, "_NET_WM_DESKTOP", XA_CARDINAL);
            if (!desk.empty() && !workspace.empty() && desk[0] != 0xffffffff &&
                desk[0] != workspace[0])
                continue;
            XWindowAttributes a{};
            if (!XGetWindowAttributes(d, w, &a) || a.map_state != IsViewable)
                continue;
            auto opacity = read(w, "_NET_WM_WINDOW_OPACITY", XA_CARDINAL);
            if (!opacity.empty() && opacity[0] < 0xffffffff)
                continue;
            Window child;
            int x, y;
            if (!XTranslateCoordinates(d, w, root, 0, 0, &x, &y, &child))
                continue;
            for (size_t i = 0; i < outputs.size(); ++i) {
                auto &o = outputs[i];
                bool full = x <= o.x && y <= o.y && x + a.width >= o.x + o.size.w &&
                            y + a.height >= o.y + o.size.h;
                bool centered = x <= o.x + o.size.w / 2 && x + a.width > o.x + o.size.w / 2 &&
                                y <= o.y + o.size.h / 2 && y + a.height > o.y + o.size.h / 2;
                if (full || (max && centered))
                    covered[i] = true;
            }
        }
        for (size_t i = 0; i < outputs.size(); ++i) {
            auto &o = outputs[i];
            if (o.covered != covered[i]) {
                o.covered = covered[i];
                o.dirty = true;
                std::cerr << o.name << (o.covered ? " covered" : " visible") << '\n';
            }
        }
        XFlush(d);
    }
};

#include "overview.hpp"

int desktop() {
    Desktop x;
    Session session;
    Overview overview;
    Settings cfg;
    Engine engine;
    auto setup = [&](bool force) {
        std::cerr << "Lumen " << (cfg.pause ? "paused" : "running") << " · " << cfg.fps << " fps";
        for (auto &o : x.outputs)
            std::cerr << " · " << o.name << "=" << modes[cfg.get(o.name)];
        std::cerr << '\n';
        std::vector<Scene> scenes;
        for (auto &o : x.outputs) {
            o.dirty = true;
            scenes.push_back(cfg.get(o.name));
        }
        engine.configure(cfg, scenes, force);
        overview.pending = true;
    };
    setup(false);
    auto last = Clock::now(), check = last, sample = last, layout = Clock::time_point::max();
    double time = 0;
    bool idle = false;
    while (!quit) {
        while (g_main_context_iteration(nullptr, false)) {
        }
        auto now = Clock::now();
        while (XPending(x.d)) {
            XEvent e;
            XNextEvent(x.d, &e);
            if (e.type == x.rr + RRScreenChangeNotify || e.type == x.rr + RRNotify)
                layout = now + 350ms;
            if (e.type == MapNotify || e.type == UnmapNotify || e.type == ConfigureNotify ||
                (e.type == PropertyNotify &&
                 (e.xproperty.atom == x.atom("_NET_CLIENT_LIST_STACKING") ||
                  e.xproperty.atom == x.atom("_NET_CURRENT_DESKTOP"))))
                check = std::min(check, now + 120ms);
            for (auto &o : x.outputs) {
                if (e.type == MapNotify && e.xmap.window == o.window)
                    x.lower(o.window);
                if (e.type == Expose && e.xexpose.window == o.window)
                    o.dirty = true;
            }
        }
        if (now >= layout) {
            layout = Clock::time_point::max();
            x.rebuild();
            setup(false);
            check = now;
        }
        if (reload) {
            reload = 0;
            Settings next;
            bool pauseChanged = next.pause != cfg.pause;
            cfg = std::move(next);
            setup(!pauseChanged);
            sample = now;
        }
        if (now >= check) {
            x.visibility();
            check = now + 5s;
        }
        bool locked = session.locked(), wantMovie = false, wantLua = false;
        std::vector<ScreenArea *> visible;
        for (auto &o : x.outputs) {
            auto mode = cfg.get(o.name);
            const bool staticArt = mode == Art && cfg.frames.size() == 1;
            if (locked || (!o.dirty && (cfg.pause || (cfg.autoPause && o.covered) || staticArt)))
                continue;
            visible.push_back(&o);
            wantMovie |= mode == Video || mode == VideoASCII;
            wantLua |= mode == Script;
        }
        if (visible.empty()) {
            engine.video.active(false);
            engine.sound.active(false);
            idle = true;
            pollfd fd{ConnectionNumber(x.d), POLLIN, 0};
            poll(&fd, 1, 300);
            continue;
        }
        if (!idle && !cfg.pause)
            time += std::min(.2, std::chrono::duration<double>(now - last).count()) * cfg.speed;
        float dt = idle || cfg.pause ? 0 : std::chrono::duration<float>(now - last).count();
        last = now;
        idle = false;
        if (now >= sample) {
            engine.cpu = (cfg.system || cfg.widgets == 2) ? sampleCpu() : 0;
            engine.ram = (cfg.system || cfg.widgets == 2) ? memoryLoad() : 0;
            sample = now + 1s;
        }
        int mx = -5000, my = -5000, dx, dy;
        Window root, child;
        unsigned buttons;
        if (cfg.cursor)
            XQueryPointer(x.d, x.root, &root, &child, &mx, &my, &dx, &dy, &buttons);
        engine.frame(cfg, time, wantLua, wantMovie && !cfg.pause);
        overview.publish(x, engine, cfg, time);
        for (auto o : visible) {
            x.current(*o);
            auto mode = cfg.get(o->name);
            float localX = mx - o->x, localY = o->size.h - my + o->y;
            if (mode == Cat)
                o->kitty.update(o->size.w, o->size.h, localX, localY, dt);
            engine.render(cfg, mode, o->size, time, localX, localY, 0, &o->kitty);
            glXSwapBuffers(x.d, o->window);
            o->dirty = false;
        }
        std::this_thread::sleep_until(now + std::chrono::microseconds(1000000 / cfg.fps));
    }
    overview.restore();
    return 0;
}

int preview(bool snapshot, const std::string &display, Size resolution) {
    if (resolution.w < 320 || resolution.h < 240 || resolution.w > 7680 || resolution.h > 7680)
        throw std::runtime_error("Invalid resolution");
    if (SDL_Init(SDL_INIT_VIDEO))
        throw std::runtime_error(SDL_GetError());
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto window = SDL_CreateWindow("Lumen", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                   snapshot ? 64 : resolution.w, snapshot ? 64 : resolution.h,
                                   SDL_WINDOW_OPENGL | (snapshot ? SDL_WINDOW_HIDDEN : 0));
    if (!window || !SDL_GL_CreateContext(window))
        throw std::runtime_error(SDL_GetError());
    SDL_GL_SetSwapInterval(0);
    Settings cfg;
    Engine engine;
    // SDL may clamp a hidden portrait window to the primary monitor's height.
    // Use a dedicated FBO so readback never extends beyond the drawable.
    GLuint output = snapshot ? Target(resolution, GL_RGBA8).fbo : 0;
    auto mode = cfg.get(display);
    engine.configure(cfg, {mode});
    Kitten kitty;
    auto start = Clock::now(), sample = start, previous = start;
    while (!quit) {
        SDL_Event e;
        while (SDL_PollEvent(&e))
            if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE))
                return 0;
        if (!snapshot && (SDL_GetWindowFlags(window) & SDL_WINDOW_MINIMIZED)) {
            engine.video.active(false);
            engine.sound.active(false);
            SDL_WaitEventTimeout(nullptr, 300);
            continue;
        }
        auto now = Clock::now();
        if (now >= sample) {
            engine.cpu = (cfg.system || cfg.widgets == 2) ? sampleCpu() : 0;
            engine.ram = (cfg.system || cfg.widgets == 2) ? memoryLoad() : 0;
            sample = now + 1s;
        }
        float t = snapshot ? 2.75f : std::chrono::duration<float>(now - start).count() * cfg.speed;
        int x = -5000, y = 0;
        if (!snapshot && cfg.cursor && SDL_GetMouseFocus())
            SDL_GetMouseState(&x, &y);
        engine.frame(cfg, t, mode == Script, mode == Video || mode == VideoASCII);
        if (snapshot && (mode == Video || mode == VideoASCII) && !engine.videoSize.w) {
            if (now - start > 4s)
                throw std::runtime_error("Video not ready");
            std::this_thread::sleep_for(10ms);
            continue;
        }
        if (mode == Cat)
            kitty.update(resolution.w, resolution.h, x, resolution.h - y,
                         std::chrono::duration<float>(now - previous).count());
        previous = now;
        engine.render(cfg, mode, resolution, t, x, resolution.h - y, output, &kitty);
        if (snapshot) {
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            std::vector<unsigned char> data(resolution.w * resolution.h * 3);
            glReadPixels(0, 0, resolution.w, resolution.h, GL_RGB, GL_UNSIGNED_BYTE, data.data());
            if (glGetError())
                throw std::runtime_error("OpenGL error");
            std::cout << "P6\n" << resolution.w << " " << resolution.h << "\n255\n";
            for (int i = resolution.h - 1; i >= 0; --i)
                std::cout.write((char *)data.data() + i * resolution.w * 3, resolution.w * 3);
            break;
        }
        SDL_GL_SwapWindow(window);
        std::this_thread::sleep_until(now + std::chrono::microseconds(1000000 / cfg.fps));
    }
    return 0;
}

int main(int argc, char **argv) try {
    std::signal(SIGINT, [](int) { quit = 1; });
    std::signal(SIGTERM, [](int) { quit = 1; });
    std::signal(SIGHUP, [](int) { reload = 1; });
    gst_init(nullptr, nullptr);
    std::string arg = argc > 1 ? argv[1] : "";
    if (arg == "--restore-background") {
        Overview{}.restore();
        return 0;
    }
    if (arg == "--desktop")
        return desktop();
    if (arg == "--preview" || arg == "--snapshot")
        return preview(arg == "--snapshot", argc > 2 ? argv[2] : "",
                       argc == 5 ? Size{std::stoi(argv[3]), std::stoi(argv[4])}
                                 : Size{previewW, previewH});
    std::cerr << "Usage: lumen --desktop | --preview [monitor] | --snapshot [monitor]\n";
    return 2;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
