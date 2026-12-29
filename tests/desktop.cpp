// Integration check for Lumen's own X11 surfaces. Read only redirected wallpaper
// pixmaps so that windows in front of the wallpaper never enter the sample.
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/extensions/Xcomposite.h>
#include <X11/extensions/shape.h>
#include <algorithm>
#include <chrono>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

struct Wallpaper {
    Window window;
    std::string name;
    int width, height;
    std::vector<unsigned long> sample(Display *d) {
        auto pixmap = XCompositeNameWindowPixmap(d, window);
        auto image = XGetImage(d, pixmap, 0, 0, width, height, AllPlanes, ZPixmap);
        std::vector<unsigned long> pixels;
        if (!image)
            throw std::runtime_error("No window pixmap");
        for (int y = 3; y < height; y += 5)
            for (int x = 2; x < width; x += 3)
                pixels.push_back(XGetPixel(image, x, y));
        XDestroyImage(image);
        XFreePixmap(d, pixmap);
        return pixels;
    }
};

int main() {
    auto d = XOpenDisplay(nullptr);
    if (!d)
        return 1;
    auto owner = XGetSelectionOwner(d, XInternAtom(d, "_LUMEN_WALLPAPER_S0", False));
    if (!owner)
        return 2;
    Window root, parent, *children;
    unsigned count;
    XQueryTree(d, DefaultRootWindow(d), &root, &parent, &children, &count);
    bool ding = false;
    std::vector<Wallpaper> walls;
    for (unsigned i = 0; i < count; ++i) {
        auto w = children[i];
        char *text = nullptr;
        if (!XFetchName(d, w, &text) || !text)
            continue;
        std::string title(text);
        XFree(text);
        if (title.starts_with("@!") && title.ends_with(";BDHF"))
            ding = true;
        if (!title.starts_with("Lumen • "))
            continue;
        if (ding)
            throw std::runtime_error("Wallpaper above DING");
        int n, order;
        auto rects = XShapeGetRectangles(d, w, ShapeInput, &n, &order);
        if (rects)
            XFree(rects);
        if (n != 0)
            throw std::runtime_error("Wallpaper intercepts input");
        XWindowAttributes attr{};
        XGetWindowAttributes(d, w, &attr);
        walls.push_back({w, title, attr.width, attr.height});
    }
    XFree(children);
    std::vector<std::vector<unsigned long>> first;
    for (auto &w : walls)
        first.push_back(w.sample(d));
    std::this_thread::sleep_for(std::chrono::milliseconds(600));
    for (unsigned i = 0; i < walls.size(); ++i) {
        auto second = walls[i].sample(d);
        unsigned changed = 0;
        for (unsigned j = 0; j < second.size(); ++j)
            changed += first[i][j] != second[j];
        bool blank =
            std::all_of(second.begin(), second.end(), [&](auto v) { return v == second[0]; });
        std::cout << walls[i].name << " · input empty · " << (blank ? "flat" : "drawn")
                  << " · changed samples " << changed << "/" << second.size() << '\n';
        if (blank)
            return 3;
    }
    XCloseDisplay(d);
    return walls.empty() ? 4 : 0;
}
