#pragma once
#include "drawing.h"
#include <string>
#include <vector>
struct SdlDrawable {
    SDL_Surface *surface;
    Display *display = nullptr;
    Drawable parent = nullptr;
    std::vector<Drawable> children;
    int x = 0, y = 0, border = 0;
    unsigned long background = 0xffffffff, borderColor = 0xff000000;
    long eventMask = 0;
    bool mapped = false, isWindow = false, isRoot = false, dead = false;
    SDL_Window *window = nullptr;
    SDL_Renderer *renderer = nullptr;
    SDL_Texture *texture = nullptr;
    std::string title = "XEvil", text;
    uint32_t serial = 0;
};
struct SdlGC {
    uint32_t foreground = 0xff000000, background = 0xffffffff;
    Pixmap mask = nullptr, stipple = nullptr;
    int x = 0, y = 0, fillStyle = 0;
};
