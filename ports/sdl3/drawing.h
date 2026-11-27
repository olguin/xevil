#pragma once
#include <SDL3/SDL.h>
extern "C" {
#include "X11/Xlib.h"
}
GC drawing_gc();
void drawing_free_gc(GC);
SDL_Surface *drawing_surface(Drawable);
void drawing_shutdown();
unsigned long drawing_color(const char *);
