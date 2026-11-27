#include "drawing.h"
#include <stdexcept>
static void check(bool ok) {
    if (!ok)
        throw std::runtime_error("bitmap drawing check failed");
}
#include <cstdint>
int main() {
    GC gc = drawing_gc();
    char bits[] = {5}; // XBM is least-significant-bit first: 1,0,1.
    Pixmap source =
        XCreatePixmapFromBitmapData(nullptr, nullptr, bits, 3, 1, 0xff112233, 0xff445566, 32);
    Pixmap target = XCreatePixmap(nullptr, nullptr, 5, 2, 32);
    char maskBits[] = {3}; // copy only first two pixels.
    Pixmap mask = XCreateBitmapFromData(nullptr, nullptr, maskBits, 3, 1);
    XSetClipMask(nullptr, gc, mask);
    XSetClipOrigin(nullptr, gc, 1, 1);
    XCopyArea(nullptr, source, target, gc, 0, 0, 3, 1, 1, 1);
    auto row = reinterpret_cast<uint32_t *>(static_cast<char *>(drawing_surface(target)->pixels) +
                                            drawing_surface(target)->pitch);
    check(row[1] == 0xff112233 && row[2] == 0xff445566 && row[3] == 0);
    XSetClipMask(nullptr, gc, nullptr);
    XCopyArea(nullptr, target, target, gc, 1, 1, 2, 1, 2, 1);
    check(row[2] == 0xff112233 && row[3] == 0xff445566);
    drawing_free_gc(gc);
    drawing_shutdown();
    return 0;
}
