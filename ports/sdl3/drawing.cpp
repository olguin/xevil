// SDL3 implementation of the small bitmap-drawing contract used by the 1.5 core.
// This is not a general Xlib emulator. No window/input/network APIs are provided.
#include "platform_internal.h"
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <stdexcept>
#include <string>
#include <unordered_set>
#include <vector>

static std::unordered_set<Drawable> allocated;
GC drawing_gc() {
    return new SdlGC;
}
void drawing_free_gc(GC gc) {
    delete gc;
}
SDL_Surface *drawing_surface(Drawable d) {
    return d->surface;
}
static uint32_t &pixel(Drawable d, int x, int y) {
    return *(reinterpret_cast<uint32_t *>(static_cast<char *>(d->surface->pixels) +
                                          y * d->surface->pitch) +
             x);
}
static bool inside(Drawable d, int x, int y) {
    return d && x >= 0 && y >= 0 && x < d->surface->w && y < d->surface->h;
}
static void put(Drawable d, GC gc, int x, int y, uint32_t value) {
    if (!inside(d, x, y))
        return;
    if (gc && gc->mask) {
        int mx = x - gc->x, my = y - gc->y;
        if (!inside(gc->mask, mx, my) || pixel(gc->mask, mx, my) == 0)
            return;
    }
    pixel(d, x, y) = value;
}
extern "C" Pixmap XCreatePixmap(Display *, Drawable, unsigned int w, unsigned int h, unsigned int) {
    SDL_Surface *surface = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ARGB8888);
    if (!surface)
        throw std::runtime_error(SDL_GetError());
    SDL_FillSurfaceRect(surface, nullptr, 0);
    auto d = new SdlDrawable{surface};
    allocated.insert(d);
    return d;
}
extern "C" Pixmap XCreatePixmapFromBitmapData(Display *d, Drawable parent, char *bits,
                                              unsigned int w, unsigned int h, unsigned long fg,
                                              unsigned long bg, unsigned int depth) {
    auto p = XCreatePixmap(d, parent, w, h, depth);
    const auto bytes = reinterpret_cast<const unsigned char *>(bits);
    for (unsigned int y = 0; y < h; ++y)
        for (unsigned int x = 0; x < w; ++x)
            pixel(p, x, y) = (bytes[y * ((w + 7) / 8) + x / 8] & (1u << (x % 8))) ? fg : bg;
    return p;
}
extern "C" Pixmap XCreateBitmapFromData(Display *d, Drawable parent, const char *bits,
                                        unsigned int w, unsigned int h) {
    return XCreatePixmapFromBitmapData(d, parent, const_cast<char *>(bits), w, h, 1, 0, 1);
}
extern "C" int XFreePixmap(Display *, Pixmap p) {
    if (allocated.erase(p)) {
        SDL_DestroySurface(p->surface);
        delete p;
    }
    return 0;
}
extern "C" int XCopyArea(Display *, Drawable src, Drawable dst, GC gc, int sx, int sy,
                         unsigned int w, unsigned int h, int dx, int dy) {
    // Snapshot self-copies so overlapping rectangles have XCopyArea semantics.
    std::vector<uint32_t> temporary;
    if (src == dst) {
        temporary.resize(static_cast<size_t>(w) * h);
        for (unsigned int y = 0; y < h; ++y)
            for (unsigned int x = 0; x < w; ++x)
                if (inside(src, sx + x, sy + y))
                    temporary[y * w + x] = pixel(src, sx + x, sy + y);
    }
    for (unsigned int y = 0; y < h; ++y)
        for (unsigned int x = 0; x < w; ++x)
            if (inside(src, sx + static_cast<int>(x), sy + static_cast<int>(y)))
                put(dst, gc, dx + x, dy + y,
                    temporary.empty() ? pixel(src, sx + x, sy + y) : temporary[y * w + x]);
    return 0;
}
extern "C" int XSetForeground(Display *, GC gc, unsigned long color) {
    gc->foreground = color;
    return 0;
}
extern "C" int XSetClipMask(Display *, GC gc, Pixmap mask) {
    gc->mask = mask;
    return 0;
}
extern "C" int XSetClipOrigin(Display *, GC gc, int x, int y) {
    gc->x = x;
    gc->y = y;
    return 0;
}
extern "C" int XDrawPoints(Display *, Drawable dst, GC gc, XPoint *points, int n, int) {
    for (int i = 0; i < n; ++i)
        put(dst, gc, points[i].x, points[i].y, gc->foreground);
    return 0;
}
extern "C" int XDrawRectangle(Display *, Drawable dst, GC gc, int x, int y, unsigned int w,
                              unsigned int h) {
    for (unsigned int i = 0; i <= w; ++i) {
        put(dst, gc, x + i, y, gc->foreground);
        put(dst, gc, x + i, y + h, gc->foreground);
    }
    for (unsigned int i = 0; i <= h; ++i) {
        put(dst, gc, x, y + i, gc->foreground);
        put(dst, gc, x + w, y + i, gc->foreground);
    }
    return 0;
}
extern "C" int XFillArc(Display *, Drawable dst, GC gc, int x, int y, unsigned int w,
                        unsigned int h, int start, int extent) {
    // XEvil uses complete ellipses only (0, 360*64), including explosions/fire.
    if (start != 0 || extent != 360 * 64)
        throw std::runtime_error("unsupported partial arc");
    if (!w || !h)
        return 0;
    for (unsigned int j = 0; j < h; ++j)
        for (unsigned int i = 0; i < w; ++i) {
            double rx = (2.0 * i + 1 - w) / w, ry = (2.0 * j + 1 - h) / h;
            if (rx * rx + ry * ry <= 1.0)
                put(dst, gc, x + i, y + j, gc->foreground);
        }
    return 0;
}
unsigned long drawing_color(const char *name) {
    struct Color {
        const char *name;
        uint32_t rgb;
    };
    static const Color colors[] = {
#include "colors.inc"
    };
    std::string key;
    for (const unsigned char *c = reinterpret_cast<const unsigned char *>(name); *c; ++c)
        if (!std::isspace(*c))
            key += static_cast<char>(std::tolower(*c));
    for (const auto &c : colors)
        if (key == c.name)
            return 0xff000000u | c.rgb;
    SDL_Log("Unmapped original color: %s", name);
    return 0xff000000u;
}
extern "C" Status XAllocNamedColor(Display *, Colormap, const char *name, XColor *actual,
                                   XColor *database) {
    actual->pixel = drawing_color(name);
    *database = *actual;
    return 1;
}
void drawing_shutdown() {
    while (!allocated.empty())
        XFreePixmap(nullptr, *allocated.begin());
}
