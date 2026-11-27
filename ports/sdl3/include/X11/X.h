#ifndef XEVIL_SDL_X_TYPES_H
#define XEVIL_SDL_X_TYPES_H
/* Only the drawing vocabulary used by XEvil's core. No X server/protocol. */
#define True 1
#define False 0
#define None 0
#define PseudoColor 3
#define StaticColor 2
#define DirectColor 5
#define TrueColor 4
#define CoordModeOrigin 0
#endif
#ifndef XEVIL_SDL_EVENTS
#define XEVIL_SDL_EVENTS
#define KeyPress 2
#define KeyRelease 3
#define ButtonPress 4
#define Expose 12
#define KeyPressMask (1L << 0)
#define KeyReleaseMask (1L << 1)
#define ButtonPressMask (1L << 2)
#define ExposureMask (1L << 15)
#define FillSolid 0
#define FillStippled 2
#define GCForeground (1L << 2)
#define GCBackground (1L << 3)
#define GCFillStyle (1L << 8)
#define GCStipple (1L << 11)
#define GCFont (1L << 14)
#define GCGraphicsExposures (1L << 16)
#define QueuedAfterReading 1
#define Button1 1
#define Button2 2
#define Button3 3
#define NoSymbol 0
#define DoRed 1
#define DoGreen 2
#define DoBlue 4
#define PPosition 4
#define PSize 8
#define PMinSize 16
#define NormalState 1
#define StateHint 2
#define IconPixmapHint 4
#define InputHint 1
#endif
