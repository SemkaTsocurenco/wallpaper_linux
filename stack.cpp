#include <X11/Xlib.h>
#include <X11/Xatom.h>
#include <X11/Xutil.h>
#include <X11/extensions/shape.h>
#include <X11/extensions/Xfixes.h>
#include <X11/extensions/Xrender.h>
#include <algorithm>
#include <vector>
#include <cstdio>
#include <unistd.h>

int main() {
    auto d = XOpenDisplay(nullptr);
    if (!d)
        return 1;
    auto root = DefaultRootWindow(d);
    auto atom = [&](const char *name) { return XInternAtom(d, name, False); };
    auto prop = [&](Window w, const char *name, Atom type) {
        Atom actual;
        int bits;
        unsigned long count, remain;
        unsigned char *data = nullptr;
        std::vector<unsigned long> values;
        if (XGetWindowProperty(d, w, atom(name), 0, 4096, False, type, &actual, &bits, &count,
                               &remain, &data) == Success &&
            data && actual == type && bits == 32)
            values.assign((unsigned long *)data, (unsigned long *)data + count);
        if (data)
            XFree(data);
        return values;
    };
    if (!XGetSelectionOwner(d, atom("_NET_WM_CM_S0")))
        return 2;
    XVisualInfo vi;
    if (!XMatchVisualInfo(d, DefaultScreen(d), 32, TrueColor, &vi))
        return 3;
    auto format = XRenderFindVisualFormat(d, vi.visual);
    if (!format || !format->direct.alphaMask)
        return 4;
    XSetWindowAttributes attr{};
    attr.colormap = XCreateColormap(d, root, vi.visual, AllocNone);
    auto w = XCreateWindow(d, root, 1300, 200, 4, 4, 0, 32, InputOutput, vi.visual,
                           CWColormap | CWBorderPixel | CWBackPixel, &attr);
    auto empty = XFixesCreateRegion(d, nullptr, 0);
    XFixesSetWindowShapeRegion(d, w, ShapeInput, 0, 0, empty);
    XFixesDestroyRegion(d, empty);
    auto desktop = atom("_NET_WM_WINDOW_TYPE_DESKTOP");
    XChangeProperty(d, w, atom("_NET_WM_WINDOW_TYPE"), XA_ATOM, 32, PropModeReplace,
                    (unsigned char *)&desktop, 1);
    Atom states[] = {atom("_NET_WM_STATE_SKIP_TASKBAR"), atom("_NET_WM_STATE_SKIP_PAGER")};
    XChangeProperty(d, w, atom("_NET_WM_STATE"), XA_ATOM, 32, PropModeReplace,
                    (unsigned char *)states, 2);
    XWMHints hints{};
    hints.flags = InputHint;
    hints.input = False;
    XSetWMHints(d, w, &hints);
    XStoreName(d, w, "ASCII layer probe");
    Window sibling = None;
    auto inspect = [&](const char *label) {
        XSync(d, False);
        usleep(300000);
        auto stack = prop(root, "_NET_CLIENT_LIST_STACKING", XA_WINDOW);
        std::printf("%s (bottom to top): ", label);
        for (auto item : stack) {
            if (item == w) {
                std::printf("probe ");
                continue;
            }
            auto types = prop(item, "_NET_WM_WINDOW_TYPE", XA_ATOM);
            if (std::find(types.begin(), types.end(), desktop) != types.end()) {
                std::printf("desktop(0x%lx) ", item);
                if (!sibling)
                    sibling = item;
            }
        }
        std::puts("");
    };
    XMapWindow(d, w);
    inspect("after map");
    XLowerWindow(d, w);
    inspect("after XLowerWindow");
    XEvent msg{};
    msg.xclient.type = ClientMessage;
    msg.xclient.display = d;
    msg.xclient.window = w;
    msg.xclient.message_type = atom("_NET_RESTACK_WINDOW");
    msg.xclient.format = 32;
    msg.xclient.data.l[0] = 1;
    msg.xclient.data.l[2] = Below;
    XSendEvent(d, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &msg);
    inspect("after _NET_RESTACK_WINDOW");
    if (sibling) {
        msg.xclient.data.l[1] = sibling;
        XSendEvent(d, root, False, SubstructureRedirectMask | SubstructureNotifyMask, &msg);
        inspect("restack relative to sibling");
        XWindowChanges changes{};
        changes.sibling = sibling;
        changes.stack_mode = Below;
        XConfigureWindow(d, w, CWSibling | CWStackMode, &changes);
        inspect("configure below sibling");
    }
    XDestroyWindow(d, w);
    XCloseDisplay(d);
}
