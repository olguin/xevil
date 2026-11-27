#pragma once
#include "platform_internal.h"
#include <deque>
#include <map>
struct DisplayState {
    Display display{};
    Screen screen{};
    Visual visual{TrueColor};
    Drawable root = nullptr;
    std::string name;
    bool remote = false;
    std::deque<XEvent> events;
    Window focus = nullptr;
};
std::vector<DisplayState *> native_displays();
std::vector<Window> native_windows(Display *display = nullptr);
void native_poll();
void native_present();
void native_shutdown();
bool native_quit();
void native_event(Display *, Window, int, unsigned int, unsigned int = 0, int = 0, int = 0);
void native_release(Display *);
SDL_Surface *native_composite(Window);
Window native_find_text(const std::string &, Display *display = nullptr);
void native_click(Window, int button = 1);
void native_capture(const std::string &);

void native_remote_input(Window, int, unsigned int, unsigned int, int, int);

void native_close_auxiliary(Window);

bool native_window_owned(Display *, uint32_t);
