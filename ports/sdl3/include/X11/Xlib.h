#ifndef XEVIL_SDL_DRAWING_H
#define XEVIL_SDL_DRAWING_H
#include "X.h"
#include <stdint.h>
typedef struct SdlDrawable *Drawable;
typedef Drawable Window;
typedef Drawable Pixmap;
typedef unsigned long Colormap;
typedef struct {
    int index;
} Display;
typedef struct {
    Display *display;
} Screen;
typedef struct {
    int c_class;
} Visual;
typedef struct {
    int width, ascent, descent;
} XCharStruct;
typedef struct {
    unsigned long fid;
    XCharStruct max_bounds;
} XFontStruct;
typedef struct {
    unsigned long pixel;
    unsigned short red, green, blue;
    char flags;
} XColor;
typedef struct {
    short x, y;
} XPoint;
typedef int Status;
typedef struct SdlGC *GC;
Pixmap XCreatePixmap(Display *, Drawable, unsigned int, unsigned int, unsigned int);
Pixmap XCreatePixmapFromBitmapData(Display *, Drawable, char *, unsigned int, unsigned int,
                                   unsigned long, unsigned long, unsigned int);
Pixmap XCreateBitmapFromData(Display *, Drawable, const char *, unsigned int, unsigned int);
int XFreePixmap(Display *, Pixmap);
int XCopyArea(Display *, Drawable, Drawable, GC, int, int, unsigned int, unsigned int, int, int);
int XSetForeground(Display *, GC, unsigned long);
int XSetClipMask(Display *, GC, Pixmap);
int XSetClipOrigin(Display *, GC, int, int);
int XDrawPoints(Display *, Drawable, GC, XPoint *, int, int);
int XDrawRectangle(Display *, Drawable, GC, int, int, unsigned int, unsigned int);
int XFillArc(Display *, Drawable, GC, int, int, unsigned int, unsigned int, int, int);
Status XAllocNamedColor(Display *, Colormap, const char *, XColor *, XColor *);
typedef unsigned long KeySym;
typedef unsigned long Cursor;
typedef struct {
    int type;
    Display *display;
    Window window;
    unsigned int keycode, state, button;
    int x, y;
} XKeyEvent;
typedef XKeyEvent XButtonEvent;
typedef union _XEvent {
    int type;
    XKeyEvent xany, xkey, xbutton, xexpose;
} XEvent;
typedef struct {
    unsigned long foreground, background, font;
    Pixmap stipple;
    int graphics_exposures;
} XGCValues;
typedef struct {
    long flags;
    int min_width, min_height;
} XSizeHints;
typedef struct {
    char *value;
} XTextProperty;
typedef struct {
    int initial_state, input;
    Pixmap icon_pixmap;
    long flags;
} XWMHints;
typedef struct {
    char *res_name, *res_class;
} XClassHint;
Display *XOpenDisplay(const char *);
Screen *DefaultScreenOfDisplay(Display *);
int DefaultScreen(Display *);
Window RootWindowOfScreen(Screen *);
Visual *DefaultVisual(Display *, int);
int DefaultDepthOfScreen(Screen *);
Colormap DefaultColormap(Display *, int);
unsigned long WhitePixel(Display *, int);
unsigned long BlackPixel(Display *, int);
XFontStruct *XLoadQueryFont(Display *, const char *);
GC XCreateGC(Display *, Drawable, unsigned long, XGCValues *);
Window XCreateSimpleWindow(Display *, Window, int, int, unsigned int, unsigned int, unsigned int,
                           unsigned long, unsigned long);
int XSelectInput(Display *, Window, long);
int XMapWindow(Display *, Window);
int XUnmapWindow(Display *, Window);
int XDestroyWindow(Display *, Window);
int XClearWindow(Display *, Window);
int XFillRectangle(Display *, Drawable, GC, int, int, unsigned int, unsigned int);
int XSetFillStyle(Display *, GC, int);
int XDrawString(Display *, Drawable, GC, int, int, const char *, int);
int XStringListToTextProperty(char **, int, XTextProperty *);
void XSetWMProperties(Display *, Window, XTextProperty *, XTextProperty *, char **, int,
                      XSizeHints *, XWMHints *, XClassHint *);
Cursor XCreatePixmapCursor(Display *, Pixmap, Pixmap, XColor *, XColor *, unsigned int,
                           unsigned int);
int XDefineCursor(Display *, Window, Cursor);
int XEventsQueued(Display *, int);
int XNextEvent(Display *, XEvent *);
int XSync(Display *, int);
int XSynchronize(Display *, int);
unsigned int XKeysymToKeycode(Display *, KeySym);
KeySym XKeycodeToKeysym(Display *, unsigned int, int);
char *XKeysymToString(KeySym);
KeySym XStringToKeysym(const char *);
int XLookupString(XKeyEvent *, char *, int, KeySym *, void *);
char *XGetDefault(Display *, const char *, const char *);
void XEVIL_RequestQuit(void);
#endif
