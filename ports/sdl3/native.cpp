// The original Ui's bounded window/event contract, implemented using SDL3.
#include "native.h"
#include "X11/keysym.h"
#include <algorithm>
#include <cctype>
#include <cstring>
#include <memory>
#include <stdexcept>
#include <unordered_map>
#include <unordered_set>
static std::vector<std::unique_ptr<DisplayState>> displays;
static std::vector<Window> windows;
static std::unordered_set<GC> contexts;
static uint32_t serial = 1;
static bool quitting = false;
static XFontStruct font = {1, {9, 12, 3}};
static const unsigned short glyphs[256][15] = {
#include "assets/font9x15.inc"
};
static DisplayState &state(Display *display) {
    if (!display || display->index < 0 || static_cast<size_t>(display->index) >= displays.size())
        throw std::runtime_error("invalid logical display");
    return *displays[display->index];
}
static void check(bool ok) {
    if (!ok)
        throw std::runtime_error(SDL_GetError());
}
std::vector<DisplayState *> native_displays() {
    std::vector<DisplayState *> result;
    for (auto &d : displays)
        result.push_back(d.get());
    return result;
}
std::vector<Window> native_windows(Display *d) {
    std::vector<Window> result;
    for (auto w : windows)
        if (!w->dead && (!d || w->display == d) && w->parent && w->parent->isRoot)
            result.push_back(w);
    return result;
}
extern "C" Display *XOpenDisplay(const char *name) {
    if (displays.size() >= 6)
        throw std::runtime_error("six logical displays maximum");
    auto d = std::make_unique<DisplayState>();
    d->display.index = displays.size();
    d->screen.display = &d->display;
    d->name = name ? name : "local";
    d->remote = d->name.find("remote") == 0;
    d->root = XCreatePixmap(nullptr, nullptr, 1, 1, 32);
    d->root->isRoot = true;
    d->root->mapped = true;
    d->root->display = &d->display;
    auto ret = &d->display;
    displays.push_back(std::move(d));
    return ret;
}
extern "C" Screen *DefaultScreenOfDisplay(Display *d) {
    return &state(d).screen;
}
extern "C" int DefaultScreen(Display *) {
    return 0;
}
extern "C" Window RootWindowOfScreen(Screen *s) {
    return state(s->display).root;
}
extern "C" Visual *DefaultVisual(Display *d, int) {
    return &state(d).visual;
}
extern "C" int DefaultDepthOfScreen(Screen *) {
    return 32;
}
extern "C" Colormap DefaultColormap(Display *, int) {
    return 0;
}
extern "C" unsigned long WhitePixel(Display *, int) {
    return 0xffffffff;
}
extern "C" unsigned long BlackPixel(Display *, int) {
    return 0xff000000;
}
extern "C" XFontStruct *XLoadQueryFont(Display *, const char *name) {
    return std::strcmp(name, "9x15") ? nullptr : &font;
}
extern "C" GC XCreateGC(Display *, Drawable, unsigned long, XGCValues *v) {
    auto gc = drawing_gc();
    gc->foreground = v->foreground;
    gc->background = v->background;
    gc->stipple = v->stipple;
    contexts.insert(gc);
    return gc;
}
static void expose(Window w) {
    if (!w || w->dead || !w->mapped)
        return;
    if (w->eventMask & ExposureMask)
        native_event(w->display, w, Expose, 0);
    for (auto child : w->children)
        expose(child);
}
extern "C" Window XCreateSimpleWindow(Display *d, Window parent, int x, int y, unsigned int w,
                                      unsigned int h, unsigned int border, unsigned long color,
                                      unsigned long bg) {
    auto window = XCreatePixmap(d, parent, w, h, 32);
    window->display = d;
    window->parent = parent;
    window->x = x;
    window->y = y;
    window->border = border;
    window->borderColor = color;
    window->background = bg;
    window->isWindow = true;
    window->serial = serial++;
    parent->children.push_back(window);
    windows.push_back(window);
    SDL_FillSurfaceRect(window->surface, nullptr, bg);
    if (parent->isRoot && !state(d).remote) {
        check(SDL_CreateWindowAndRenderer("XEvil 1.5", w, h,
                                          SDL_WINDOW_HIDDEN | SDL_WINDOW_RESIZABLE, &window->window,
                                          &window->renderer));
        check(SDL_SetRenderLogicalPresentation(window->renderer, w, h,
                                               SDL_LOGICAL_PRESENTATION_LETTERBOX));
        window->texture = SDL_CreateTexture(window->renderer, SDL_PIXELFORMAT_ARGB8888,
                                            SDL_TEXTUREACCESS_STREAMING, w, h);
        check(window->texture != nullptr);
        check(SDL_SetTextureScaleMode(window->texture, SDL_SCALEMODE_NEAREST));
    }
    return window;
}
extern "C" int XSelectInput(Display *, Window w, long mask) {
    w->eventMask = mask;
    return 0;
}
extern "C" int XMapWindow(Display *, Window w) {
    w->mapped = true;
    if (w->window)
        SDL_ShowWindow(w->window);
    expose(w);
    return 0;
}
extern "C" int XUnmapWindow(Display *, Window w) {
    w->mapped = false;
    if (w->window)
        SDL_HideWindow(w->window);
    return 0;
}
extern "C" int XDestroyWindow(Display *, Window w) {
    for (auto child : w->children)
        XDestroyWindow(w->display, child);
    w->mapped = false;
    w->dead = true;
    if (w->texture) {
        SDL_DestroyTexture(w->texture);
        w->texture = nullptr;
    }
    if (w->renderer) {
        SDL_DestroyRenderer(w->renderer);
        w->renderer = nullptr;
    }
    if (w->window) {
        SDL_DestroyWindow(w->window);
        w->window = nullptr;
    }
    // Retain the descriptor until shutdown: already-queued events may still name it.
    return 0;
}
extern "C" int XClearWindow(Display *, Window w) {
    SDL_FillSurfaceRect(w->surface, nullptr, w->background);
    w->text.clear();
    return 0;
}
extern "C" int XFillRectangle(Display *, Drawable w, GC gc, int x, int y, unsigned int width,
                              unsigned int height) {
    if (gc->fillStyle == FillSolid) {
        SDL_Rect rect{x, y, static_cast<int>(width), static_cast<int>(height)};
        SDL_FillSurfaceRect(w->surface, &rect, gc->foreground);
    } else
        for (unsigned int yy = 0; yy < height; ++yy)
            for (unsigned int xx = 0; xx < width; ++xx) {
                bool stipple = true;
                if (gc->stipple) {
                    auto s = gc->stipple->surface;
                    int sx = (x + static_cast<int>(xx)) % s->w,
                        sy = (y + static_cast<int>(yy)) % s->h;
                    if (sx < 0)
                        sx += s->w;
                    if (sy < 0)
                        sy += s->h;
                    stipple = *(reinterpret_cast<uint32_t *>(static_cast<char *>(s->pixels) +
                                                             sy * s->pitch) +
                                sx) != 0;
                }
                if (stipple) {
                    SDL_Rect rect{x + static_cast<int>(xx), y + static_cast<int>(yy), 1, 1};
                    SDL_FillSurfaceRect(w->surface, &rect, gc->foreground);
                }
            }
    return 0;
}
extern "C" int XSetFillStyle(Display *, GC gc, int style) {
    gc->fillStyle = style;
    return 0;
}
extern "C" int XDrawString(Display *, Drawable w, GC gc, int x, int baseline, const char *text,
                           int count) {
    if (w->isWindow) {
        if (x <= 4 && baseline <= 16)
            w->text.clear();
        w->text.append(text, count);
        w->text += '\n';
    }
    for (int n = 0; n < count; ++n)
        for (int row = 0; row < 15; ++row)
            for (int col = 0; col < 9; ++col)
                if (glyphs[static_cast<unsigned char>(text[n])][row] & (1 << col)) {
                    SDL_Rect rect{x + n * 9 + col, baseline - 12 + row, 1, 1};
                    SDL_FillSurfaceRect(w->surface, &rect, gc->foreground);
                }
    return 0;
}
extern "C" int XStringListToTextProperty(char **strings, int count, XTextProperty *prop) {
    prop->value = count ? strings[0] : nullptr;
    return count > 0;
}
extern "C" void XSetWMProperties(Display *, Window w, XTextProperty *title, XTextProperty *,
                                 char **, int, XSizeHints *, XWMHints *, XClassHint *) {
    if (title && title->value)
        w->title = title->value;
    if (w->window)
        SDL_SetWindowTitle(w->window, w->title.c_str());
}
extern "C" Cursor XCreatePixmapCursor(Display *, Pixmap, Pixmap, XColor *, XColor *, unsigned int,
                                      unsigned int) {
    return 1;
}
extern "C" int XDefineCursor(Display *, Window, Cursor) {
    return 0;
} // SDL keeps a usable pointer for native menus.
extern "C" int XSynchronize(Display *, int) {
    return 0;
} // All surface drawing is synchronous.
extern "C" char *XGetDefault(Display *, const char *, const char *) {
    return nullptr;
} // SDL control learning replaces X resources.
extern "C" void XEVIL_RequestQuit() {
    quitting = true;
}
bool native_quit() {
    return quitting;
}
void native_event(Display *d, Window w, int type, unsigned int code, unsigned int modifiers, int x,
                  int y) {
    if (!w || w->dead)
        return;
    if ((type == KeyPress || type == KeyRelease) && !code)
        return;
    XEvent event{};
    event.xany.type = type;
    event.xany.display = d;
    event.xany.window = w;
    event.xkey.keycode = code;
    event.xkey.state = modifiers;
    event.xbutton.button = code;
    event.xbutton.x = x;
    event.xbutton.y = y;
    if (state(d).events.size() >= 16384)
        throw std::runtime_error("logical display input queue full");
    state(d).events.push_back(event);
}
extern "C" int XEventsQueued(Display *d, int) {
    return state(d).events.size();
}
extern "C" int XNextEvent(Display *d, XEvent *event) {
    auto &q = state(d).events;
    if (q.empty())
        throw std::runtime_error("empty event queue");
    *event = q.front();
    q.pop_front();
    return 0;
}
static Window hit(Window w, int &x, int &y) {
    for (auto i = w->children.rbegin(); i != w->children.rend(); ++i) {
        auto c = *i;
        if (!c->mapped || c->dead)
            continue;
        if (x >= c->x && y >= c->y && x < c->x + c->surface->w + 2 * c->border &&
            y < c->y + c->surface->h + 2 * c->border) {
            x -= c->x + c->border;
            y -= c->y + c->border;
            return hit(c, x, y);
        }
    }
    return w;
}
static Window key_target(Window top) {
    auto focus = state(top->display).focus;
    if (focus && !focus->dead && focus->mapped && (focus->eventMask & KeyPressMask))
        return focus;
    if (top->title != "Set Controls" && (top->eventMask & KeyPressMask))
        return top;
    for (auto child : top->children)
        if (child->mapped && (child->eventMask & KeyPressMask))
            return child;
    return top;
}
void native_release(Display *d) {
    auto &events = state(d).events;
    events.erase(std::remove_if(events.begin(), events.end(),
                                [](const XEvent &e) {
                                    return e.type == KeyPress || e.type == KeyRelease ||
                                           e.type == ButtonPress;
                                }),
                 events.end());
    for (auto w : native_windows(d))
        for (unsigned int code = 1; code < SDL_SCANCODE_COUNT; ++code)
            native_event(d, w, KeyRelease, code);
    state(d).focus = nullptr;
}
void native_poll() {
    SDL_Event e;
    while (SDL_PollEvent(&e)) {
        if (e.type == SDL_EVENT_QUIT) {
            quitting = true;
            continue;
        }
        SDL_WindowID id = 0;
        if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP)
            id = e.key.windowID;
        else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN)
            id = e.button.windowID;
        else if (e.type >= SDL_EVENT_WINDOW_FIRST && e.type <= SDL_EVENT_WINDOW_LAST)
            id = e.window.windowID;
        Window top = nullptr;
        for (auto w : native_windows())
            if (w->window && SDL_GetWindowID(w->window) == id) {
                top = w;
                break;
            }
        if (!top)
            continue;
        if (e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
            if (top->title == "XEvil")
                quitting = true;
            else
                native_close_auxiliary(top);
        } else if (e.type == SDL_EVENT_WINDOW_EXPOSED)
            expose(top);
        else if (e.type == SDL_EVENT_WINDOW_FOCUS_LOST)
            native_release(top->display);
        else if (e.type == SDL_EVENT_KEY_DOWN || e.type == SDL_EVENT_KEY_UP)
            native_event(top->display, key_target(top),
                         e.type == SDL_EVENT_KEY_DOWN ? KeyPress : KeyRelease, e.key.scancode,
                         e.key.mod);
        else if (e.type == SDL_EVENT_MOUSE_BUTTON_DOWN) {
            float px, py;
            SDL_RenderCoordinatesFromWindow(top->renderer, e.button.x, e.button.y, &px, &py);
            int x = static_cast<int>(px), y = static_cast<int>(py);
            Window target = hit(top, x, y);
            if (target->eventMask & KeyPressMask)
                state(top->display).focus = target;
            else
                state(top->display).focus = nullptr;
            while (target && !(target->eventMask & ButtonPressMask))
                target = target->parent;
            if (target)
                native_event(top->display, target, ButtonPress, e.button.button, 0, x, y);
        }
    }
}
static void children(Window w, SDL_Surface *dest, int ox, int oy) {
    for (auto c : w->children)
        if (c->mapped && !c->dead) {
            SDL_Rect border{ox + c->x, oy + c->y, c->surface->w + 2 * c->border,
                            c->surface->h + 2 * c->border};
            SDL_FillSurfaceRect(dest, &border, c->borderColor);
            SDL_Rect rect{ox + c->x + c->border, oy + c->y + c->border, c->surface->w,
                          c->surface->h};
            SDL_BlitSurface(c->surface, nullptr, dest, &rect);
            children(c, dest, rect.x, rect.y);
        }
}
SDL_Surface *native_composite(Window w) {
    auto result = SDL_DuplicateSurface(w->surface);
    if (!result)
        throw std::runtime_error(SDL_GetError());
    children(w, result, 0, 0);
    return result;
}
void native_present() {
    for (auto w : native_windows())
        if (w->mapped && w->renderer) {
            auto surface = native_composite(w);
            check(SDL_UpdateTexture(w->texture, nullptr, surface->pixels, surface->pitch));
            SDL_DestroySurface(surface);
            SDL_SetRenderDrawColor(w->renderer, 20, 20, 20, 255);
            SDL_RenderClear(w->renderer);
            SDL_RenderTexture(w->renderer, w->texture, nullptr, nullptr);
            SDL_RenderPresent(w->renderer);
        }
}
extern "C" int XSync(Display *, int) {
    return 0;
}
Window native_find_text(const std::string &text, Display *d) {
    Window fallback = nullptr;
    for (auto w : windows)
        if (!w->dead && (!d || w->display == d) && w->text.find(text) != std::string::npos) {
            if (w->eventMask & ButtonPressMask)
                return w;
            if (!fallback)
                fallback = w;
        }
    return fallback;
}
void native_click(Window w, int button) {
    if (!w)
        throw std::runtime_error("menu panel not found");
    native_event(w->display, w, ButtonPress, button);
}
void native_capture(const std::string &path) {
    for (auto w : native_windows())
        if (w->mapped && w->title == "XEvil") {
            auto s = native_composite(w);
            check(SDL_SaveBMP(s, path.c_str()));
            SDL_DestroySurface(s);
            return;
        }
    throw std::runtime_error("no mapped game window");
}
void native_shutdown() {
    for (auto w : native_windows())
        XDestroyWindow(w->display, w);
    for (auto gc : contexts)
        drawing_free_gc(gc);
    contexts.clear();
    windows.clear();
    displays.clear();
    drawing_shutdown();
    quitting = false;
}

void native_remote_input(Window top, int type, unsigned int code, unsigned int modifiers, int x,
                         int y) {
    if (!top || top->dead || !top->mapped)
        return;
    Window target = top;
    if (type == ButtonPress) {
        target = hit(top, x, y);
        state(top->display).focus = (target->eventMask & KeyPressMask) ? target : nullptr;
        while (target && !(target->eventMask & ButtonPressMask))
            target = target->parent;
    } else
        target = key_target(top);
    if (target)
        native_event(top->display, target, type, code, modifiers, x, y);
}

void native_close_auxiliary(Window top) {
    const char *label = top->title == "Controls"       ? "Show controls"
                        : top->title == "Set Controls" ? "Set controls"
                                                       : nullptr;
    if (label) {
        auto panel = native_find_text(label, top->display);
        if (panel) {
            native_click(panel);
            return;
        }
    }
    XUnmapWindow(top->display, top);
}

bool native_window_owned(Display *d, uint32_t id) {
    for (auto w : windows)
        if (w->display == d && w->serial == id)
            return true;
    return false;
}
