#include "X11/keysym.h"
#include "native.h"
#include <cctype>
#include <cstring>
#include <string>
struct Key {
    KeySym symbol;
    SDL_Scancode code;
};
static const Key keys[] = {{XK_KP_5, SDL_SCANCODE_KP_5},
                           {XK_KP_6, SDL_SCANCODE_RIGHT},
                           {XK_KP_3, SDL_SCANCODE_PAGEDOWN},
                           {XK_KP_2, SDL_SCANCODE_DOWN},
                           {XK_KP_1, SDL_SCANCODE_END},
                           {XK_KP_4, SDL_SCANCODE_LEFT},
                           {XK_KP_7, SDL_SCANCODE_HOME},
                           {XK_KP_8, SDL_SCANCODE_UP},
                           {XK_KP_9, SDL_SCANCODE_PAGEUP},
                           {XK_Right, SDL_SCANCODE_RIGHT},
                           {XK_Left, SDL_SCANCODE_LEFT},
                           {XK_Up, SDL_SCANCODE_UP},
                           {XK_Down, SDL_SCANCODE_DOWN},
                           {XK_Find, SDL_SCANCODE_SPACE},
                           {XK_Insert, SDL_SCANCODE_TAB},
                           {268500736, SDL_SCANCODE_BACKSPACE},
                           {XK_Select, SDL_SCANCODE_F},
                           {XK_Prior, SDL_SCANCODE_G},
                           {XK_Next, SDL_SCANCODE_H},
                           {XK_Home, SDL_SCANCODE_HOME},
                           {XK_End, SDL_SCANCODE_END},
                           {XK_Help, SDL_SCANCODE_INSERT},
                           {XK_BackSpace, SDL_SCANCODE_BACKSPACE},
                           {XK_Delete, SDL_SCANCODE_DELETE},
                           {XK_Return, SDL_SCANCODE_RETURN},
                           {XK_space, SDL_SCANCODE_SPACE},
                           {XK_KP_Space, SDL_SCANCODE_KP_SPACE}};
extern "C" unsigned int XKeysymToKeycode(Display *, KeySym symbol) {
    if (!symbol)
        return 0;
    for (auto &key : keys)
        if (symbol == key.symbol)
            return key.code;
    if (symbol >= 0xffbe && symbol <= 0xffd5) {
        int n = symbol - 0xffbe;
        return n < 12 ? SDL_SCANCODE_F1 + n : SDL_SCANCODE_F13 + n - 12;
    }
    if (symbol >= 0x10000000u && symbol < 0x10000000u + SDL_SCANCODE_COUNT)
        return symbol - 0x10000000u;
    if (symbol < 128)
        return SDL_GetScancodeFromKey(static_cast<SDL_Keycode>(symbol), nullptr);
    return 0;
}
extern "C" KeySym XKeycodeToKeysym(Display *, unsigned int code, int shifted) {
    auto value = SDL_GetKeyFromScancode(static_cast<SDL_Scancode>(code),
                                        shifted ? SDL_KMOD_SHIFT : SDL_KMOD_NONE, false);
    if (value > 0 && value < 128) {
        if (value == '\r')
            return XK_Return;
        if (value == '\b')
            return XK_BackSpace;
        return value;
    }
    if (code >= SDL_SCANCODE_F1 && code <= SDL_SCANCODE_F12)
        return 0xffbe + code - SDL_SCANCODE_F1;
    if (code >= SDL_SCANCODE_F13 && code <= SDL_SCANCODE_F24)
        return 0xffbe + 12 + code - SDL_SCANCODE_F13;
    for (auto &key : keys)
        if (key.code == code)
            return key.symbol;
    return code > 0 && code < SDL_SCANCODE_COUNT ? 0x10000000u + code : NoSymbol;
}
extern "C" char *XKeysymToString(KeySym symbol) {
    static thread_local std::string result;
    if (symbol >= 32 && symbol < 127)
        result = static_cast<char>(symbol);
    else if (symbol == XK_Return)
        result = "Return";
    else if (symbol == XK_BackSpace)
        result = "Backspace";
    else if (symbol == XK_Delete)
        result = "Delete";
    else {
        auto code = XKeysymToKeycode(nullptr, symbol);
        result = code ? SDL_GetScancodeName(static_cast<SDL_Scancode>(code)) : "Unbound";
    }
    return const_cast<char *>(result.c_str());
}
extern "C" KeySym XStringToKeysym(const char *name) {
    if (std::strlen(name) == 1)
        return static_cast<unsigned char>(*name);
    auto key = SDL_GetKeyFromName(name);
    return key ? XKeycodeToKeysym(nullptr, SDL_GetScancodeFromKey(key, nullptr), 0) : NoSymbol;
}
extern "C" int XLookupString(XKeyEvent *event, char *out, int length, KeySym *symbol, void *) {
    auto value = XKeycodeToKeysym(event->display, event->keycode, event->state & SDL_KMOD_SHIFT);
    if (symbol)
        *symbol = value;
    if (value >= 32 && value < 127 && out && length > 0) {
        out[0] = value;
        return 1;
    }
    return 0;
}
