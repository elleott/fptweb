/* Included into every program by the Web IDE (emcc -include).  In a browser, sleep() and usleep() would keep the
   page busy for the whole delay : nothing is repainted and the Stop button can not be pressed.  This makes
   them hand control back to the browser instead.  Same code as in FPToolkit_sdl3.c ; FPT_SLEEP_HOOKED stops it
   from being defined twice. */
#ifdef __EMSCRIPTEN__
#ifndef FPT_SLEEP_HOOKED
#define FPT_SLEEP_HOOKED
#include <unistd.h>
#include <emscripten.h>
static inline int FPT_usleep (unsigned int us) { emscripten_sleep((us + 999u) / 1000u) ; return 0 ; }
static inline unsigned int FPT_sleep (unsigned int s) { emscripten_sleep(s * 1000u) ; return 0 ; }
#define usleep FPT_usleep
#define sleep  FPT_sleep
#endif
#endif
