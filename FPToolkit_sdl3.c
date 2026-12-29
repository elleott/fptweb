// VERSION 106  (SDL3 backend)  derived from VERSION 105  Tues, April 8, 2025

/*
    FPToolkit.c : A simple set of graphical tools.
    Copyright (C) 2018  Ely

    This program is free software: you can redistribute it and/or modify
    it under the terms of the GNU General Public License (version 3)
    as published by the Free Software Foundation.

    This program is distributed in the hope that it will be useful,
    but WITHOUT ANY WARRANTY; without even the implied warranty of
    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
    GNU General Public License for more details.

    You should have received a copy of the GNU General Public License
    along with this program.  If not, see <https://www.gnu.org/licenses/>.
*/


/*
This version (100) fixed a memory leak in
Get_Image_From_File_X  (thanks to Casey Yamamura)

and also cleaned up the business of actually returning
an int if the function was declared to do so
(thanks to Arden Rasmussen).
*/

// version should work in repl...the key
// was to eliminate calls to XSetFont and
// open the display with "MAGIC" instad of "\0"


					    
/* Version 101 :					    

1. supplies simple error messages
   if you try to open a repl window in a linux
   environment or a vice-versa.

2. Provides a function to save the image to a bmp file
   int G_save_to_bmp_file (char *fname)

*/

					    
/*  Version 102 ;
  Fixes a clipping bug in
  Horizontal_Single_Pixel_Line_X
  that was causing filled circles
  that were drawn to the left
  or the right of the window 
  leaving a residue at the left
  or right boundaries.
*/

					    
/*  Version 103 :
  Support for reading an existing bmp file and displaying it :

  int get_dimensions_of_bmp_file (char filename[], int dimensions[2])
  // return 0 if failure, else return 1

  int G_display_bmp_file (char filename[], int xoffset, int yoffset)
  // return 0 if failure, else return 1  
*/


/* Version 104 :
  G_resize_window 
  was eliminated.
  This seemed unused and the underlying X subroutine 
  behaved strangely with some X servers ... if the requested
  window was larger than the display, the back buffer was 
  changed in size on some X servers...not what was intended.

  G_choose_repl_display()
  has also been eliminated
  since repl changed its behavior
*/


/*Version 105:

  void G_hsl(double h, double s, double l)
      for hue/saturation/lightness as an alternative to G_rgb
 
  int G_click_and_save(double x[], double y[])

*/

/* Version 106 :
  The X11 backend was replaced by an SDL3 backend.  The public functions,
  their names, arguments and return values are the same ; only the code
  underneath changed.  Notes for programs that used the X11 version :

  * compile with   cc prog.c -o prog $(pkg-config --cflags --libs sdl3) -lm
    instead of linking -lX11

  * Gi_events / G_events / G_wait_key keep returning X keysyms and the same
    negative codes ( -1 expose, -2 drag, -3 click, -4 window moved/resized,
    -1000 other window event, -3000 nothing waiting )

  * Draw_String_X uses a built in 10x20 bitmap font.  Its glyph shapes are
    stand-ins (see FPT_FONT_INC to supply the real X 10x20 glyphs)

  * XImage, XImagePointer, XGetPixel, XDestroyImage and the XK_ keysym
    constants still exist, but are supplied by this file ;
    do not include <X11/Xlib.h> before it

  * closing the window with the window manager ends the program, as before

  * mouse y coordinates now use the window height in both Handle_Events_X cases
    (the drag case used the buffer height, which was wrong if the window
    had been truncated to fit the screen)
*/

#ifndef FPT876PBNM3521
#define FPT876PBNM3521


#include <stdio.h>
#include <math.h>
#include <stdlib.h> // drand48, atoi
#include <unistd.h> // usleep
#include <time.h> // for the get_time stuff
#include <sys/time.h> 
#include <string.h> // for strlen




//====================================================================
// SDL3 stuff :
//
// The X11 backend was replaced by SDL3 (version 106).  How the pieces map :
//
//   X11                                  SDL3
//   -----------------------------------  ------------------------------------------
//   Display *, XOpenDisplay              SDL_Init(SDL_INIT_VIDEO)
//   Window  XxWindow                     SdlWindow
//   GC XxWindowContext                   SdlWindowRenderer + SdlWindowTexture
//                                        (used only to show the back buffer)
//   Pixmap XxPixmap / XID XxDrawable     SdlPixmap, a CPU SDL_Surface (XRGB8888)
//   GC XxPixmapContext                   SdlPixmapRenderer, a software renderer
//                                        that draws on SdlPixmap
//   XSetForeground (pixel)               SDL_SetRenderDrawColor
//   XCopyArea (pixmap -> window)         SDL_UpdateTexture + SDL_RenderTexture
//                                        + SDL_RenderPresent
//   XPending / XNextEvent                SDL_PollEvent
//
// SdlPixmapRenderer only QUEUES drawing commands.  FPT_Sync_Pixmap() runs the
// queue ; it is called before anything reads or writes the pixels directly
// (Get_Pixel_*, image save/load, the copy to the window) and automatically
// every so often so a long run of single pixel plots cannot pile up commands.
//
// A pixel is 0x00RRGGBB, exactly what the X11 code used, so the color code
// (Set_Color_Rgb_*, Convert_*, G_hsl, bmp support) did not have to change.
//
// Compile with :   cc prog.c -o prog $(pkg-config --cflags --libs sdl3) -lm

#include <SDL3/SDL.h>

#ifdef __EMSCRIPTEN__
// Running in a web browser (emcc ... -sASYNCIFY).  A browser only repaints and
// delivers input while the program hands control back to it, so the loops that
// wait for the user (Gi_wait_click, G_wait_key, ...) and G_display_image have to
// yield.  FPT_Yield() does that ; natively it is nothing.
#include <emscripten.h>
#define FPT_Yield(ms) emscripten_sleep(ms)

// usleep() and sleep() would keep the browser's one thread busy for the whole delay
// (nothing is repainted, no click is heard).  These two hand the thread back instead,
// so   while (1) { draw ; G_display_image() ; usleep(20000) ; }   animates smoothly.
// They are object-like macros so that a declaration of usleep/sleep that shows up
// later (from <unistd.h>) still compiles.  (A web page that compiles your program may
// already have installed the same thing : FPT_SLEEP_HOOKED says so.)
#ifndef FPT_SLEEP_HOOKED
#define FPT_SLEEP_HOOKED
static inline int FPT_usleep (unsigned int us) { emscripten_sleep((us + 999u) / 1000u) ; return 0 ; }
static inline unsigned int FPT_sleep (unsigned int s) { emscripten_sleep(s * 1000u) ; return 0 ; }
#define usleep FPT_usleep
#define sleep  FPT_sleep
#endif

// A saved image (G_save_to_bmp_file, G_save_image_to_file) lands in the browser's
// in-memory file system, where nobody can reach it.  So after saving, the file
// is also handed to the browser as a download.
EM_JS(void, FPT_Js_Download, (const char *name, const unsigned char *data, int len), {
  var bytes = HEAPU8.slice(data, data + len) ;
  var end = HEAPU8.indexOf(0, name) ;
  var fname = new TextDecoder().decode(HEAPU8.subarray(name, end)) ;
  var blob = new Blob([bytes], {type: "application/octet-stream"}) ;
  var a = document.createElement("a") ;
  a.href = URL.createObjectURL(blob) ;
  a.download = fname.split("/").pop() ;
  document.body.appendChild(a) ;
  a.click() ;
  document.body.removeChild(a) ;
  setTimeout(function() { URL.revokeObjectURL(a.href) ; }, 10000) ;
});

static void FPT_Offer_Download (const char *fname)
{
  FILE *fp = fopen(fname, "rb") ;
  long len ;
  unsigned char *buf ;

  if (fp == NULL) return ;
  fseek(fp, 0, SEEK_END) ;  len = ftell(fp) ;  fseek(fp, 0, SEEK_SET) ;
  if (len > 0 && (buf = (unsigned char *)malloc((size_t)len)) != NULL) {
    if (fread(buf, 1, (size_t)len, fp) == (size_t)len) FPT_Js_Download(fname, buf, (int)len) ;
    free(buf) ;
  }
  fclose(fp) ;
}
#else
#define FPT_Yield(ms) ((void)0)
#define FPT_Offer_Download(fname) ((void)0)
#endif



//--------------------------------------------------------------------
// X11 stand-ins.  The public part of the library used a few X11 types
// and constants (XImage, XImagePointer, XDestroyImage, XGetPixel, and the
// XK_ keysyms that Gi_events / G_wait_key return).  They are supplied here
// so programs written against the X11 version keep compiling.

#ifdef _XLIB_H_
#error "FPToolkit now supplies its own XImage : do not include <X11/Xlib.h> before FPToolkit"
#endif

typedef struct _XImage {
    int width, height ;
    int xoffset ;
    int format ;              // 2 == ZPixmap
    char *data ;
    int byte_order ;          // 0 == LSBFirst
    int bitmap_unit ;
    int bitmap_bit_order ;
    int bitmap_pad ;
    int depth ;
    int bytes_per_line ;
    int bits_per_pixel ;
    unsigned long red_mask, green_mask, blue_mask ;
} XImage ;

typedef XImage *XImagePointer ;

XImagePointer Get_ximage_of_display() ;

// X keysym values (from the X Consortium's keysymdef.h) : what Gi_events, G_wait_key
// and friends return for a key press.  Skipped if <X11/keysym.h> was included first.
#ifndef XK_VoidSymbol
#define XK_VoidSymbol 0xffffff
#define XK_space 0x0020
#define XK_exclam 0x0021
#define XK_quotedbl 0x0022
#define XK_numbersign 0x0023
#define XK_dollar 0x0024
#define XK_percent 0x0025
#define XK_ampersand 0x0026
#define XK_apostrophe 0x0027
#define XK_parenleft 0x0028
#define XK_parenright 0x0029
#define XK_asterisk 0x002a
#define XK_plus 0x002b
#define XK_comma 0x002c
#define XK_minus 0x002d
#define XK_period 0x002e
#define XK_slash 0x002f
#define XK_colon 0x003a
#define XK_semicolon 0x003b
#define XK_less 0x003c
#define XK_equal 0x003d
#define XK_greater 0x003e
#define XK_question 0x003f
#define XK_at 0x0040
#define XK_bracketleft 0x005b
#define XK_backslash 0x005c
#define XK_bracketright 0x005d
#define XK_asciicircum 0x005e
#define XK_underscore 0x005f
#define XK_grave 0x0060
#define XK_braceleft 0x007b
#define XK_bar 0x007c
#define XK_braceright 0x007d
#define XK_asciitilde 0x007e
#define XK_0 0x0030
#define XK_1 0x0031
#define XK_2 0x0032
#define XK_3 0x0033
#define XK_4 0x0034
#define XK_5 0x0035
#define XK_6 0x0036
#define XK_7 0x0037
#define XK_8 0x0038
#define XK_9 0x0039
#define XK_A 0x0041
#define XK_B 0x0042
#define XK_C 0x0043
#define XK_D 0x0044
#define XK_E 0x0045
#define XK_F 0x0046
#define XK_G 0x0047
#define XK_H 0x0048
#define XK_I 0x0049
#define XK_J 0x004a
#define XK_K 0x004b
#define XK_L 0x004c
#define XK_M 0x004d
#define XK_N 0x004e
#define XK_O 0x004f
#define XK_P 0x0050
#define XK_Q 0x0051
#define XK_R 0x0052
#define XK_S 0x0053
#define XK_T 0x0054
#define XK_U 0x0055
#define XK_V 0x0056
#define XK_W 0x0057
#define XK_X 0x0058
#define XK_Y 0x0059
#define XK_Z 0x005a
#define XK_a 0x0061
#define XK_b 0x0062
#define XK_c 0x0063
#define XK_d 0x0064
#define XK_e 0x0065
#define XK_f 0x0066
#define XK_g 0x0067
#define XK_h 0x0068
#define XK_i 0x0069
#define XK_j 0x006a
#define XK_k 0x006b
#define XK_l 0x006c
#define XK_m 0x006d
#define XK_n 0x006e
#define XK_o 0x006f
#define XK_p 0x0070
#define XK_q 0x0071
#define XK_r 0x0072
#define XK_s 0x0073
#define XK_t 0x0074
#define XK_u 0x0075
#define XK_v 0x0076
#define XK_w 0x0077
#define XK_x 0x0078
#define XK_y 0x0079
#define XK_z 0x007a
#define XK_BackSpace 0xff08
#define XK_Tab 0xff09
#define XK_ISO_Left_Tab 0xfe20
#define XK_Return 0xff0d
#define XK_Pause 0xff13
#define XK_Scroll_Lock 0xff14
#define XK_Sys_Req 0xff15
#define XK_Escape 0xff1b
#define XK_Delete 0xffff
#define XK_Home 0xff50
#define XK_Left 0xff51
#define XK_Up 0xff52
#define XK_Right 0xff53
#define XK_Down 0xff54
#define XK_Prior 0xff55
#define XK_Page_Up 0xff55
#define XK_Next 0xff56
#define XK_Page_Down 0xff56
#define XK_End 0xff57
#define XK_Begin 0xff58
#define XK_Insert 0xff63
#define XK_Print 0xff61
#define XK_Menu 0xff67
#define XK_Num_Lock 0xff7f
#define XK_Caps_Lock 0xffe5
#define XK_Shift_L 0xffe1
#define XK_Shift_R 0xffe2
#define XK_Control_L 0xffe3
#define XK_Control_R 0xffe4
#define XK_Meta_L 0xffe7
#define XK_Meta_R 0xffe8
#define XK_Alt_L 0xffe9
#define XK_Alt_R 0xffea
#define XK_Super_L 0xffeb
#define XK_Super_R 0xffec
#define XK_KP_Enter 0xff8d
#define XK_KP_Home 0xff95
#define XK_KP_Left 0xff96
#define XK_KP_Up 0xff97
#define XK_KP_Right 0xff98
#define XK_KP_Down 0xff99
#define XK_KP_Prior 0xff9a
#define XK_KP_Page_Up 0xff9a
#define XK_KP_Next 0xff9b
#define XK_KP_Page_Down 0xff9b
#define XK_KP_End 0xff9c
#define XK_KP_Begin 0xff9d
#define XK_KP_Insert 0xff9e
#define XK_KP_Delete 0xff9f
#define XK_KP_Equal 0xffbd
#define XK_KP_Multiply 0xffaa
#define XK_KP_Add 0xffab
#define XK_KP_Separator 0xffac
#define XK_KP_Subtract 0xffad
#define XK_KP_Decimal 0xffae
#define XK_KP_Divide 0xffaf
#define XK_KP_0 0xffb0
#define XK_KP_1 0xffb1
#define XK_KP_2 0xffb2
#define XK_KP_3 0xffb3
#define XK_KP_4 0xffb4
#define XK_KP_5 0xffb5
#define XK_KP_6 0xffb6
#define XK_KP_7 0xffb7
#define XK_KP_8 0xffb8
#define XK_KP_9 0xffb9
#define XK_F1 0xffbe
#define XK_F2 0xffbf
#define XK_F3 0xffc0
#define XK_F4 0xffc1
#define XK_F5 0xffc2
#define XK_F6 0xffc3
#define XK_F7 0xffc4
#define XK_F8 0xffc5
#define XK_F9 0xffc6
#define XK_F10 0xffc7
#define XK_F11 0xffc8
#define XK_F12 0xffc9
#define XK_F13 0xffca
#define XK_F14 0xffcb
#define XK_F15 0xffcc
#define XK_F16 0xffcd
#define XK_F17 0xffce
#define XK_F18 0xffcf
#define XK_F19 0xffd0
#define XK_F20 0xffd1
#define XK_F21 0xffd2
#define XK_F22 0xffd3
#define XK_F23 0xffd4
#define XK_F24 0xffd5
#endif


static unsigned long FPT_XImage_Get_Pixel (XImage *pxim, int x, int y)
// the pixel at (x,y) of an image in "row 0 is the top" order, as 0x00RRGGBB.
// handles the 32 and 24 bits per pixel layouts, either byte order.
{
  const unsigned char *p ;

  p = (const unsigned char *)pxim->data + (size_t)y * pxim->bytes_per_line ;

  if (pxim->bits_per_pixel == 32) {
    p += 4*(size_t)x ;
    if (pxim->byte_order == 0)
      return ((unsigned long)p[2] << 16) | ((unsigned long)p[1] << 8) | p[0] ;
    return ((unsigned long)p[1] << 16) | ((unsigned long)p[2] << 8) | p[3] ;
  }

  if (pxim->bits_per_pixel == 24) {
    p += 3*(size_t)x ;
    if (pxim->byte_order == 0)
      return ((unsigned long)p[2] << 16) | ((unsigned long)p[1] << 8) | p[0] ;
    return ((unsigned long)p[0] << 16) | ((unsigned long)p[1] << 8) | p[2] ;
  }

  return 0 ;
}


static void FPT_Destroy_XImage (XImage *pxim)
// for images obtained from Get_ximage_of_display
{
  if (pxim == NULL) return ;
  free(pxim->data) ;
  free(pxim) ;
}

#ifndef XGetPixel
#define XGetPixel(pxim,x,y) FPT_XImage_Get_Pixel((pxim),(x),(y))
#endif
#ifndef XDestroyImage
#define XDestroyImage(pxim) FPT_Destroy_XImage(pxim)
#endif



//--------------------------------------------------------------------
// the 10 x 20 bitmap font behind Draw_String_X.
// The X11 version asked the X server for its "10x20" font.  There is no such
// server any more, so the glyphs are carried in the program.  The cell size
// is the same (so Font_Pixel_Height_X and String_Pixel_Width_X report the
// same numbers) but the glyph shapes in the table below are stand-ins
// rasterized from DejaVu Sans Mono (Bitstream Vera / DejaVu license,
// https://dejavu-fonts.github.io/License.html).
// To get the original X look, run tools/gen_xfont on a machine that has
// the 10x20 font and compile with -DFPT_FONT_INC='"font10x20.inc"' ; the
// file it writes replaces everything between #else and #endif below.

#ifdef FPT_FONT_INC
#include FPT_FONT_INC
#else
#define FPT_FONT_W 10
#define FPT_FONT_H 20
#define FPT_FONT_ASCENT 16
#define FPT_FONT_NGLYPHS 191
static const unsigned short FPT_font_rows[FPT_FONT_NGLYPHS][FPT_FONT_H] = {
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 32 */
  {0x000,0x000,0x000,0x000,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x000,0x000,0x030,0x030,0x000,0x000,0x000,0x000}, /* 33 */
  {0x000,0x000,0x000,0x000,0x048,0x048,0x048,0x048,0x048,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 34 */
  {0x000,0x000,0x000,0x000,0x000,0x026,0x024,0x024,0x1ff,0x04c,0x048,0x048,0x3fe,0x098,0x090,0x190,0x000,0x000,0x000,0x000}, /* 35 */
  {0x000,0x000,0x000,0x010,0x010,0x078,0x0d4,0x0d0,0x0d0,0x0f0,0x07c,0x01e,0x016,0x016,0x096,0x07c,0x010,0x010,0x010,0x000}, /* 36 */
  {0x000,0x000,0x000,0x000,0x1c0,0x360,0x360,0x360,0x1c6,0x018,0x060,0x18e,0x01b,0x01b,0x01b,0x00e,0x000,0x000,0x000,0x000}, /* 37 */
  {0x000,0x000,0x000,0x000,0x078,0x0c0,0x0c0,0x0c0,0x060,0x0e0,0x0f6,0x1b6,0x1be,0x19c,0x0d8,0x06c,0x000,0x000,0x000,0x000}, /* 38 */
  {0x000,0x000,0x000,0x000,0x020,0x020,0x020,0x020,0x020,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 39 */
  {0x000,0x000,0x000,0x00c,0x008,0x018,0x018,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x018,0x018,0x008,0x00c,0x000,0x000}, /* 40 */
  {0x000,0x000,0x000,0x060,0x020,0x030,0x030,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x030,0x030,0x020,0x060,0x000,0x000}, /* 41 */
  {0x000,0x000,0x000,0x000,0x010,0x010,0x092,0x07c,0x038,0x0d6,0x010,0x010,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 42 */
  {0x000,0x000,0x000,0x000,0x000,0x030,0x030,0x030,0x030,0x3ff,0x3ff,0x030,0x030,0x030,0x030,0x000,0x000,0x000,0x000,0x000}, /* 43 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x030,0x030,0x030,0x060,0x040,0x000,0x000}, /* 44 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x078,0x078,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 45 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x030,0x030,0x030,0x000,0x000,0x000,0x000}, /* 46 */
  {0x000,0x000,0x000,0x000,0x003,0x006,0x006,0x00c,0x00c,0x018,0x018,0x030,0x030,0x060,0x060,0x0c0,0x0c0,0x180,0x000,0x000}, /* 47 */
  {0x000,0x000,0x000,0x000,0x078,0x0cc,0x084,0x186,0x186,0x1b6,0x1b6,0x186,0x186,0x084,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 48 */
  {0x000,0x000,0x000,0x000,0x038,0x0d8,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x0ff,0x000,0x000,0x000,0x000}, /* 49 */
  {0x000,0x000,0x000,0x000,0x0f8,0x18c,0x106,0x006,0x006,0x00e,0x01c,0x038,0x070,0x0e0,0x1c0,0x1fe,0x000,0x000,0x000,0x000}, /* 50 */
  {0x000,0x000,0x000,0x000,0x0f8,0x10c,0x006,0x006,0x00c,0x070,0x00c,0x006,0x006,0x006,0x10c,0x0f8,0x000,0x000,0x000,0x000}, /* 51 */
  {0x000,0x000,0x000,0x000,0x00c,0x01c,0x03c,0x02c,0x04c,0x0cc,0x08c,0x10c,0x1ff,0x00c,0x00c,0x00c,0x000,0x000,0x000,0x000}, /* 52 */
  {0x000,0x000,0x000,0x000,0x0fc,0x0c0,0x0c0,0x0c0,0x0f8,0x08c,0x006,0x006,0x006,0x006,0x10c,0x0f8,0x000,0x000,0x000,0x000}, /* 53 */
  {0x000,0x000,0x000,0x000,0x078,0x0c4,0x0c0,0x180,0x1b8,0x1cc,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 54 */
  {0x000,0x000,0x000,0x000,0x1fe,0x006,0x00c,0x00c,0x00c,0x018,0x018,0x018,0x030,0x030,0x030,0x060,0x000,0x000,0x000,0x000}, /* 55 */
  {0x000,0x000,0x000,0x000,0x078,0x1ce,0x186,0x186,0x0cc,0x078,0x0cc,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 56 */
  {0x000,0x000,0x000,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x0ce,0x076,0x006,0x00c,0x08c,0x078,0x000,0x000,0x000,0x000}, /* 57 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x030,0x030,0x030,0x000,0x000,0x000,0x030,0x030,0x030,0x000,0x000,0x000,0x000}, /* 58 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x030,0x030,0x030,0x000,0x000,0x000,0x030,0x030,0x030,0x060,0x040,0x000,0x000}, /* 59 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x001,0x00f,0x078,0x1c0,0x1c0,0x078,0x00f,0x001,0x000,0x000,0x000,0x000,0x000}, /* 60 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x1ff,0x1ff,0x000,0x000,0x1ff,0x1ff,0x000,0x000,0x000,0x000,0x000,0x000}, /* 61 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x100,0x1e0,0x03c,0x007,0x007,0x03c,0x1e0,0x100,0x000,0x000,0x000,0x000,0x000}, /* 62 */
  {0x000,0x000,0x000,0x000,0x07c,0x086,0x006,0x00e,0x01c,0x038,0x030,0x030,0x030,0x000,0x030,0x030,0x000,0x000,0x000,0x000}, /* 63 */
  {0x000,0x000,0x000,0x000,0x03c,0x04e,0x0c6,0x09e,0x19e,0x1b6,0x1b6,0x1b6,0x1b6,0x1b6,0x19e,0x0de,0x0c0,0x060,0x038,0x000}, /* 64 */
  {0x000,0x000,0x000,0x000,0x030,0x030,0x078,0x078,0x078,0x048,0x0cc,0x0cc,0x0fc,0x0cc,0x186,0x186,0x000,0x000,0x000,0x000}, /* 65 */
  {0x000,0x000,0x000,0x000,0x1f8,0x186,0x186,0x186,0x18e,0x1f8,0x18c,0x186,0x186,0x186,0x18e,0x1f8,0x000,0x000,0x000,0x000}, /* 66 */
  {0x000,0x000,0x000,0x000,0x03c,0x0e2,0x0c0,0x180,0x180,0x180,0x180,0x180,0x180,0x0c0,0x0e2,0x03c,0x000,0x000,0x000,0x000}, /* 67 */
  {0x000,0x000,0x000,0x000,0x1f0,0x18c,0x184,0x186,0x186,0x186,0x186,0x186,0x186,0x18c,0x18c,0x1f0,0x000,0x000,0x000,0x000}, /* 68 */
  {0x000,0x000,0x000,0x000,0x1fe,0x180,0x180,0x180,0x180,0x1fe,0x180,0x180,0x180,0x180,0x180,0x1fe,0x000,0x000,0x000,0x000}, /* 69 */
  {0x000,0x000,0x000,0x000,0x1fe,0x180,0x180,0x180,0x180,0x1fc,0x180,0x180,0x180,0x180,0x180,0x180,0x000,0x000,0x000,0x000}, /* 70 */
  {0x000,0x000,0x000,0x000,0x03c,0x0c2,0x0c0,0x180,0x180,0x180,0x19e,0x186,0x186,0x0c6,0x0c6,0x03c,0x000,0x000,0x000,0x000}, /* 71 */
  {0x000,0x000,0x000,0x000,0x186,0x186,0x186,0x186,0x186,0x1fe,0x186,0x186,0x186,0x186,0x186,0x186,0x000,0x000,0x000,0x000}, /* 72 */
  {0x000,0x000,0x000,0x000,0x1fe,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x1fe,0x000,0x000,0x000,0x000}, /* 73 */
  {0x000,0x000,0x000,0x000,0x07c,0x00c,0x00c,0x00c,0x00c,0x00c,0x00c,0x00c,0x00c,0x00c,0x118,0x0f0,0x000,0x000,0x000,0x000}, /* 74 */
  {0x000,0x000,0x000,0x000,0x183,0x186,0x18c,0x198,0x1b0,0x1f0,0x1f0,0x198,0x19c,0x18e,0x186,0x183,0x000,0x000,0x000,0x000}, /* 75 */
  {0x000,0x000,0x000,0x000,0x180,0x180,0x180,0x180,0x180,0x180,0x180,0x180,0x180,0x180,0x180,0x1fe,0x000,0x000,0x000,0x000}, /* 76 */
  {0x000,0x000,0x000,0x000,0x1ce,0x1ce,0x1ce,0x1ce,0x1b6,0x1b6,0x1b6,0x1b6,0x186,0x186,0x186,0x186,0x000,0x000,0x000,0x000}, /* 77 */
  {0x000,0x000,0x000,0x000,0x1c6,0x1c6,0x1c6,0x1e6,0x1a6,0x1a6,0x196,0x196,0x19e,0x18e,0x18e,0x18e,0x000,0x000,0x000,0x000}, /* 78 */
  {0x000,0x000,0x000,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 79 */
  {0x000,0x000,0x000,0x000,0x1f8,0x18c,0x186,0x186,0x186,0x18c,0x1f8,0x180,0x180,0x180,0x180,0x180,0x000,0x000,0x000,0x000}, /* 80 */
  {0x000,0x000,0x000,0x000,0x078,0x0cc,0x184,0x186,0x186,0x186,0x186,0x186,0x186,0x184,0x0cc,0x078,0x008,0x00c,0x000,0x000}, /* 81 */
  {0x000,0x000,0x000,0x000,0x1f8,0x18c,0x186,0x186,0x186,0x18c,0x1f8,0x18c,0x18c,0x186,0x186,0x183,0x000,0x000,0x000,0x000}, /* 82 */
  {0x000,0x000,0x000,0x000,0x078,0x0c4,0x180,0x180,0x1e0,0x0fc,0x01e,0x006,0x006,0x006,0x18e,0x0f8,0x000,0x000,0x000,0x000}, /* 83 */
  {0x000,0x000,0x000,0x000,0x3ff,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x000,0x000,0x000,0x000}, /* 84 */
  {0x000,0x000,0x000,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 85 */
  {0x000,0x000,0x000,0x000,0x186,0x186,0x0cc,0x0cc,0x0cc,0x0cc,0x078,0x078,0x078,0x078,0x030,0x030,0x000,0x000,0x000,0x000}, /* 86 */
  {0x000,0x000,0x000,0x000,0x303,0x303,0x303,0x1b6,0x1b6,0x1b6,0x1fe,0x1ce,0x1ce,0x1ce,0x0cc,0x084,0x000,0x000,0x000,0x000}, /* 87 */
  {0x000,0x000,0x000,0x000,0x1ce,0x0cc,0x0fc,0x078,0x030,0x030,0x030,0x078,0x078,0x0dc,0x0cc,0x18e,0x000,0x000,0x000,0x000}, /* 88 */
  {0x000,0x000,0x000,0x000,0x387,0x186,0x0cc,0x0cc,0x078,0x078,0x030,0x030,0x030,0x030,0x030,0x030,0x000,0x000,0x000,0x000}, /* 89 */
  {0x000,0x000,0x000,0x000,0x1fe,0x006,0x00c,0x01c,0x018,0x030,0x030,0x060,0x0e0,0x0c0,0x180,0x1fe,0x000,0x000,0x000,0x000}, /* 90 */
  {0x000,0x000,0x000,0x03c,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x03c,0x000,0x000}, /* 91 */
  {0x000,0x000,0x000,0x000,0x180,0x0c0,0x0c0,0x060,0x060,0x030,0x030,0x018,0x018,0x00c,0x00c,0x006,0x006,0x003,0x000,0x000}, /* 92 */
  {0x000,0x000,0x000,0x078,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x078,0x000,0x000}, /* 93 */
  {0x000,0x000,0x000,0x000,0x038,0x028,0x06c,0x0c6,0x183,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 94 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x3ff}, /* 95 */
  {0x000,0x000,0x0c0,0x060,0x030,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 96 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x07c,0x086,0x006,0x07e,0x1c6,0x186,0x186,0x18e,0x0f6,0x000,0x000,0x000,0x000}, /* 97 */
  {0x000,0x000,0x000,0x180,0x180,0x180,0x180,0x1b8,0x1cc,0x186,0x186,0x186,0x186,0x186,0x1cc,0x1b8,0x000,0x000,0x000,0x000}, /* 98 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x078,0x0c4,0x180,0x180,0x180,0x180,0x180,0x0c4,0x078,0x000,0x000,0x000,0x000}, /* 99 */
  {0x000,0x000,0x000,0x006,0x006,0x006,0x006,0x076,0x0ce,0x186,0x186,0x186,0x186,0x186,0x0ce,0x076,0x000,0x000,0x000,0x000}, /* 100 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x078,0x0cc,0x186,0x186,0x1fe,0x180,0x180,0x0c2,0x07c,0x000,0x000,0x000,0x000}, /* 101 */
  {0x000,0x000,0x000,0x01e,0x030,0x030,0x030,0x0fe,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x000,0x000,0x000,0x000}, /* 102 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x076,0x0ce,0x186,0x186,0x186,0x186,0x186,0x0ce,0x076,0x006,0x006,0x08c,0x078}, /* 103 */
  {0x000,0x000,0x000,0x180,0x180,0x180,0x180,0x1bc,0x1ce,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x000,0x000,0x000,0x000}, /* 104 */
  {0x000,0x000,0x000,0x018,0x018,0x000,0x000,0x078,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x0ff,0x000,0x000,0x000,0x000}, /* 105 */
  {0x000,0x000,0x000,0x018,0x018,0x000,0x000,0x0f8,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x0f0}, /* 106 */
  {0x000,0x000,0x000,0x180,0x180,0x180,0x180,0x18e,0x19c,0x1b8,0x1f0,0x1f0,0x1f8,0x198,0x19c,0x18e,0x000,0x000,0x000,0x000}, /* 107 */
  {0x000,0x000,0x000,0x1f0,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x01e,0x000,0x000,0x000,0x000}, /* 108 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x1ec,0x1b6,0x1b6,0x1b6,0x1b6,0x1b6,0x1b6,0x1b6,0x1b6,0x000,0x000,0x000,0x000}, /* 109 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x1bc,0x1ce,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x000,0x000,0x000,0x000}, /* 110 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 111 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x1b8,0x1cc,0x186,0x186,0x186,0x186,0x186,0x1cc,0x1b8,0x180,0x180,0x180,0x180}, /* 112 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x076,0x0ce,0x186,0x186,0x186,0x186,0x186,0x0ce,0x076,0x006,0x006,0x006,0x006}, /* 113 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x06e,0x071,0x070,0x060,0x060,0x060,0x060,0x060,0x060,0x000,0x000,0x000,0x000}, /* 114 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x07c,0x182,0x180,0x1f8,0x0fe,0x00e,0x006,0x106,0x0f8,0x000,0x000,0x000,0x000}, /* 115 */
  {0x000,0x000,0x000,0x000,0x030,0x030,0x030,0x0fe,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x01e,0x000,0x000,0x000,0x000}, /* 116 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x1ce,0x0f6,0x000,0x000,0x000,0x000}, /* 117 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x186,0x0cc,0x0cc,0x0cc,0x078,0x078,0x078,0x030,0x030,0x000,0x000,0x000,0x000}, /* 118 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x303,0x303,0x186,0x1b6,0x1b6,0x1b6,0x0cc,0x0cc,0x0cc,0x000,0x000,0x000,0x000}, /* 119 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x1ce,0x0fc,0x078,0x030,0x030,0x078,0x078,0x0cc,0x1ce,0x000,0x000,0x000,0x000}, /* 120 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x186,0x0ce,0x0cc,0x0cc,0x07c,0x078,0x078,0x038,0x030,0x030,0x070,0x060,0x0c0}, /* 121 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x1fe,0x00e,0x01c,0x038,0x030,0x060,0x0e0,0x1c0,0x1fe,0x000,0x000,0x000,0x000}, /* 122 */
  {0x000,0x000,0x000,0x01c,0x030,0x030,0x030,0x030,0x030,0x030,0x1c0,0x070,0x030,0x030,0x030,0x030,0x030,0x030,0x01c,0x000}, /* 123 */
  {0x000,0x000,0x000,0x020,0x020,0x020,0x020,0x020,0x020,0x020,0x020,0x020,0x020,0x020,0x020,0x020,0x020,0x020,0x020,0x020}, /* 124 */
  {0x000,0x000,0x000,0x0e0,0x030,0x030,0x030,0x030,0x030,0x030,0x00e,0x038,0x030,0x030,0x030,0x030,0x030,0x030,0x0e0,0x000}, /* 125 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x0f1,0x1ff,0x10e,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 126 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 160 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x030,0x030,0x000,0x000,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x000}, /* 161 */
  {0x000,0x000,0x000,0x000,0x000,0x010,0x010,0x078,0x0d4,0x190,0x190,0x190,0x190,0x190,0x0d4,0x078,0x010,0x010,0x010,0x000}, /* 162 */
  {0x000,0x000,0x000,0x000,0x01c,0x032,0x060,0x060,0x060,0x060,0x1fc,0x060,0x060,0x060,0x060,0x1fe,0x000,0x000,0x000,0x000}, /* 163 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x081,0x07e,0x066,0x042,0x042,0x066,0x07e,0x081,0x000,0x000,0x000,0x000,0x000}, /* 164 */
  {0x000,0x000,0x000,0x000,0x387,0x186,0x0cc,0x0c8,0x1fe,0x030,0x030,0x1fe,0x030,0x030,0x030,0x030,0x000,0x000,0x000,0x000}, /* 165 */
  {0x000,0x000,0x000,0x000,0x020,0x020,0x020,0x020,0x020,0x020,0x000,0x000,0x020,0x020,0x020,0x020,0x020,0x020,0x000,0x000}, /* 166 */
  {0x000,0x000,0x000,0x000,0x03c,0x060,0x060,0x020,0x078,0x0cc,0x0c6,0x0c6,0x066,0x03c,0x008,0x00c,0x00c,0x078,0x000,0x000}, /* 167 */
  {0x000,0x000,0x000,0x066,0x066,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 168 */
  {0x000,0x000,0x000,0x000,0x000,0x078,0x186,0x17a,0x2c1,0x281,0x281,0x2c1,0x17a,0x186,0x078,0x000,0x000,0x000,0x000,0x000}, /* 169 */
  {0x000,0x000,0x000,0x000,0x078,0x004,0x004,0x07c,0x084,0x08c,0x074,0x000,0x0fc,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 170 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x022,0x066,0x0cc,0x198,0x198,0x0cc,0x066,0x022,0x000,0x000,0x000,0x000,0x000}, /* 171 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x1ff,0x1ff,0x003,0x003,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 172 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x078,0x078,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 173 */
  {0x000,0x000,0x000,0x000,0x000,0x078,0x186,0x17a,0x249,0x271,0x251,0x249,0x14e,0x186,0x078,0x000,0x000,0x000,0x000,0x000}, /* 174 */
  {0x000,0x000,0x000,0x07c,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 175 */
  {0x000,0x000,0x000,0x000,0x070,0x088,0x088,0x088,0x070,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 176 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x030,0x030,0x030,0x3ff,0x3ff,0x030,0x030,0x030,0x3ff,0x3ff,0x000,0x000,0x000,0x000}, /* 177 */
  {0x000,0x000,0x000,0x000,0x078,0x004,0x004,0x008,0x010,0x020,0x07c,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 178 */
  {0x000,0x000,0x000,0x000,0x078,0x004,0x004,0x038,0x004,0x004,0x078,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 179 */
  {0x000,0x000,0x00c,0x018,0x030,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 180 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x1ce,0x1ff,0x180,0x180,0x180,0x180}, /* 181 */
  {0x000,0x000,0x000,0x000,0x07e,0x0f2,0x1f2,0x1f2,0x1f2,0x0f2,0x072,0x012,0x012,0x012,0x012,0x012,0x012,0x012,0x000,0x000}, /* 182 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x030,0x030,0x030,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 183 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x008,0x008,0x038,0x000}, /* 184 */
  {0x000,0x000,0x000,0x000,0x070,0x010,0x010,0x010,0x010,0x010,0x07c,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 185 */
  {0x000,0x000,0x000,0x000,0x078,0x0cc,0x084,0x084,0x084,0x0cc,0x078,0x000,0x0fc,0x000,0x000,0x000,0x000,0x000,0x000,0x000}, /* 186 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x088,0x0cc,0x066,0x033,0x033,0x066,0x0cc,0x088,0x000,0x000,0x000,0x000,0x000}, /* 187 */
  {0x000,0x000,0x000,0x1c0,0x040,0x040,0x040,0x040,0x040,0x1f6,0x0f8,0x300,0x00c,0x00c,0x014,0x024,0x03e,0x004,0x004,0x000}, /* 188 */
  {0x000,0x000,0x000,0x1c0,0x040,0x040,0x040,0x040,0x040,0x1f6,0x0f8,0x300,0x01e,0x001,0x001,0x002,0x004,0x008,0x01f,0x000}, /* 189 */
  {0x000,0x000,0x000,0x1e0,0x010,0x010,0x0e0,0x010,0x010,0x1e6,0x0f8,0x300,0x00c,0x00c,0x014,0x024,0x03e,0x004,0x004,0x000}, /* 190 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x018,0x018,0x000,0x018,0x018,0x018,0x038,0x030,0x060,0x0e0,0x0c0,0x0c2,0x07c}, /* 191 */
  {0x000,0x060,0x030,0x000,0x030,0x030,0x078,0x078,0x078,0x048,0x0cc,0x0cc,0x0fc,0x0cc,0x186,0x186,0x000,0x000,0x000,0x000}, /* 192 */
  {0x000,0x018,0x030,0x000,0x030,0x030,0x078,0x078,0x078,0x048,0x0cc,0x0cc,0x0fc,0x0cc,0x186,0x186,0x000,0x000,0x000,0x000}, /* 193 */
  {0x000,0x030,0x048,0x000,0x030,0x030,0x078,0x078,0x078,0x048,0x0cc,0x0cc,0x0fc,0x0cc,0x186,0x186,0x000,0x000,0x000,0x000}, /* 194 */
  {0x000,0x068,0x058,0x000,0x030,0x030,0x078,0x078,0x078,0x048,0x0cc,0x0cc,0x0fc,0x0cc,0x186,0x186,0x000,0x000,0x000,0x000}, /* 195 */
  {0x0cc,0x0cc,0x000,0x000,0x030,0x030,0x078,0x078,0x078,0x048,0x0cc,0x0cc,0x0fc,0x0cc,0x186,0x186,0x000,0x000,0x000,0x000}, /* 196 */
  {0x030,0x048,0x048,0x048,0x030,0x030,0x078,0x078,0x078,0x048,0x0cc,0x0cc,0x0fc,0x0cc,0x186,0x186,0x000,0x000,0x000,0x000}, /* 197 */
  {0x000,0x000,0x000,0x000,0x07f,0x078,0x078,0x0d8,0x0d8,0x0df,0x1d8,0x198,0x1f8,0x198,0x318,0x31f,0x000,0x000,0x000,0x000}, /* 198 */
  {0x000,0x000,0x000,0x000,0x03c,0x0e2,0x0c0,0x180,0x180,0x180,0x180,0x180,0x180,0x0c0,0x0e2,0x03c,0x004,0x004,0x01c,0x000}, /* 199 */
  {0x000,0x060,0x030,0x000,0x1fe,0x180,0x180,0x180,0x180,0x1fe,0x180,0x180,0x180,0x180,0x180,0x1fe,0x000,0x000,0x000,0x000}, /* 200 */
  {0x000,0x018,0x030,0x000,0x1fe,0x180,0x180,0x180,0x180,0x1fe,0x180,0x180,0x180,0x180,0x180,0x1fe,0x000,0x000,0x000,0x000}, /* 201 */
  {0x000,0x038,0x06c,0x000,0x1fe,0x180,0x180,0x180,0x180,0x1fe,0x180,0x180,0x180,0x180,0x180,0x1fe,0x000,0x000,0x000,0x000}, /* 202 */
  {0x066,0x066,0x000,0x000,0x1fe,0x180,0x180,0x180,0x180,0x1fe,0x180,0x180,0x180,0x180,0x180,0x1fe,0x000,0x000,0x000,0x000}, /* 203 */
  {0x000,0x060,0x030,0x000,0x1fe,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x1fe,0x000,0x000,0x000,0x000}, /* 204 */
  {0x000,0x018,0x030,0x000,0x1fe,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x1fe,0x000,0x000,0x000,0x000}, /* 205 */
  {0x000,0x030,0x048,0x000,0x1fe,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x1fe,0x000,0x000,0x000,0x000}, /* 206 */
  {0x0cc,0x0cc,0x000,0x000,0x1fe,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x030,0x1fe,0x000,0x000,0x000,0x000}, /* 207 */
  {0x000,0x000,0x000,0x000,0x1f0,0x18c,0x184,0x186,0x186,0x3e6,0x186,0x186,0x186,0x184,0x18c,0x1f0,0x000,0x000,0x000,0x000}, /* 208 */
  {0x000,0x068,0x058,0x000,0x1c6,0x1c6,0x1c6,0x1e6,0x1a6,0x1a6,0x196,0x196,0x19e,0x18e,0x18e,0x18e,0x000,0x000,0x000,0x000}, /* 209 */
  {0x000,0x060,0x030,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 210 */
  {0x000,0x018,0x030,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 211 */
  {0x000,0x030,0x048,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 212 */
  {0x000,0x068,0x058,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 213 */
  {0x0cc,0x0cc,0x000,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 214 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x186,0x1ce,0x0fc,0x078,0x078,0x0fc,0x1ce,0x084,0x000,0x000,0x000,0x000,0x000}, /* 215 */
  {0x000,0x000,0x000,0x07a,0x0ce,0x18c,0x18e,0x196,0x196,0x1a6,0x1a6,0x1c6,0x186,0x1cc,0x378,0x000,0x000,0x000,0x000,0x000}, /* 216 */
  {0x000,0x060,0x030,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 217 */
  {0x000,0x018,0x030,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 218 */
  {0x000,0x030,0x048,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 219 */
  {0x0cc,0x0cc,0x000,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 220 */
  {0x000,0x018,0x030,0x000,0x387,0x186,0x0cc,0x0cc,0x078,0x078,0x030,0x030,0x030,0x030,0x030,0x030,0x000,0x000,0x000,0x000}, /* 221 */
  {0x000,0x000,0x000,0x000,0x180,0x180,0x1f8,0x18e,0x186,0x186,0x186,0x18e,0x1f8,0x180,0x180,0x180,0x000,0x000,0x000,0x000}, /* 222 */
  {0x000,0x000,0x000,0x0f8,0x18c,0x18c,0x198,0x1b0,0x1b0,0x1b0,0x198,0x18c,0x186,0x186,0x1a6,0x19c,0x000,0x000,0x000,0x000}, /* 223 */
  {0x000,0x000,0x0c0,0x060,0x030,0x000,0x000,0x07c,0x086,0x006,0x07e,0x1c6,0x186,0x186,0x18e,0x0f6,0x000,0x000,0x000,0x000}, /* 224 */
  {0x000,0x000,0x00c,0x018,0x030,0x000,0x000,0x07c,0x086,0x006,0x07e,0x1c6,0x186,0x186,0x18e,0x0f6,0x000,0x000,0x000,0x000}, /* 225 */
  {0x000,0x000,0x020,0x050,0x088,0x000,0x000,0x07c,0x086,0x006,0x07e,0x1c6,0x186,0x186,0x18e,0x0f6,0x000,0x000,0x000,0x000}, /* 226 */
  {0x000,0x000,0x000,0x0e8,0x0b8,0x000,0x000,0x07c,0x086,0x006,0x07e,0x1c6,0x186,0x186,0x18e,0x0f6,0x000,0x000,0x000,0x000}, /* 227 */
  {0x000,0x000,0x000,0x066,0x066,0x000,0x000,0x07c,0x086,0x006,0x07e,0x1c6,0x186,0x186,0x18e,0x0f6,0x000,0x000,0x000,0x000}, /* 228 */
  {0x000,0x038,0x044,0x044,0x044,0x038,0x000,0x07c,0x086,0x006,0x07e,0x1c6,0x186,0x186,0x18e,0x0f6,0x000,0x000,0x000,0x000}, /* 229 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x0fc,0x036,0x036,0x036,0x0fe,0x1b0,0x1b0,0x1b0,0x0fe,0x000,0x000,0x000,0x000}, /* 230 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x078,0x0c4,0x180,0x180,0x180,0x180,0x180,0x0c4,0x078,0x004,0x004,0x01c,0x000}, /* 231 */
  {0x000,0x000,0x0c0,0x060,0x030,0x000,0x000,0x078,0x0cc,0x186,0x186,0x1fe,0x180,0x180,0x0c2,0x07c,0x000,0x000,0x000,0x000}, /* 232 */
  {0x000,0x000,0x00c,0x018,0x030,0x000,0x000,0x078,0x0cc,0x186,0x186,0x1fe,0x180,0x180,0x0c2,0x07c,0x000,0x000,0x000,0x000}, /* 233 */
  {0x000,0x000,0x020,0x050,0x088,0x000,0x000,0x078,0x0cc,0x186,0x186,0x1fe,0x180,0x180,0x0c2,0x07c,0x000,0x000,0x000,0x000}, /* 234 */
  {0x000,0x000,0x000,0x066,0x066,0x000,0x000,0x078,0x0cc,0x186,0x186,0x1fe,0x180,0x180,0x0c2,0x07c,0x000,0x000,0x000,0x000}, /* 235 */
  {0x000,0x000,0x0c0,0x060,0x030,0x000,0x000,0x078,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x0ff,0x000,0x000,0x000,0x000}, /* 236 */
  {0x000,0x000,0x00c,0x018,0x030,0x000,0x000,0x078,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x0ff,0x000,0x000,0x000,0x000}, /* 237 */
  {0x000,0x000,0x020,0x050,0x088,0x000,0x000,0x078,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x0ff,0x000,0x000,0x000,0x000}, /* 238 */
  {0x000,0x000,0x000,0x066,0x066,0x000,0x000,0x078,0x018,0x018,0x018,0x018,0x018,0x018,0x018,0x0ff,0x000,0x000,0x000,0x000}, /* 239 */
  {0x000,0x000,0x000,0x0e0,0x078,0x0f0,0x038,0x07c,0x0cc,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 240 */
  {0x000,0x000,0x000,0x0e8,0x0b8,0x000,0x000,0x1bc,0x1ce,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x000,0x000,0x000,0x000}, /* 241 */
  {0x000,0x000,0x0c0,0x060,0x030,0x000,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 242 */
  {0x000,0x000,0x00c,0x018,0x030,0x000,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 243 */
  {0x000,0x000,0x030,0x030,0x048,0x000,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 244 */
  {0x000,0x000,0x000,0x068,0x058,0x000,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 245 */
  {0x000,0x000,0x000,0x0cc,0x0cc,0x000,0x000,0x078,0x0cc,0x186,0x186,0x186,0x186,0x186,0x0cc,0x078,0x000,0x000,0x000,0x000}, /* 246 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x030,0x030,0x000,0x1fe,0x1fe,0x000,0x030,0x030,0x000,0x000,0x000,0x000,0x000,0x000}, /* 247 */
  {0x000,0x000,0x000,0x000,0x000,0x000,0x000,0x07a,0x0cc,0x18e,0x196,0x1b6,0x1a6,0x1c6,0x0cc,0x178,0x000,0x000,0x000,0x000}, /* 248 */
  {0x000,0x000,0x0c0,0x060,0x030,0x000,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x1ce,0x0f6,0x000,0x000,0x000,0x000}, /* 249 */
  {0x000,0x000,0x00c,0x018,0x030,0x000,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x1ce,0x0f6,0x000,0x000,0x000,0x000}, /* 250 */
  {0x000,0x000,0x030,0x030,0x048,0x000,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x1ce,0x0f6,0x000,0x000,0x000,0x000}, /* 251 */
  {0x000,0x000,0x000,0x0cc,0x0cc,0x000,0x000,0x186,0x186,0x186,0x186,0x186,0x186,0x186,0x1ce,0x0f6,0x000,0x000,0x000,0x000}, /* 252 */
  {0x000,0x000,0x00c,0x018,0x030,0x000,0x000,0x186,0x0ce,0x0cc,0x0cc,0x07c,0x078,0x078,0x038,0x030,0x030,0x070,0x060,0x0c0}, /* 253 */
  {0x000,0x000,0x000,0x180,0x180,0x180,0x180,0x1b8,0x1cc,0x186,0x186,0x186,0x186,0x186,0x1cc,0x1b8,0x180,0x180,0x180,0x180}, /* 254 */
  {0x000,0x000,0x000,0x066,0x066,0x000,0x000,0x186,0x0ce,0x0cc,0x0cc,0x07c,0x078,0x078,0x038,0x030,0x030,0x070,0x060,0x0c0}, /* 255 */
} ;
#endif

static int FPT_Glyph_Index (unsigned char c)
// glyphs are stored for 32..126 and 160..255 ; -1 means nothing is drawn
{
  if (c >= 32 && c <= 126) return c - 32 ;
  if (c >= 160)            return c - 160 + 95 ;
  return -1 ;
}



//--------------------------------------------------------------------
// state

static int Xx_Win_width ;
static int Xx_Win_height ;
static int Xx_Pix_width ;
static int Xx_Pix_height ;

static SDL_Window   *SdlWindow ;          // was XxWindow
static SDL_Renderer *SdlWindowRenderer ;  // was XxWindowContext : only shows the buffer
static SDL_Texture  *SdlWindowTexture ;   //   streaming texture the buffer is copied through
static SDL_Surface  *SdlPixmap ;          // was XxPixmap / XxDrawable
static SDL_Renderer *SdlPixmapRenderer ;  // was XxPixmapContext : draws on SdlPixmap

static int Current_Red_Int ;
static int Current_Green_Int ;
static int Current_Blue_Int ;
static unsigned long int Current_Color_Pixel ;
static unsigned long int Last_Clear_Buffer_Pixel ;

static int Fpt_Queued_Draws = 0 ;
#define FPT_QUEUE_LIMIT 8192

int Set_Color_Rgb_X (int r, int g, int b) ;



//--------------------------------------------------------------------
// drawing helpers.  They take X style coordinates : (0,0) is the TOP left
// pixel of the back buffer.  The public functions below do the same
// "Xx_Pix_height - 1 - y" flip the X11 code did.

typedef struct { int x ; int y ; } FPT_Point ;


static void FPT_Sync_Pixmap (void)
// run every queued drawing command so SdlPixmap->pixels is up to date
{
  if (SdlPixmapRenderer != NULL) SDL_FlushRenderer(SdlPixmapRenderer) ;
  Fpt_Queued_Draws = 0 ;
}


static void FPT_Note_Queued (int n)
{
  Fpt_Queued_Draws += n ;
  if (Fpt_Queued_Draws >= FPT_QUEUE_LIMIT) FPT_Sync_Pixmap() ;
}


static Uint32 FPT_Read_Pixmap_Pixel (int x, int row)
// 0x00RRGGBB of an in range pixel ; the queue must have been synced
{
  const Uint8 *line = (const Uint8 *)SdlPixmap->pixels + (size_t)row * SdlPixmap->pitch ;
  return ((const Uint32 *)line)[x] & 0x00ffffff ;
}


static void FPT_Draw_Point (int x, int y)
{
  if (x < 0 || y < 0 || x >= Xx_Pix_width || y >= Xx_Pix_height) return ;
  SDL_RenderPoint(SdlPixmapRenderer, (float)x, (float)y) ;
  FPT_Note_Queued(1) ;
}


static void FPT_Draw_Clipped_Line (int x1, int y1, int x2, int y2)
// A line with an end point outside the buffer.  X11 draws exactly the pixels of
// the whole, unclipped line and merely leaves out the ones that fall outside.
// SDL_RenderLine would instead clip first and then re-run Bresenham from the
// new end points, which moves some pixels by one.  So the pixels are computed
// here from the plain Bresenham formula : pixel i along the long axis sits
// round(i * short / long) along the short axis, a tie going to the larger
// step.  That is the same pixel set SDL_RenderLine and XDrawLine produce for
// a line that is not clipped.
{
  long long dx = (long long)x2 - x1 ;
  long long dy = (long long)y2 - y1 ;
  long long adx = dx < 0 ? -dx : dx ;
  long long ady = dy < 0 ? -dy : dy ;
  int sx = dx < 0 ? -1 : 1 ;
  int sy = dy < 0 ? -1 : 1 ;
  long long n, i, ia, ib, r ;
  SDL_FPoint pts[256] ;
  int np = 0 ;
  int x, y ;

  if (adx >= ady) {
    // x is the long axis ; only the steps whose x is on the buffer matter
    n = adx ;
    ia = 0 ;  ib = n ;
    if (sx > 0) { if (ia < -(long long)x1) ia = -(long long)x1 ;
                  if (ib > (long long)Xx_Pix_width - 1 - x1) ib = (long long)Xx_Pix_width - 1 - x1 ; }
    else        { if (ia < (long long)x1 - (Xx_Pix_width - 1)) ia = (long long)x1 - (Xx_Pix_width - 1) ;
                  if (ib > x1) ib = x1 ; }
    for (i = ia ; i <= ib ; i++) {
      r = (n == 0) ? 0 : (2*i*ady + adx) / (2*adx) ;
      x = x1 + sx*(int)i ;
      y = (int)(y1 + sy*r) ;
      if (y < 0 || y >= Xx_Pix_height) continue ;
      pts[np].x = (float)x ;  pts[np].y = (float)y ;
      if (++np == 256) { SDL_RenderPoints(SdlPixmapRenderer, pts, np) ;  FPT_Note_Queued(np) ;  np = 0 ; }
    }
  } else {
    // y is the long axis
    n = ady ;
    ia = 0 ;  ib = n ;
    if (sy > 0) { if (ia < -(long long)y1) ia = -(long long)y1 ;
                  if (ib > (long long)Xx_Pix_height - 1 - y1) ib = (long long)Xx_Pix_height - 1 - y1 ; }
    else        { if (ia < (long long)y1 - (Xx_Pix_height - 1)) ia = (long long)y1 - (Xx_Pix_height - 1) ;
                  if (ib > y1) ib = y1 ; }
    for (i = ia ; i <= ib ; i++) {
      r = (2*i*adx + ady) / (2*ady) ;
      y = y1 + sy*(int)i ;
      x = (int)(x1 + sx*r) ;
      if (x < 0 || x >= Xx_Pix_width) continue ;
      pts[np].x = (float)x ;  pts[np].y = (float)y ;
      if (++np == 256) { SDL_RenderPoints(SdlPixmapRenderer, pts, np) ;  FPT_Note_Queued(np) ;  np = 0 ; }
    }
  }

  if (np > 0) { SDL_RenderPoints(SdlPixmapRenderer, pts, np) ;  FPT_Note_Queued(np) ; }
}


static void FPT_Draw_Line (int x1, int y1, int x2, int y2)
// both end points are drawn, like XDrawLine
{
  if (x1 >= 0 && x1 < Xx_Pix_width && x2 >= 0 && x2 < Xx_Pix_width &&
      y1 >= 0 && y1 < Xx_Pix_height && y2 >= 0 && y2 < Xx_Pix_height) {
    SDL_RenderLine(SdlPixmapRenderer, (float)x1, (float)y1, (float)x2, (float)y2) ;
    FPT_Note_Queued(1) ;
  } else {
    FPT_Draw_Clipped_Line(x1, y1, x2, y2) ;
  }
}


static void FPT_Draw_Lines (const FPT_Point *p, int n)
// open polyline through the n points, like XDrawLines
{
  int k ;

  // one segment at a time, so a segment that leaves the buffer is
  // drawn by FPT_Draw_Line's exact clipping
  for (k = 0 ; k + 1 < n && k < 999 ; k++) {
    FPT_Draw_Line(p[k].x, p[k].y, p[k + 1].x, p[k + 1].y) ;
  }
}


static void FPT_Fill_Direct (int x, int y, int w, int h)
// Store the current pen color straight into the back buffer pixels, clipped to
// the buffer.  SdlPixmap->pixels has to be up to date (FPT_Sync_Pixmap), or this
// would be overdrawn later by older, still queued commands.
{
  Uint32 color = (Uint32)Current_Color_Pixel ;
  long long xe = (long long)x + w ;
  long long ye = (long long)y + h ;
  long long r, c ;

  if (w <= 0 || h <= 0) return ;
  if (x < 0) x = 0 ;
  if (y < 0) y = 0 ;
  if (xe > Xx_Pix_width)  xe = Xx_Pix_width ;
  if (ye > Xx_Pix_height) ye = Xx_Pix_height ;
  if (xe <= x || ye <= y) return ;

  for (r = y ; r < ye ; r++) {
    Uint32 *p = (Uint32 *)((Uint8 *)SdlPixmap->pixels + (size_t)r * SdlPixmap->pitch) ;
    for (c = x ; c < xe ; c++) p[c] = color ;
  }
}


// SDL_RenderFillRect hands every row wider than 63 bytes to SDL's SSE routine,
// which uses non temporal stores : slow (30 times) for the small and medium
// rectangles typical here.  From this width on we fill the pixels ourselves.
#define FPT_DIRECT_FILL_MIN_W 16

static void FPT_Fill_Rect (int x, int y, int w, int h)
// like XFillRectangle : covers columns x .. x+w-1 and rows y .. y+h-1
{
  SDL_FRect r ;

  if (w <= 0 || h <= 0) return ;

  if (w >= FPT_DIRECT_FILL_MIN_W) {
    FPT_Sync_Pixmap() ;
    FPT_Fill_Direct(x, y, w, h) ;
    return ;
  }

  r.x = (float)x ;  r.y = (float)y ;  r.w = (float)w ;  r.h = (float)h ;
  SDL_RenderFillRect(SdlPixmapRenderer, &r) ;
  FPT_Note_Queued(1) ;
}


static long long FPT_Ceil_Div (long long a, long long b)
// ceil(a/b) for b > 0
{
  if (a >= 0) return (a + b - 1) / b ;
  return -((-a) / b) ;
}


static void FPT_Fill_Polygon (const FPT_Point *p, int n)
// Even-odd scan conversion with the X11 pixel rules, so results match
// XFillPolygon : a scan line passes through pixel CENTERS, a pixel is inside
// if its center is inside, an edge owns its top end but not its bottom end, and
// on a tie the left edge owns the pixel and the right edge does not.
// (SDL has no polygon fill, and SDL_RenderGeometry follows different rules.)
{
  typedef struct { int x1, y1, x2, y2 ; } Edge ;   // always y1 < y2
  Edge e[1000] ;
  int cross[1000] ;
  int ne, nc, k, j, y, ymin, ymax, xl, xr, t ;
  long long num ;

  if (n < 3) return ;
  if (n > 1000) n = 1000 ;

  FPT_Sync_Pixmap() ;                          // the spans are stored straight into the pixels

  ne = 0 ;
  ymin = ymax = p[0].y ;
  for (k = 0 ; k < n ; k++) {
    const FPT_Point *a = &p[k] ;
    const FPT_Point *b = &p[(k + 1) % n] ;

    if (a->y < ymin) ymin = a->y ;
    if (a->y > ymax) ymax = a->y ;
    if (a->y == b->y) continue ;               // horizontal edges own no scan line

    if (a->y < b->y) { e[ne].x1 = a->x ; e[ne].y1 = a->y ; e[ne].x2 = b->x ; e[ne].y2 = b->y ; }
    else             { e[ne].x1 = b->x ; e[ne].y1 = b->y ; e[ne].x2 = a->x ; e[ne].y2 = a->y ; }
    ne++ ;
  }

  ymax = ymax - 1 ;                            // last scan line : bottom end is not owned
  if (ymin < 0) ymin = 0 ;
  if (ymax > Xx_Pix_height - 1) ymax = Xx_Pix_height - 1 ;

  for (y = ymin ; y <= ymax ; y++) {

    nc = 0 ;
    for (k = 0 ; k < ne ; k++) {
      if (y < e[k].y1 || y >= e[k].y2) continue ;
      num = (long long)e[k].x1 * (e[k].y2 - e[k].y1)
          + (long long)(y - e[k].y1) * (e[k].x2 - e[k].x1) ;
      cross[nc++] = (int)FPT_Ceil_Div(num, e[k].y2 - e[k].y1) ;
    }

    for (k = 1 ; k < nc ; k++) {               // insertion sort
      t = cross[k] ;
      for (j = k - 1 ; j >= 0 && cross[j] > t ; j--) cross[j + 1] = cross[j] ;
      cross[j + 1] = t ;
    }

    for (k = 0 ; k + 1 < nc ; k += 2) {        // pixels cross[k] .. cross[k+1]-1
      xl = cross[k] ;
      xr = cross[k + 1] ;
      if (xl < 0) xl = 0 ;
      if (xr > Xx_Pix_width) xr = Xx_Pix_width ;
      if (xr > xl) FPT_Fill_Direct(xl, y, xr - xl, 1) ;
    }
  }
}


static int FPT_Put_XImage (XImage *pxim, int srcx, int srcy,
                           int destx, int desty, int w, int h)
// like XPutImage : copy the w x h block of pxim whose top left is (srcx,srcy)
// to (destx,desty) of the back buffer.  Anything falling outside is clipped.
// return 1 if successful else 0
{
  SDL_Surface *block ;
  SDL_Rect src, dst ;
  int i, j, ok ;

  if (w <= 0 || h <= 0) return 0 ;
  if (pxim->data == NULL || (pxim->bits_per_pixel != 32 && pxim->bits_per_pixel != 24)) {
    printf("Image has %d bits per pixel ; only 24 and 32 are supported\n",
                                                          pxim->bits_per_pixel) ;
    return 0 ;
  }
  if (srcx < 0 || srcy < 0 || srcx + w > pxim->width || srcy + h > pxim->height) return 0 ;

  block = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_XRGB8888) ;
  if (block == NULL) return 0 ;

  for (j = 0 ; j < h ; j++) {
    Uint32 *line = (Uint32 *)((Uint8 *)block->pixels + (size_t)j * block->pitch) ;
    for (i = 0 ; i < w ; i++) {
      line[i] = (Uint32)FPT_XImage_Get_Pixel(pxim, srcx + i, srcy + j) ;
    }
  }

  src.x = 0 ;  src.y = 0 ;  src.w = w ;  src.h = h ;
  dst.x = destx ;  dst.y = desty ;  dst.w = w ;  dst.h = h ;

  FPT_Sync_Pixmap() ;                  // queued drawing has to land before the blit
  ok = SDL_BlitSurface(block, &src, SdlPixmap, &dst) ;
  SDL_DestroySurface(block) ;

  return ok ? 1 : 0 ;
}








int Clear_Buffer_X()
{
   // SDL_RenderClear paints the whole buffer with the current pen color,
   // which is what XFillRectangle with the pen GC did
   SDL_RenderClear(SdlPixmapRenderer) ;
   FPT_Note_Queued(1) ;
   Last_Clear_Buffer_Pixel = Current_Color_Pixel ;

   return 1 ;
}




int Copy_Buffer_X()
{
   // the window shows the BOTTOM Xx_Win_height rows of the buffer (the
   // old XCopyArea started at row Xx_Pix_height - Xx_Win_height)
   const Uint8 *src ;

   FPT_Sync_Pixmap() ;

   src = (const Uint8 *)SdlPixmap->pixels
       + (size_t)(Xx_Pix_height - Xx_Win_height) * SdlPixmap->pitch ;

   SDL_UpdateTexture(SdlWindowTexture, NULL, src, SdlPixmap->pitch) ;
   SDL_RenderTexture(SdlWindowRenderer, SdlWindowTexture, NULL, NULL) ;
   SDL_RenderPresent(SdlWindowRenderer) ;
   return 1 ;

}








int Close_Down_X() ;


int Init_X (double Dswidth, double Dsheight)
{
    int swidth = (int)Dswidth ;
    int sheight = (int)Dsheight ;

    SDL_Rect screen ;
    int maxwidth,maxheight ;

    // clicking on the window to give it focus should still be a click
    SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1") ;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        printf("Unable to open specified display ... exiting.\n") ;
        printf("SDL says : %s\n", SDL_GetError()) ;
        exit(0) ;
    }

    if (swidth < 1 || sheight < 1) {
        printf("Requested window size %d x %d is not legal.\n", swidth, sheight) ;
        return 0 ;
    }


    ///////////////////////////////////////////////////////////////////

    Xx_Pix_width = swidth ;
    Xx_Pix_height = sheight ;

    Xx_Win_width = swidth ;   // initial belief
    Xx_Win_height = sheight ; // initial belief

    maxwidth = swidth ;       // if the display can't be measured, believe the request
    maxheight = sheight ;
#ifndef __EMSCRIPTEN__
    // (in a web page the canvas is scaled to fit its pane, so the request is honored as is)
    if (SDL_GetDisplayBounds(SDL_GetPrimaryDisplay(), &screen)) {
      maxwidth = screen.w ;
      maxheight = screen.h ;
    }
#endif

    if (swidth > maxwidth) {
      printf("Requested width of %d exceeds max allowable of %d.\n",
	     swidth,maxwidth) ;

      printf("Xx display window width truncated\n") ;
      printf("BUT the back buffer IS as specified.\n") ;
      Xx_Win_width = maxwidth ;
    }


    if (sheight > maxheight) {
      printf("Requested height of %d exceeds max allowable of %d.\n",
	     sheight,maxheight) ;

      printf("Xx display window height truncated\n") ;
      printf("BUT the back buffer IS as specified.\n") ;
      Xx_Win_height = maxheight ;
    }

    ///////////////////////////////////////////////////////////////////


    // flags == 0 : not resizable, and no high pixel density, so one buffer
    // pixel is one window pixel
    if (!SDL_CreateWindowAndRenderer("FPToolkit", Xx_Win_width, Xx_Win_height, 0,
                                     &SdlWindow, &SdlWindowRenderer)) {
      printf("Unable to create window : %s\n", SDL_GetError()) ;
      Close_Down_X() ;
      return 0 ;
    }


    // the back buffer : always 24 bit color, 0x00RRGGBB
    SdlPixmap = SDL_CreateSurface(Xx_Pix_width, Xx_Pix_height, SDL_PIXELFORMAT_XRGB8888) ;
    if (SdlPixmap == NULL) {
      printf("Unable to create back buffer : %s\n", SDL_GetError()) ;
      Close_Down_X() ;
      return 0 ;
    }

    SdlPixmapRenderer = SDL_CreateSoftwareRenderer(SdlPixmap) ;
    if (SdlPixmapRenderer == NULL) {
      printf("Unable to create drawing context : %s\n", SDL_GetError()) ;
      Close_Down_X() ;
      return 0 ;
    }
    // drawing overwrites : no alpha blending
    SDL_SetRenderDrawBlendMode(SdlPixmapRenderer, SDL_BLENDMODE_NONE) ;


    SdlWindowTexture = SDL_CreateTexture(SdlWindowRenderer, SDL_PIXELFORMAT_XRGB8888,
                                         SDL_TEXTUREACCESS_STREAMING,
                                         Xx_Win_width, Xx_Win_height) ;
    if (SdlWindowTexture == NULL) {
      printf("Unable to create window texture : %s\n", SDL_GetError()) ;
      Close_Down_X() ;
      return 0 ;
    }
    SDL_SetTextureScaleMode(SdlWindowTexture, SDL_SCALEMODE_NEAREST) ;


    // most people expect a white piece of paper
    // with a black pencil
    Set_Color_Rgb_X (255,255,255) ; // white
    Clear_Buffer_X() ; // a brand new buffer holds nothing useful

    Copy_Buffer_X() ;


    Set_Color_Rgb_X (0,0,0) ; // black pencil
    return 1 ;
}



int Close_Down_X()
{
    if (SdlWindowTexture != NULL)  SDL_DestroyTexture(SdlWindowTexture) ;
    if (SdlPixmapRenderer != NULL) SDL_DestroyRenderer(SdlPixmapRenderer) ;  // before its surface
    if (SdlPixmap != NULL)         SDL_DestroySurface(SdlPixmap) ;
    if (SdlWindowRenderer != NULL) SDL_DestroyRenderer(SdlWindowRenderer) ;
    if (SdlWindow != NULL)         SDL_DestroyWindow(SdlWindow) ;
    SdlWindowTexture = NULL ;
    SdlPixmapRenderer = NULL ;
    SdlPixmap = NULL ;
    SdlWindowRenderer = NULL ;
    SdlWindow = NULL ;
    Fpt_Queued_Draws = 0 ;

    SDL_Quit() ;

    return 1 ;
}



int Copy_Buffer_And_Flush_X()
{
   // presenting already pushes the frame out : nothing left to flush
   Copy_Buffer_X() ;
   FPT_Yield(0) ;                    // browser : show the frame now

   return 1 ;
}



int Send_Expose_Event()
{
  SDL_Event e ;

  SDL_zero(e) ;
  e.type = SDL_EVENT_WINDOW_EXPOSED ;
  e.window.windowID = SDL_GetWindowID(SdlWindow) ;
  SDL_PushEvent (&e) ;

  return 1 ;
}



static int FPT_Keysym_From_Sdl (SDL_Scancode sc, SDL_Keymod mod)
// The X keysym the old XLookupString call produced for this key press,
// or 0 if there is none.  Callers see the same numbers as before
// (XK_Escape, XK_Left, 'a', 'A', ...).
{
  int shift = (mod & SDL_KMOD_SHIFT) != 0 ;
  int numlock = (mod & SDL_KMOD_NUM) != 0 ;
  int kp_digits = (numlock != shift) ;   // NumLock on & no Shift, or the reverse
  SDL_Keycode k ;

  switch (sc) {

    case SDL_SCANCODE_RETURN :       return XK_Return ;
    case SDL_SCANCODE_ESCAPE :       return XK_Escape ;
    case SDL_SCANCODE_BACKSPACE :    return XK_BackSpace ;
    case SDL_SCANCODE_TAB :          return shift ? XK_ISO_Left_Tab : XK_Tab ;
    case SDL_SCANCODE_DELETE :       return XK_Delete ;
    case SDL_SCANCODE_INSERT :       return XK_Insert ;
    case SDL_SCANCODE_HOME :         return XK_Home ;
    case SDL_SCANCODE_END :          return XK_End ;
    case SDL_SCANCODE_PAGEUP :       return XK_Prior ;
    case SDL_SCANCODE_PAGEDOWN :     return XK_Next ;
    case SDL_SCANCODE_LEFT :         return XK_Left ;
    case SDL_SCANCODE_UP :           return XK_Up ;
    case SDL_SCANCODE_RIGHT :        return XK_Right ;
    case SDL_SCANCODE_DOWN :         return XK_Down ;
    case SDL_SCANCODE_PAUSE :        return XK_Pause ;
    case SDL_SCANCODE_SCROLLLOCK :   return XK_Scroll_Lock ;
    case SDL_SCANCODE_PRINTSCREEN :  return XK_Print ;
    case SDL_SCANCODE_APPLICATION :  return XK_Menu ;
    case SDL_SCANCODE_NUMLOCKCLEAR : return XK_Num_Lock ;
    case SDL_SCANCODE_CAPSLOCK :     return XK_Caps_Lock ;

    case SDL_SCANCODE_LSHIFT :       return XK_Shift_L ;
    case SDL_SCANCODE_RSHIFT :       return XK_Shift_R ;
    case SDL_SCANCODE_LCTRL :        return XK_Control_L ;
    case SDL_SCANCODE_RCTRL :        return XK_Control_R ;
    case SDL_SCANCODE_LALT :         return XK_Alt_L ;
    case SDL_SCANCODE_RALT :         return XK_Alt_R ;
    case SDL_SCANCODE_LGUI :         return XK_Super_L ;
    case SDL_SCANCODE_RGUI :         return XK_Super_R ;

    case SDL_SCANCODE_F1 :  return XK_F1 ;
    case SDL_SCANCODE_F2 :  return XK_F2 ;
    case SDL_SCANCODE_F3 :  return XK_F3 ;
    case SDL_SCANCODE_F4 :  return XK_F4 ;
    case SDL_SCANCODE_F5 :  return XK_F5 ;
    case SDL_SCANCODE_F6 :  return XK_F6 ;
    case SDL_SCANCODE_F7 :  return XK_F7 ;
    case SDL_SCANCODE_F8 :  return XK_F8 ;
    case SDL_SCANCODE_F9 :  return XK_F9 ;
    case SDL_SCANCODE_F10 : return XK_F10 ;
    case SDL_SCANCODE_F11 : return XK_F11 ;
    case SDL_SCANCODE_F12 : return XK_F12 ;
    case SDL_SCANCODE_F13 : return XK_F13 ;
    case SDL_SCANCODE_F14 : return XK_F14 ;
    case SDL_SCANCODE_F15 : return XK_F15 ;
    case SDL_SCANCODE_F16 : return XK_F16 ;
    case SDL_SCANCODE_F17 : return XK_F17 ;
    case SDL_SCANCODE_F18 : return XK_F18 ;
    case SDL_SCANCODE_F19 : return XK_F19 ;
    case SDL_SCANCODE_F20 : return XK_F20 ;
    case SDL_SCANCODE_F21 : return XK_F21 ;
    case SDL_SCANCODE_F22 : return XK_F22 ;
    case SDL_SCANCODE_F23 : return XK_F23 ;
    case SDL_SCANCODE_F24 : return XK_F24 ;

    // keypad : digits when NumLock is on (Shift flips that), else the
    // navigation keys printed on the same caps
    case SDL_SCANCODE_KP_ENTER :    return XK_KP_Enter ;
    case SDL_SCANCODE_KP_DIVIDE :   return XK_KP_Divide ;
    case SDL_SCANCODE_KP_MULTIPLY : return XK_KP_Multiply ;
    case SDL_SCANCODE_KP_MINUS :    return XK_KP_Subtract ;
    case SDL_SCANCODE_KP_PLUS :     return XK_KP_Add ;
    case SDL_SCANCODE_KP_EQUALS :   return XK_KP_Equal ;
    case SDL_SCANCODE_KP_PERIOD :   return kp_digits ? XK_KP_Decimal : XK_KP_Delete ;
    case SDL_SCANCODE_KP_0 :        return kp_digits ? XK_KP_0 : XK_KP_Insert ;
    case SDL_SCANCODE_KP_1 :        return kp_digits ? XK_KP_1 : XK_KP_End ;
    case SDL_SCANCODE_KP_2 :        return kp_digits ? XK_KP_2 : XK_KP_Down ;
    case SDL_SCANCODE_KP_3 :        return kp_digits ? XK_KP_3 : XK_KP_Next ;
    case SDL_SCANCODE_KP_4 :        return kp_digits ? XK_KP_4 : XK_KP_Left ;
    case SDL_SCANCODE_KP_5 :        return kp_digits ? XK_KP_5 : XK_KP_Begin ;
    case SDL_SCANCODE_KP_6 :        return kp_digits ? XK_KP_6 : XK_KP_Right ;
    case SDL_SCANCODE_KP_7 :        return kp_digits ? XK_KP_7 : XK_KP_Home ;
    case SDL_SCANCODE_KP_8 :        return kp_digits ? XK_KP_8 : XK_KP_Up ;
    case SDL_SCANCODE_KP_9 :        return kp_digits ? XK_KP_9 : XK_KP_Prior ;

    default : break ;
  }

  // Everything else is a character key.  Ask SDL for the character in the
  // current keyboard layout with Shift, CapsLock and AltGr applied : that is
  // what XLookupString did ('a' / 'A', '1' / '!', CapsLock leaving digits alone).
  // Control and Alt do not change the keysym.
  k = SDL_GetKeyFromScancode(sc, mod & (SDL_KMOD_SHIFT | SDL_KMOD_CAPS | SDL_KMOD_MODE), false) ;

  if (k >= 0x20 && k <= 0x7e) return (int)k ;            // ASCII keysyms are the character codes
  if (k >= 0xa0 && k <= 0xff) return (int)k ;            // so are the Latin-1 ones
  if (k > 0xff && k < 0x110000) return (int)(0x01000000 + k) ;   // Unicode keysyms
  return 0 ;
}



int Handle_Events_X(int *px, int *py)
// Returns the same codes the X11 version did :
//   >= 0   key press : the X keysym (so 'a' is 97, Escape is 0xff1b, ...)
//   -1     window needed redrawing (was Expose) ; it has been redrawn
//   -2     mouse moved with button 1 or 3 held ; *px,*py = position
//   -3     mouse button pressed ; *px,*py = position
//   -4     window was moved or resized ; *px,*py = window size
//   -1000  some other window event (shown, hidden, minimized, ...)
//   -3000  nothing was waiting
// Positions have (0,0) at the lower left of the window.
// Events that X11 would not have delivered to this program (key and
// button releases, wheel, focus, mouse entering or leaving, text input,
// ...) are skipped.
{
    SDL_Event event ;
    int x,y ;
    int keysym ;
    int retval ;

    // printf("enter Handle_Events_X\n") ;


 MORE_EVENTS :

    // SDL_PollEvent can report "nothing" when it reaches the end of a batch
    // of events even though events that arrived since are queued right behind
    // it (XPending never did that).  Asking a second time gets past the end
    // of batch marker, so -3000 really means that nothing is waiting.
    if ( !SDL_PollEvent(&event) && !SDL_PollEvent(&event) ) {
      *px = 0 ; *py = 0 ;
      retval = -3000 ;
      FPT_Yield(5) ;                 // nothing waiting : let the browser breathe
      goto LLL ;
    }

    switch(event.type) {


    case SDL_EVENT_WINDOW_EXPOSED:
        // printf("Expose\n") ;

        Copy_Buffer_And_Flush_X() ;
             // when the window is uncovered
	     // this will regenerate it from the buffer
	*px = 0 ; *py = 0 ;
        retval = -1 ;
        goto LLL ;
	break;


    case SDL_EVENT_MOUSE_MOTION:
        // printf("MotionNotify\n") ;
        // coordinates are relative to the upper left of the window being
        // displayed, and stay "correct" while a button is held and the mouse
        // leaves the window (SDL captures the mouse during a drag)

	x = (int)SDL_floorf(event.motion.x) ;
	y = (int)SDL_floorf(event.motion.y) ;

        // The window shows the bottom Xx_Win_height rows of the buffer, so the
	// flip uses the window height.  (The X11 code used Xx_Pix_height here,
	// which put the mouse in the wrong place whenever the window had been
	// truncated to fit the screen.)
        y = Xx_Win_height-1 - y ;

	if (event.motion.state & (SDL_BUTTON_RMASK | SDL_BUTTON_LMASK)) {
	    *px = x ;	    *py = y ;
	} else {
	    goto MORE_EVENTS;
	}

        retval = -2 ;
        goto LLL ;
	break;


    case SDL_EVENT_MOUSE_BUTTON_DOWN:
        // printf("ButtonPress\n") ;
        // the mouse wheel is a separate SDL event, so scrolling no longer
        // looks like a click
        x = (int)SDL_floorf(event.button.x) ;
        y = (int)SDL_floorf(event.button.y) ;
        y = Xx_Win_height-1 - y ;
        *px = x ; *py = y ;
        retval = -3 ;
        goto LLL ;
	break;



    case SDL_EVENT_WINDOW_RESIZED:
    case SDL_EVENT_WINDOW_MOVED:
        // printf("ConfigureNotify\n") ;
	*px = Xx_Win_width ; *py = Xx_Win_height ;
        retval = -4 ;
        goto LLL ;
	break;


    case SDL_EVENT_KEY_DOWN:
        // printf("KeyPress\n") ;
        keysym = FPT_Keysym_From_Sdl (event.key.scancode, event.key.mod) ;
        if (keysym == 0) goto MORE_EVENTS ;   // a key with no keysym
	*px = 0 ; *py = 0 ;
        retval = keysym ;
        goto LLL ;
	break;


    case SDL_EVENT_QUIT:
    case SDL_EVENT_WINDOW_CLOSE_REQUESTED:
        // The X11 window had no close protocol, so closing it cut the
        // connection and ended the program.  Same result here, but tidier.
        Close_Down_X() ;
        exit(0) ;
	break;


    case SDL_EVENT_WINDOW_SHOWN:
    case SDL_EVENT_WINDOW_HIDDEN:
    case SDL_EVENT_WINDOW_MINIMIZED:
    case SDL_EVENT_WINDOW_MAXIMIZED:
    case SDL_EVENT_WINDOW_RESTORED:
    case SDL_EVENT_WINDOW_ENTER_FULLSCREEN:
    case SDL_EVENT_WINDOW_LEAVE_FULLSCREEN:
    case SDL_EVENT_WINDOW_DESTROYED:
        // map, unmap, destroy ... : the other StructureNotify events
        // that X reported
        // printf("default\n") ;
	*px = 0 ; *py = 0 ;
        retval = -1000 ;
        goto LLL ;
	break;


    default:
        // focus, mouse entering or leaving, display changes, device
        // arrivals, text input ... : X11 was never asked for these,
        // so they are not reported
        goto MORE_EVENTS ;
	break;

    }




    // printf("none of the above\n") ;
    *px = 0 ; *py = 0 ;
    retval = -2000 ;
    goto LLL ;


 LLL : ;

    // printf("exit Handle_Events_X\n") ;
    return retval ;
}







int Get_Events_X (int *d)
// d needs to point to 2 or more ints
// merely repackages Handle_Events_X
{
  int s,x,y ;

  s = Handle_Events_X (&x,&y) ;
  d[0] = x ; 
  d[1] = y ;
  return s ;
}


int Get_Events_DX (double *d)
// d needs to point to 2 or more doubles
// merely repackages Handle_Events_X
{
  int s,x,y ;

  s = Handle_Events_X (&x,&y) ;
  d[0] = x ; 
  d[1] = y ;
  return s ;
}



////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////
////////////////////////////////////////////////////////////////////







int Point_X (double Dx, double Dy)
{
  int x,y ;
  x = (int)Dx ;
  y = (int)Dy ;

  FPT_Draw_Point (x, Xx_Pix_height - 1 - y) ;

  return 1 ;
}




int Safe_Point_X (double Dx, double Dy)
{
  int x = (int)Dx ;
  int y = (int)Dy ;

    if ((x < 0) || (y < 0) || (x >= Xx_Pix_width) || (y >= Xx_Pix_height)) {return 0 ;}
    FPT_Draw_Point (x,  Xx_Pix_height - 1 - y) ;
    return 1 ;
}





int Line_X (double Dxs, double Dys, double Dxe, double Dye)
{
  int xs = (int)Dxs ;
  int ys = (int)Dys ;
  int xe = (int)Dxe ;
  int ye = (int)Dye ;


    FPT_Draw_Line (xs, Xx_Pix_height-1-ys,
                   xe, Xx_Pix_height-1-ye);

  return 1 ;
}






int Safe_Line_X (double Dxs, double Dys, double Dxe, double Dye)
{
  int ixs = (int)Dxs ;
  int iys = (int)Dys ;
  int ixe = (int)Dxe ;
  int iye = (int)Dye ;

  double xs, ys, xe, ye ; // doubles for accuracy in clipping 
  double t, xedge, yedge ;


  if (  (ixs >= 0 ) && (ixs < Xx_Pix_width)  
     && (ixe >= 0 ) && (ixe < Xx_Pix_width)  
     && (iys >= 0 ) && (iys < Xx_Pix_height)  
     && (iye >= 0 ) && (iye < Xx_Pix_height)  ) {

    FPT_Draw_Line (ixs, Xx_Pix_height-1-iys,
               ixe, Xx_Pix_height-1-iye );

    return 1 ;

  }



  xs = ixs ; ys = iys ; xe = ixe ; ye = iye ;

// start to end 
// in       in      leave line alone...draw it all 
// in      out      replace end 
// out      in      replace start 
// out     out      don't draw the line 


// clip against all 4 sides of screen 



// first clip against y = 0 

 yedge = 0 ;
 if (ys >= yedge) {
     if (ye >= yedge) {
         // start is in, end is in , leave alone...next test 
     }
     else {
         // start is in, end is out, replace end...next test 
         t = (yedge - ys)/(ye - ys) ; 
             // ye cannot be ys .. no div by 0 worry 
         xe = xs + t*(xe - xs) ;
         ye = yedge ;
     }
 } else {
     if (ye >= yedge) {
         //start is out, end is in, replace start...next test 
         t = (yedge - ys)/(ye - ys) ; 
             // ye cannot be ys .. no div by 0 worry 
         xs = xs + t*(xe - xs) ;
         ys = yedge ;

     }
     else {
         // both are out...don't draw line at all 
         goto CLend ;
     }
 }

// second, clip against y = Xx_Pix_height - 1 

 yedge = Xx_Pix_height - 1 ;
 if (ys <= yedge) {
     if (ye <= yedge) {
         // start is in, end is in , leave alone...next test 
     }
     else {
         // start is in, end is out, replace end...next test 
         t = (yedge - ys)/(ye - ys) ; 
             // ye cannot be ys .. no div by 0 worry 
         xe = xs + t*(xe - xs) ;
         ye = yedge ;
     }
 } else {
     if (ye <= yedge) {
         //start is out, end is in, replace start...next test 
         t = (yedge - ys)/(ye - ys) ; 
             // ye cannot be ys .. no div by 0 worry 
         xs = xs + t*(xe - xs) ;
         ys = yedge ;

     }
     else {
         // both are out...don't draw line at all 
         goto CLend ;
     }
 }


// third, clip against x = 0 

 xedge = 0 ;
 if (xs >= xedge) {
     if (xe >= xedge) {
         // start is in, end is in , leave alone...next test 
     }
     else {
         // start is in, end is out, replace end...next test 
         t = (xedge - xs)/(xe - xs) ; 
             // xe cannot be xs .. no div by 0 worry 
         ye = ys + t*(ye - ys) ;
         xe = xedge ;
     }
 } else {
     if (xe >= xedge) {
         //start is out, end is in, replace start...next test 
         t = (xedge - xs)/(xe - xs) ; 
             // xe cannot be xs .. no div by 0 worry 
         ys = ys + t*(ye - ys) ;
         xs = xedge ;

     }
     else {
         // both are out...don't draw line at all 
         goto CLend ;
     }
 }

// finally, clip against x = Xx_Pix_width - 1 

 xedge = Xx_Pix_width - 1 ;
 if (xs <= xedge) {
     if (xe <= xedge) {
         // start is in, end is in , leave alone...next test 
     }
     else {
         // start is in, end is out, replace end...next test 
         t = (xedge - xs)/(xe - xs) ; 
             // xe cannot be xs .. no div by 0 worry 
         ye = ys + t*(ye - ys) ;
         xe = xedge ;
     }
 } else {
     if (xe <= xedge) {
         //start is out, end is in, replace start...next test 
         t = (xedge - xs)/(xe - xs) ; 
             // xe cannot be xs .. no div by 0 worry 
         ys = ys + t*(ye - ys) ;
         xs = xedge ;

     }
     else {
         // both are out...don't draw line at all 
         goto CLend ;
     }
 }


    FPT_Draw_Line ((int)xs, (int)(Xx_Pix_height-1-ys),
               (int)xe, (int)(Xx_Pix_height-1-ye) );


 CLend : 

    return 1 ;

}





int Rectangle_X (double Dxlow, double Dylow, double Dwidth, double Dheight)
{

  int xlow = (int)Dxlow ;
  int ylow = (int)Dylow ;
  int width = (int)Dwidth ;
  int height = (int)Dheight ;

  // outline through (x,y) (x+w,y) (x+w,y+h) (x,y+h), like XDrawRectangle :
  // it covers width+1 by height+1 pixels
  int top = Xx_Pix_height - ylow - height ;
  FPT_Point corner[5] ;

  // (a rectangle with no width and no height is drawn as nothing by the X server)
  if (width == 0 && height == 0) return 1 ;

  corner[0].x = xlow ;          corner[0].y = top ;
  corner[1].x = xlow + width ;  corner[1].y = top ;
  corner[2].x = xlow + width ;  corner[2].y = top + height ;
  corner[3].x = xlow ;          corner[3].y = top + height ;
  corner[4].x = xlow ;          corner[4].y = top ;

  FPT_Draw_Lines (corner, 5) ;

  return 1 ;
}




int Fill_Rectangle_X (double Dxlow, double Dylow, double Dwidth, double Dheight)
{
  int xlow = (int)Dxlow ;
  int ylow = (int)Dylow ;
  int width = (int)Dwidth ;
  int height = (int)Dheight ;

  FPT_Fill_Rect (xlow, Xx_Pix_height - ylow - height,
                 width, height);

  return 1 ;
}



int Triangle_X (double Dx1, double Dy1,
                double Dx2, double Dy2,
                double Dx3, double Dy3)
{
  int x1 = (int)Dx1 ;
  int y1 = (int)Dy1 ;
  int x2 = (int)Dx2 ;
  int y2 = (int)Dy2 ;
  int x3 = (int)Dx3 ;
  int y3 = (int)Dy3 ;

  FPT_Point Points[4];

  // you DO want the height-1  here though

  Points[0].x = (x1);
  Points[0].y = (Xx_Pix_height-1-y1);
  Points[1].x = (x2);
  Points[1].y = (Xx_Pix_height-1-y2);
  Points[2].x = (x3);
  Points[2].y = (Xx_Pix_height-1-y3);
  Points[3].x = Points[0].x;
  Points[3].y = Points[0].y;

  FPT_Draw_Lines(Points, 4);

  return 1 ;
}





int Fill_Triangle_X (double Dx1, double Dy1,
                     double Dx2, double Dy2,
                     double Dx3, double Dy3)
{
  int x1 = (int)Dx1 ;
  int y1 = (int)Dy1 ;
  int x2 = (int)Dx2 ;
  int y2 = (int)Dy2 ;
  int x3 = (int)Dx3 ;
  int y3 = (int)Dy3 ;

  FPT_Point Points[3];

  Points[0].x = (x1);
  Points[0].y = (Xx_Pix_height-1-y1);
  Points[1].x = (x2);
  Points[1].y = (Xx_Pix_height-1-y2);
  Points[2].x = (x3);
  Points[2].y = (Xx_Pix_height-1-y3);


  FPT_Fill_Polygon(Points, 3);

  return 1 ;
}





int Polygon_X (int *x, int *y, int npts)
{
   FPT_Point xpoint[1000] ;
   int k ;

   if (npts <= 0) return 0 ;

   if (npts > 1000) {
      printf("\nPolygon+X has been asked to deal with %d points.\n",
             npts) ;
      printf("Points past first 1000 ignored.\n") ;
      npts = 1000 ;
   }

   for (k = 0 ; k < npts ; k++) {
        xpoint[k].x = x[k] ;
        xpoint[k].y = Xx_Pix_height -1 - y[k] ;
   }

   FPT_Draw_Lines(xpoint, npts);
   FPT_Draw_Line(xpoint[0].x, xpoint[0].y,
                 xpoint[npts-1].x, xpoint[npts-1].y ) ;

   return 1 ;
}



int Polygon_DX (double *x, double *y, double Dnpts)
{
  int npts = (int)Dnpts ;
   FPT_Point xpoint[1000] ;
   int k ;

   if (npts <= 0) return 0 ;

   if (npts > 1000) {
      printf("\nPolygon+X has been asked to deal with %d points.\n",
             npts) ;
      printf("Points past first 1000 ignored.\n") ;
      npts = 1000 ;
   }

   for (k = 0 ; k < npts ; k++) {
        xpoint[k].x = (int)x[k] ;
        xpoint[k].y = (int)(Xx_Pix_height -1 - y[k]) ;
   }

   FPT_Draw_Lines(xpoint, npts);
   FPT_Draw_Line(xpoint[0].x, xpoint[0].y,
                 xpoint[npts-1].x, xpoint[npts-1].y ) ;

   return 1 ;
}



int Fill_Polygon_X (int *x, int *y, int npts)
{
   FPT_Point xpoint[1000] ;
   int k ;

   if (npts <= 0) return 0 ;

   if (npts > 1000) {
      printf("\nFill_Polygon_X has been asked to deal with %d points.\n",
             npts) ;
      printf("Points past first 1000 ignored.\n") ;
      npts = 1000 ;
   }

   for (k = 0 ; k < npts ; k++) {
        xpoint[k].x = x[k] ;
        xpoint[k].y = Xx_Pix_height -1 - y[k] ;
   }


   FPT_Fill_Polygon(xpoint, npts);

   return 1 ;

}



int Fill_Polygon_DX (double *x, double *y, double Dnpts)
{
  int npts = (int)Dnpts ;
   FPT_Point xpoint[1000] ;
   int k ;

   if (npts <= 0) return 0 ;

   if (npts > 1000) {
      printf("\nFill_Polygon_X has been asked to deal with %d points.\n",
             npts) ;
      printf("Points past first 1000 ignored.\n") ;
      npts = 1000 ;
   }

   for (k = 0 ; k < npts ; k++) {
        xpoint[k].x = (int)x[k] ;
        xpoint[k].y = (int)(Xx_Pix_height -1 - y[k]) ;
   }


   FPT_Fill_Polygon(xpoint, npts);


   return 1 ;
}




int FLAWED_Horizontal_Single_Pixel_Line_X (double Dx0, double Dx1, double Dy)
{
  //  Line_X(Dx0,Dy,  Dx1,Dy) ; return 1 ; // this is ok
  //  But below is NOT...
  // consider drawing a horizontal line where both points are outside of the
  // window.  This code maps both ends to the boundary and so will draw at
  // least a single point when it shouldn't draw anything.
   int x0 = (int)Dx0 ;
   int x1 = (int)Dx1 ;
   int y = (int)Dy ;
   int t ;

   // protect against an offscreen line
   if (y < 0) return 0 ;
   if (y >= Xx_Pix_height) return 0 ;

   if (x0 < 0) x0 = 0 ;
   else if (x0 >= Xx_Pix_width) x0 = (Xx_Pix_width - 1) ;
   if (x1 < 0) x1 = 0 ;
   else if (x1 >= Xx_Pix_width)  x1 = (Xx_Pix_width - 1) ;
   // end protection code

   if (x1 < x0) { t = x1 ; x1 = x0 ; x0 = t ; }

   Line_X (x0,y, x1,y) ;
   
   return 1 ;
} 





int Horizontal_Single_Pixel_Line_X (double Dx0, double Dx1, double Dy)
{
   int x0 = (int)Dx0 ;
   int x1 = (int)Dx1 ;
   int y = (int)Dy ;
   int t ;

   // protect against an offscreen line
   if (y < 0) return 0 ;
   if (y >= Xx_Pix_height) return 0 ;


   if (x0 > x1) { t = x1 ; x1 = x0 ; x0 = t ; } // now we know  x0 <= x1



   if (x1 < 0) return 0 ;
   if (x0 >= Xx_Pix_width) return 0 ;
      // now we know that x1 >= 0  and  x0 < Xx_Pix_width



   if (x0 < 0) x0 = 0 ; // this makes x0 STILL less than or equal to x1 because of above.
   if (x1 >= Xx_Pix_width) x1 = Xx_Pix_width - 1 ; // still guarantees x0 <= x1

   // end protection code

   // one filled rectangle, one pixel high, instead of a call per pixel
   FPT_Fill_Rect (x0, Xx_Pix_height - 1 - y, x1 - x0 + 1, 1) ;

   return 1 ;
}






int Circle_X (double Da, double Db, double Dr)
{
 int a = (int)Da ;
 int b = (int)Db ;
 int r = (int)Dr ;

 int x,y,e,e1,e2 ;

 x = r ;
 y = 0 ;
 e = 0;

 while (x >= y) {

       Safe_Point_X( a+x,b+y) ;   Safe_Point_X( a-x,b+y) ;
       Safe_Point_X( a+x,b-y) ;   Safe_Point_X( a-x,b-y) ;

       Safe_Point_X( a+y,b+x) ;   Safe_Point_X( a-y,b+x) ;
       Safe_Point_X( a+y,b-x) ;   Safe_Point_X( a-y,b-x) ;

       e1 =  e + y + y + 1 ;
       e2 = e1 - x - x + 1 ;
       y  =  y + 1 ;

       if ( abs(e2) < abs(e1) ) {
              x = x - 1 ;
              e = e2 ;
       } else e = e1 ;

     } 

  return 1 ; 
} 







int Fill_Circle_X (double Da, double Db, double Dr)
{
 int a = (int)Da ;
 int b = (int)Db ;
 int r = (int)Dr ;

 int x,y,e,e1,e2 ;

 x = r ;
 y = 0 ;
 e = 0;

 while (x >= y) {

       Horizontal_Single_Pixel_Line_X (a-x, a+x, b+y) ;
       Horizontal_Single_Pixel_Line_X (a-x, a+x, b-y) ;

       Horizontal_Single_Pixel_Line_X (a-y, a+y, b+x) ;
       Horizontal_Single_Pixel_Line_X (a-y, a+y, b-x) ;

       e1 =  e + y + y + 1 ;
       e2 = e1 - x - x + 1 ;
       y  =  y + 1 ;

       if ( abs(e2) < abs(e1) ) {
              x = x - 1 ;
              e = e2 ;
       } else e = e1 ;

     } 

  return 1 ; 
} 





int Font_Pixel_Height_X ()
// Returns the height of the font in pixels.
{
     return FPT_FONT_H ;
}



// the void * delcarations below allow for the passing of
// arrays of characters (usual usage) but also, for instance,
// an array of doubles that is composed of packed characters


int String_Pixel_Width_X (const void *s)
// Returns the length, in pixels, of the string s
{
     int len;

     len = strlen((char *)s);

     return FPT_FONT_W * len ;      // fixed width font
}





int Draw_String_X (const void *s, double Dx, double Dy)
// Draw the string s.  (x,y) is the left end of the baseline : the first
// FPT_FONT_ASCENT rows of each letter are above it, the rest hang below.
// Only the letter pixels are drawn, the background is left alone.
{
  int x = (int)Dx ;
  int y = (int)Dy ;

     const unsigned char *t = (const unsigned char *)s ;
     int len, i, g, r, c, n ;
     int baseline = Xx_Pix_height-1-y ;
     SDL_FPoint pts[FPT_FONT_W * FPT_FONT_H] ;

     len = strlen((const char *)s);

     for (i = 0 ; i < len ; i++) {

       g = FPT_Glyph_Index(t[i]) ;
       if (g < 0) continue ;

       n = 0 ;
       for (r = 0 ; r < FPT_FONT_H ; r++) {
         unsigned int bits = FPT_font_rows[g][r] ;
         if (bits == 0) continue ;
         for (c = 0 ; c < FPT_FONT_W ; c++) {
           if (bits & (1u << (FPT_FONT_W - 1 - c))) {
             pts[n].x = (float)(x + i*FPT_FONT_W + c) ;
             pts[n].y = (float)(baseline - FPT_FONT_ASCENT + r) ;
             n++ ;
           }
         }
       }

       if (n > 0) {
         SDL_RenderPoints(SdlPixmapRenderer, pts, n) ;
         FPT_Note_Queued(n) ;
       }
     }

  return 1 ;
}




int Get_Current_Dimensions_X (int dimensions[2])
{
  dimensions[0] = Xx_Pix_width ;
  dimensions[1] = Xx_Pix_height ;
  return 1 ;  
}


int Get_Current_Dimensions_DX (double dimensions[2]) 
{
  dimensions[0] = Xx_Pix_width ;
  dimensions[1] = Xx_Pix_height ;
  return 1 ;  
}


int Change_Pen_Dimensions_X (double Dw, double Dh)
{
  printf("Change_Pen_Dimensions_X  not implemented\n") ;
  return 0 ;
}



int Draw_Text_X (
               int num_lines_of_text,
               const void *lines_of_text, // an array of pointers
               double startx, 
               double starty,
               double height,
               double x_over_y_ratio,
               double extra_space_between_letters_fraction,
               double extra_space_between_lines_fraction) 
{
  printf("Draw_Text_X  not implemented\n") ;
  return 0 ;
}



/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////////////


void fputintB (int x, FILE *fp)
{
   char *p ;
   int c[4],i ;

   p = (char *) &x ;

   for (i = 0 ; i < 4 ; i++) {
        c[i] = *p ;
        p++ ;
   }

   for (i = 3 ; i >= 0 ; i--) {
        fputc(c[i], fp) ;
   }

}




int fgetintB (FILE *fp)
{
   char *p ;
   int c[4],i ;
   int x ;
   char q ;

   for (i = 3 ; i >= 0 ; i--) {
        c[i] = fgetc(fp) ;
   }



   p = (char *) &x ;

   for (i = 0 ; i < 4 ; i++) {
        q = c[i] ;
        *p = q ;;
        p++ ;
   }

   return x ;
}







void  XImage_To_XWD_File (XImage *pxim,  FILE *fp)
{
  // assumes full color but uses full 32 bits per pixel
 int header_size, file_version, format, depth ;
 int xoffset, byte_order, bitmap_unit, bitmap_order, bitmap_pad ;
 int bits_per_pixel, bytes_per_line, visual_class ;
 int redmask, greenmask, bluemask ;
 int bitsperrgb, numentriesincolormap, numcolorstructures ;
 int windowwidth, windowheight, windowx, windowy, windowborderwidth ;
 int numbytestowrite ;
 int width,height ;

 header_size = 104 ;
 fputintB(header_size,fp) ;

 file_version = 7 ;
 fputintB(file_version,fp) ; 

 format = 2 ; // ZPixmap
 fputintB(format,fp) ;

 depth = 24 ;
 fputintB(depth,fp) ;

 width = pxim->width ;
 fputintB(width,fp) ;

 height = pxim->height ;
 fputintB(height,fp) ;

 xoffset = 0 ;
 fputintB(xoffset,fp) ;

 byte_order = 0 ;
 fputintB(byte_order,fp) ;

 bitmap_unit = 32 ;
 fputintB(bitmap_unit,fp) ;

 bitmap_order = 0 ;
 fputintB(bitmap_order,fp) ;

 bitmap_pad = 32  ;
 fputintB(bitmap_pad,fp) ;

 bits_per_pixel = 32 ;
 fputintB(bits_per_pixel,fp) ;

 bytes_per_line = width * 4 ;
 fputintB(bytes_per_line,fp) ;

 visual_class = 5 ; // more than one sample per pixel
 fputintB(visual_class,fp) ;

 redmask = 0x00ff0000 ;
 fputintB(redmask,fp) ;

 greenmask = 0x0000ff00 ;
 fputintB(greenmask,fp) ;

 bluemask = 0x000000ff ;
 fputintB(bluemask,fp) ;

 // bitsperrgb = 8 ; // hard to believe
 bitsperrgb = 24 ; 
 fputintB(bitsperrgb,fp) ;

 numentriesincolormap = 0 ; // not used :
 fputintB(numentriesincolormap,fp) ;

 numcolorstructures = 0 ;
 fputintB(numcolorstructures,fp) ;

 windowwidth = width ;
 fputintB(windowwidth,fp) ;

 windowheight = height ;
 fputintB(windowheight,fp) ;

 windowx = 0 ; // how crucial is this ?
 fputintB(windowx,fp) ;

 windowy = 0 ; // how crucial is this ?
 fputintB(windowy,fp) ;

 windowborderwidth = 0 ;
 fputintB(windowborderwidth,fp) ;


 // null terminated window name fleshed out to multiple of 4 bytes
 fputc('\0',fp) ;
 fputc('\0',fp) ;
 fputc('\0',fp) ;
 fputc('\0',fp) ;


 numbytestowrite =   bytes_per_line * height ;

 fwrite( pxim->data, numbytestowrite, 1, fp) ;

}











void XImage_From_XWD_File (XImage *pxim, FILE *fp)
{
  // assumes full color but uses full 32 bits per pixel

 int header_size, file_version, format, depth ;
 int xoffset, byte_order, bitmap_unit, bitmap_order, bitmap_pad ;
 int bits_per_pixel, bytes_per_line, visual_class ;
 int redmask, greenmask, bluemask ;
 int bitsperrgb, numentriesincolormap, numcolorstructures ;
 int windowwidth, windowheight, windowx, windowy, windowborderwidth ;
 int numbytestowrite ;

 int width,height ;

 int c, numbytestoread ;


 header_size = fgetintB(fp) ;
 file_version = fgetintB(fp) ;
 format = fgetintB(fp) ;
 depth = fgetintB(fp) ;
 width =  fgetintB(fp) ;
 height =  fgetintB(fp) ;
 xoffset = fgetintB(fp) ;
 byte_order = fgetintB(fp) ;
 bitmap_unit = fgetintB(fp) ;
 bitmap_order = fgetintB(fp) ;
 bitmap_pad = fgetintB(fp) ;
 bits_per_pixel = fgetintB(fp) ;
 bytes_per_line = fgetintB(fp) ;
 visual_class = fgetintB(fp) ;
 redmask = fgetintB(fp) ;
 greenmask = fgetintB(fp) ;
 bluemask = fgetintB(fp) ;
 bitsperrgb = fgetintB(fp) ;
 numentriesincolormap = fgetintB(fp) ;
 numcolorstructures = fgetintB(fp) ;
 windowwidth = fgetintB(fp) ;
 windowheight = fgetintB(fp) ;
 windowx = fgetintB(fp) ;
 windowy = fgetintB(fp) ;
 windowborderwidth = fgetintB(fp) ;

 // null terminated window name fleshed out to multiple of 4 bytes
 c = fgetc(fp) ; c = fgetc(fp) ; c = fgetc(fp) ; c = fgetc(fp) ;

 /* ++++++++++++++++++++++++ */
 
 pxim->width = width ;
 pxim->height = height ;
 pxim->depth = depth ;
 pxim->xoffset = xoffset ;
 pxim->format = format ;
 pxim->bitmap_unit = bitmap_unit ;
 pxim->bitmap_pad = bitmap_pad ;
 pxim->bytes_per_line = bytes_per_line ;
 pxim->bits_per_pixel = bits_per_pixel ;
 pxim->byte_order = byte_order ;
 pxim->bitmap_bit_order = bitmap_order ;



 /* on users head to have freed up any previous memory that pxim->data
    might have pointed to...trying to free it up here will cause faults
    if not already pointing to something sane */


 numbytestoread =   pxim->bytes_per_line * pxim->height  ;
 pxim->data = (char *)malloc(numbytestoread) ;
 if (pxim->data == NULL) {
      printf("ERROR: XImage_From_XWD_File : can't malloc space needed\n") ;
      printf("Program terminating\n\n") ;
      exit(1) ;
 }

 fread (pxim->data, numbytestoread, 1, fp) ;

 rewind(fp) ;

}





int Save_Image_To_File_X (const void *filename)
// return 1 if successful else 0
{
  FILE *fp ;
  XImage *pxim ;

  fp = fopen ((char *)filename,"wb") ;
  if (fp == NULL) {
    printf("Save_Image_To_File_X cannot open file %s\n",(char *)filename) ;
    return 0 ;
  }

  pxim = Get_ximage_of_display() ;

  //  printf(" save : %d x %d\n",Xx_Pix_width, Xx_Pix_height) ;

  XImage_To_XWD_File (pxim,  fp) ;

  XDestroyImage(pxim) ; // lack of this was causing mem leaks when
  // many images were being saved for movies

  fclose(fp) ;
  FPT_Offer_Download((const char *)filename) ;

  return 1 ;
}





int Get_Image_From_File_X (const void *filename, double Dx, double Dy)
// Put lower left corner of file into the graphics window at (x,y).
// return 1 if successful else 0
{
  int x = (int)Dx ;
  int y = (int)Dy ;

  FILE *fp ;
  XImage xim[1] ;
  int srcx,srcy,destx,desty ;
  int image_width, image_height ;
  int transfer_width, transfer_height ;
  int ok ;

  fp = fopen ((char *)filename,"rb") ;
  if (fp == NULL) {
    printf("Get_Image_From_File_X cannot open file %s\n",(char *)filename) ;
    return 0 ;
  }

  XImage_From_XWD_File (&xim[0], fp) ;
  image_width = xim[0].width ;
  image_height = xim[0].height ;
  //  printf("%d %d\n",image_width,image_height) ;

  if (image_height <= Xx_Pix_height - y) {

    transfer_height = image_height ;
    srcx = 0 ;
    srcy = 0 ;
    destx = x ;
    desty = Xx_Pix_height - y - image_height ;
    if (image_width <= Xx_Pix_width - x) { transfer_width = image_width ; }
    else { transfer_width = Xx_Pix_width - x ;}

  } else {

    transfer_height = Xx_Pix_height - y ;
    srcx = 0 ;
    srcy = image_height - (Xx_Pix_height - y) ;
    destx = x ;
    desty = 0 ;
    if (image_width <= Xx_Pix_width - x) { transfer_width = image_width ; }
    else { transfer_width = Xx_Pix_width - x ;}

  }


  ok = FPT_Put_XImage (&xim[0],
             srcx, srcy, destx, desty,
             transfer_width, transfer_height) ;


  fclose(fp) ;

  // fix memory leak :
  free (xim[0].data) ; // thanks to Casey Yamamura

  return ok ;
}




int Get_Image_Dimensions_From_File_X (int d[2], void *filename)
// return 1 if successful else 0
// You do NOT need to have initialized the graphics environment 
// before you call this function
{
 FILE *fp ;

 fp = fopen ((char *)filename,"r") ;
 if (fp == NULL) {
   printf("Get_Image_Dimensions_From_File_X cannot open file %s\n",
                                                     (char *)filename) ;
   return 0 ;
 }

 // assumes full color but uses full 32 bits per pixel
 int header_size, file_version, format, depth ;
 int width,height ;

 header_size = fgetintB(fp) ;
 file_version = fgetintB(fp) ;
 format = fgetintB(fp) ;
 depth = fgetintB(fp) ;
 width =  fgetintB(fp) ;
 height =  fgetintB(fp) ;

 d[0] = width ;
 d[1] = height ;

 fclose(fp) ;

 return 1 ;
}





int Get_Pixel_X (double Dx, double Dy)
// return the 32 bit pixel value...assumes x,y are legal
// i.e. it is NOT safe
// (an illegal x,y now gives 0 instead of reading outside the buffer)
{
  int x = (int)Dx ;
  int y = (int)Dy ;

  if ((x < 0) || (x >= Xx_Pix_width) || (y < 0) || (y >= Xx_Pix_height))
    return 0 ;

  FPT_Sync_Pixmap() ;

  return (int)FPT_Read_Pixmap_Pixel(x, Xx_Pix_height - 1 - y) ;
}



int Get_Pixel_SAFE_X (double Dx, double Dy, int pixel[1])
// return 1 if successful, else 0
{
  int x = (int)Dx ;
  int y = (int)Dy ;

  if ((x < 0) || (x >= Xx_Pix_width) || (y < 0) || (y >= Xx_Pix_height))
    return 0 ;

  FPT_Sync_Pixmap() ;

  pixel[0] = (int)FPT_Read_Pixmap_Pixel(x, Xx_Pix_height - 1 - y) ;

  return 1 ;
}




/////////////////////////////////////////////////////////////////
// suppose there were just 4 colors, 0,1,2,3
// [0.00, 0.25) -> 0
// [0.25, 0.50) -> 1
// [0.50, 0.75) -> 2
// [0.75, 1.00] -> 3
// 0 -> middle of [0.00, 0.25)
// 1 -> middle of [0.25, 0.50)
// 2 -> middle of [0.50, 0.75)
// 3 -> middle of [0.75, 1.00)



int Set_Color_Rgb_X (int r, int g, int b)
{
  unsigned long int p ;

  if (r < 0) r = 0 ; else if (r > 255) r = 255 ;
  if (g < 0) g = 0 ; else if (g > 255) g = 255 ;
  if (b < 0) b = 0 ; else if (b > 255) b = 255 ;

  p = (r << 16) | (g  << 8) | (b) ;
  SDL_SetRenderDrawColor(SdlPixmapRenderer, (Uint8)r, (Uint8)g, (Uint8)b, SDL_ALPHA_OPAQUE) ;

  // new
  Current_Red_Int   = r ;
  Current_Green_Int = g ;
  Current_Blue_Int  = b ;
  Current_Color_Pixel = p ;

  return 1 ;
}



int Set_Color_Rgb_DX (double dr, double dg, double db)
{
  int r,g,b ;

  if (dr < 0.0) dr = 0.0 ; else if (dr > 1.0) dr = 1.0 ;
  if (dg < 0.0) dg = 0.0 ; else if (dg > 1.0) dg = 1.0 ;
  if (db < 0.0) db = 0.0 ; else if (db > 1.0) db = 1.0 ;

  r = (int)(256*dr) ;
  g = (int)(256*dg) ;
  b = (int)(256*db) ;

  Set_Color_Rgb_X (r,g,b) ;

  return 1 ;  
}




int Convert_Pixel_To_rgbI_X (int pixel, int rgbI[3]) 
// rgbI[] values in 0-255
// return 1 if successful, else 0
{
  rgbI[2] = pixel & 0xff ;
  rgbI[1] = (pixel >> 8) & 0xff ;
  rgbI[0] = (pixel >> 16) & 0xff ;
  return 1 ;
}


int Convert_rgbI_To_rgb_X (int rgbI[3], double rgb[3]) 
// convert rgbI[] in 0-255 to rgb[] in 0.0 - 1.0
// return 1 if successful, else 0
{
  double d ;
  d = 0.5/256.0 ;
  // see above discussion of middle of intervals for purpose of d
  rgb[0] = rgbI[0] / 256.0 + d ;
  rgb[1] = rgbI[1] / 256.0 + d ;
  rgb[2] = rgbI[2] / 256.0 + d ;

  return 1 ;  
}



int XImage_to_Display (XImage *pxim, double Dx, double Dy)
// Put lower left corner of file into the graphics window at (x,y).
// return 1 if successful else 0
{
  int x = (int)Dx ;
  int y = (int)Dy ;

  int image_width, image_height ;
  int srcx,srcy,destx,desty ;
  int transfer_width, transfer_height ;

  image_width = pxim->width ;
  image_height = pxim->height ;
  //  printf("%d %d\n",image_width,image_height) ;

  if (image_height <= Xx_Pix_height - y) {

    transfer_height = image_height ;
    srcx = 0 ;
    srcy = 0 ;
    destx = x ;
    desty = Xx_Pix_height - y - image_height ;
    if (image_width <= Xx_Pix_width - x) { transfer_width = image_width ; }
    else { transfer_width = Xx_Pix_width - x ;}

  } else {

    transfer_height = Xx_Pix_height - y ;
    srcx = 0 ;
    srcy = image_height - (Xx_Pix_height - y) ;
    destx = x ;
    desty = 0 ;
    if (image_width <= Xx_Pix_width - x) { transfer_width = image_width ; }
    else { transfer_width = Xx_Pix_width - x ;}

  }


  return FPT_Put_XImage (pxim,
             srcx, srcy, destx, desty,
             transfer_width, transfer_height) ;
}



XImagePointer Get_ximage_of_display()
// should be used with caution...
// XImage pxim = Get_ximage_of_display() ;
// later on, should do
// XDestroyImage(pxim)
// when done with ximage or could create memory leak
// The image is a copy : 32 bits per pixel, row 0 at the top, 0x00RRGGBB,
// stored least significant byte first.
{
  XImage *pxim ;
  int x, y ;
  unsigned char *out ;

  pxim = (XImage *)malloc(sizeof(XImage)) ;
  if (pxim == NULL) return NULL ;

  pxim->width = Xx_Pix_width ;
  pxim->height = Xx_Pix_height ;
  pxim->xoffset = 0 ;
  pxim->format = 2 ;               // ZPixmap
  pxim->byte_order = 0 ;           // LSBFirst
  pxim->bitmap_unit = 32 ;
  pxim->bitmap_bit_order = 0 ;
  pxim->bitmap_pad = 32 ;
  pxim->depth = 24 ;
  pxim->bits_per_pixel = 32 ;
  pxim->bytes_per_line = Xx_Pix_width * 4 ;
  pxim->red_mask   = 0x00ff0000 ;
  pxim->green_mask = 0x0000ff00 ;
  pxim->blue_mask  = 0x000000ff ;

  pxim->data = (char *)malloc((size_t)pxim->bytes_per_line * pxim->height) ;
  if (pxim->data == NULL) { free(pxim) ; return NULL ; }

  FPT_Sync_Pixmap() ;

  out = (unsigned char *)pxim->data ;
  for (y = 0 ; y < Xx_Pix_height ; y++) {
    const Uint32 *line = (const Uint32 *)((const Uint8 *)SdlPixmap->pixels
                                          + (size_t)y * SdlPixmap->pitch) ;
    for (x = 0 ; x < Xx_Pix_width ; x++) {
      Uint32 p = line[x] ;
      *out++ = (unsigned char)(p & 0xff) ;
      *out++ = (unsigned char)((p >> 8) & 0xff) ;
      *out++ = (unsigned char)((p >> 16) & 0xff) ;
      *out++ = 0 ;
    }
  }

  return pxim ;
}






//====================================================================
// G stuff :



/////////////////////////////////////////////////////////////////////
// the G_ routines are graphics related and should
// not be called unless G_init_graphics has been called first
/////////////////////////////////////////////////////////////////////
// Xx following are merely pointers
// which are initialized by G_Init
// Xx actual space for the pointers is declared here
// Xx header file has these pointers declared as "extern"
/////////////////////////////////////////////////////////////////////

int (* G_close) () ;
// terminate the graphics


int (* G_display_image) () ;
// make drawing visible if it already isn't
// in some environments, this might not do anything
// in others it might copy a buffer and/or do other
// synchronizing tasks


int (* Gi_events) (int *d) ;

int (* G_events) (double *d) ;



// int (* G_resize_window) (int request[2], int actual[2]) ;
// request[0] = desired width
// request[1] = desired heigth
// actual[0] = width you actually got
// actual[1] = height you actuall got
// added jan 23, 2014
// removed July 28, 2022 seemed unused and underlying
// X subroutine was problematic under some versions of the server


int (* G_change_pen_dimensions) (double w, double h) ;
// return 0 if illegal w,h specified, otherwise 1


int (* Gi_get_current_window_dimensions) (int *dimentsions) ;
// return 1 if successful
// needs to be passed an array of two ints


int (* G_get_current_window_dimensions) (double *dimentsions) ;
// return 1 if successful
// needs to be passed an array of two doubles


int (* Gi_rgb) (int r, int g, int b) ;
// assumes r,g,b are ints in [0,255]

int (* G_rgb) (double r, double g, double b) ;
// assumes r,g,b are doubles in [0, 1]


/////////////////////////////////////////////////////////////////////
// Xx next batch are based on the ability to repeatedly
//  plot a single pixel
/////////////////////////////////////////////////////////////////////

int (* G_pixel) (double x, double y) ;
// return 1 always
// This is not guaranteed to be safe


int (* G_point) (double x, double y) ;
// return 1 always
// This is SAFE.
// Draws a thick point whose dimensions are controlled by
// int G_change_pen_dimensions (double w, double h).

int (* G_circle) (double a, double b, double r) ;
// always return 1
// capable of drawing a circle with thick outline

int (* G_unclipped_line) (double ixs, double iys, double ixe, double iye) ;
// return 1 always
// This is SAFE.
// Capable of drawing a thick line.
// This is safe because it depends on G_point (which is SAFE)
// but because it is unclipped, this code could waste a great
// deal of time trying to plot lots of points outside the window.


int (* G_line) (double ixs, double iys, double ixe, double iye) ;
// return 0 if line clipped away entirely, else return 1
// This is SAFE.
// Capable of drawing a thick line.
// This also clips
// Note that the clipping occurs only for a thin, "perfect"
// line, not for a possibly thick line, but the safety feature
// of G_point that will actually plot a thick point, keeps the
// entire code safe.


int (* Gi_polygon) (int *x, int *y, int numpts) ; 
// return 1 always
// capable of drawing a polygon with thick outline

int (* G_polygon) (double *x, double *y, double numpts) ;
// provided as an alternative for passing arrays of doubles
// return 1 always
// capable of drawing a polygon with thick outline


int (* G_triangle) (double x0, double y0, double x1, double y1, double x2, double y2) ; 
// return value it inherits from G_polygon
// capable of drawing a triangle with thick outline


int (* G_rectangle) (double xleft, double yleft, double width, double height) ; 
// return value it inherits from G_polygon
// capable of drawing a rectangle with thick outline



/////////////////////////////////////////////////////////////////////
// This batch are based on the ability to repeatedly
// draw single pixel horizontal lines
/////////////////////////////////////////////////////////////////////


int (* G_single_pixel_horizontal_line) (double x0, double x1, double y) ;
// return 1 always
// This is not guaranteed to be safe


int (* G_clear) () ; 
// return 1 always


int (* G_fill_circle) (double a, double b, double r) ;
// always return 1


int (* G_unclipped_fill_polygon) (double *xx, double *yy, double n) ;
// return 0 if size needs to be truncated (unusual), else 1 
// This is SAFE


int (* Gi_fill_polygon) (int *xx, int *yy, int n) ;
// return 0 if size needs to be truncated (unusual), 
// or if clipping is used,  otherwise return 1
// This is SAFE
// AND it clips


int (* G_fill_polygon) (double *xx, double *yy, double n) ;
// provided as an alternative for passing arrays of doubles
// return 0 if size needs to be truncated (unusual), 
// or if clipping is used,  otherwise return 1
// This is SAFE
// AND it clips


int (* G_fill_triangle) (double x0, double y0, double x1, double y1, double x2, double y2) ; 
// return value it inherits from G_fill_polygon


int (* G_fill_rectangle) (double xleft, double yleft, double width, double height) ;
// return value it inherits from G_fill_polygon


int (* G_font_pixel_height) () ;
// return the font height in pixels






// the void * pointers below allow for passing in 
// either an array of characters (usual usage)
// but also, perhaps, an double array of packed 
// characters

int (* G_string_pixel_width) (const void *s) ;
// return the length in pixles of the string s

int (* G_draw_string) (const void *one_line_of_text, double LLx, double LLy) ;
// draw a single line of text beginning at (LLx,LLy) which specifies
// the coordinates of the lower left corner of the bounding box
// of the text


int (* G_draw_text) (
               int num_lines_of_text,
               const void  *lines_of_text, // an array of pointers
               double startx, 
               double starty,
               double height,
               double x_over_y_ratio,
               double extra_space_between_letters_fraction,
               double extra_space_between_lines_fraction) ;


int (* G_save_image_to_file) (const void *filename) ;
// return 1 if successful, else 0

int (* G_get_image_from_file) (const void *filename, double x, double y) ;
// return 1 if successful, else 0



int (* G_get_pixel) (double x, double y) ;
// return the 32 bit pixel value...assumes x,y are legal
// i.e. it is NOT safe

int (* G_get_pixel_SAFE) (double x, double y, int pixel[1]) ;
// return 1 if successful, else 0

int (* G_convert_pixel_to_rgbI) (int pixel, int rgbI[3]) ;
// rgbI[] values in 0-255
// return 1 if successful, else 0

int (* G_convert_rgbI_to_rgb) (int rgbI[3], double rgb[3]) ;
// convert rgbI[] in 0-255 to rgb[] in 0.0 - 1.0
// return 1 if successful, else 0



///////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////
// Below are actual functions
///////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////


int  G_init_graphics (double w, double h)
// G_init_graphics has the task of connecting this interface
// with actual routines that can do the work in a
// specific environment, e.g. X11 or Windows or whatever
{
 int s ;

 G_close = Close_Down_X ;

 G_display_image = Copy_Buffer_And_Flush_X ;

 Gi_events = Get_Events_X ;

 G_events = Get_Events_DX ;

 // G_resize_window = Resize_window_X ;

 G_change_pen_dimensions =  Change_Pen_Dimensions_X ;

 Gi_get_current_window_dimensions = Get_Current_Dimensions_X ;

 G_get_current_window_dimensions = Get_Current_Dimensions_DX ;

 Gi_rgb = Set_Color_Rgb_X ;

 G_rgb = Set_Color_Rgb_DX ;

 G_pixel = Point_X ;

 G_point = Safe_Point_X ;

 G_circle = Circle_X ;

 G_unclipped_line = Line_X ;

 // G_line = Line_X ;
 G_line = Safe_Line_X ;

 Gi_polygon = Polygon_X ; 

 G_polygon = Polygon_DX ;

 G_triangle = Triangle_X ; 

 G_rectangle = Rectangle_X ; 

 G_single_pixel_horizontal_line = Horizontal_Single_Pixel_Line_X ;

 G_clear = Clear_Buffer_X ;

 G_fill_circle =  Fill_Circle_X ;

 G_unclipped_fill_polygon =  Fill_Polygon_DX ; 

 Gi_fill_polygon = Fill_Polygon_X ; 

 G_fill_polygon = Fill_Polygon_DX ; 

 G_fill_triangle = Fill_Triangle_X ;

 G_fill_rectangle = Fill_Rectangle_X ;

 G_font_pixel_height = Font_Pixel_Height_X ;

 G_string_pixel_width = String_Pixel_Width_X ;

 G_draw_string = Draw_String_X ;

 G_draw_text = Draw_Text_X ;

 G_save_image_to_file = Save_Image_To_File_X ;

 G_get_image_from_file = Get_Image_From_File_X ;

 G_get_pixel = Get_Pixel_X ;

 G_get_pixel_SAFE = Get_Pixel_SAFE_X ;

 G_convert_pixel_to_rgbI = Convert_Pixel_To_rgbI_X ;

 G_convert_rgbI_to_rgb = Convert_rgbI_To_rgb_X ;

 s = Init_X(w,h) ;

 return s ;
}


///////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////


// The following functions are built on top of G
// not directly on top of the underlying
// video system


int Gi_wait_click(int p[2])
{
  int sig ;

  G_display_image();  
  do {
    sig = Gi_events(p) ;
  }  while (sig != -3) ;

  return sig ;
}



int G_wait_click(double p[2])
{
  int sig ;
  int pi[2] ;

  sig = Gi_wait_click(pi) ;
  p[0] = pi[0] ;
  p[1] = pi[1] ;
  
  return sig ;
}



int G_wait_key()
{
  int p[2] ;
  int sig ;

  G_display_image();  
  do {
    sig = Gi_events(p) ;
  }  while (sig < 0) ;

  return sig ;
}




int G_no_wait_key()
// if key has been hit, return non-negative (ascii) value
// return negative if key has NOT been hit  (some other action or no action)
{
  int p[2] ;
  int sig ;
  sig = Gi_events(p) ;
  return sig ;
}










/////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////
/////////////////////////////////////////////////////////////////
// Added Aug 28, 2012



static int sector(double xcenter, double ycenter, double radius, 
                  double start_radians, double end_radians,
                  double *x, double *y,
	          int num_pts_in_full_circle) 
{
  int num,j ;
  double theta,delta ;

  //  printf("start = %lf  end = %lf\n",start_radians,end_radians) ;

  delta = end_radians - start_radians ;
  if (delta < 0) return 0 ;
  if (delta > 2*M_PI) return 0 ;

  num = (int)(num_pts_in_full_circle*delta/(2*M_PI)) ;

  //  printf("delta = %lf  num = %d\n",delta,num) ;

  if (num < 1) { num = 1 ; }
  else if (num > 500) { num = 500 ; }

  //  printf("new num = %d\n",num) ;

  j = 0 ; 
  while (j <= num) {
    theta = start_radians + j*delta/num;

    // printf("j = %d  theta = %lf\n",j,theta) ;

    x[j] = xcenter + radius*cos(theta) ;
    y[j] = ycenter + radius*sin(theta) ;

    j++ ;
  }
  x[j] = xcenter ;y[j] = ycenter ; j++ ;

  return j ;
}



int G_sector(double xcenter, double ycenter, double radius, 
             double start_radians, double end_radians)
{
  int num_pts_in_full_circle, n ;
  double x[500+3],y[500+3] ;

  num_pts_in_full_circle = 500 ;

  n = sector(xcenter,ycenter,radius,start_radians,end_radians,
             x,y,num_pts_in_full_circle) ;

  // normally, n == num_pts_in_full_circle + 1 

  if (n <= 0) {
    printf("Sector flaw\n") ;
  } else {
    G_polygon(x,y,n) ;
  }

  return 1 ;
}




int G_fill_sector(double xcenter, double ycenter, double radius, 
                  double start_radians, double end_radians)
{
  int num_pts_in_full_circle, n ;
  double x[500+3],y[500+3] ;

  num_pts_in_full_circle = 500 ;

  n = sector(xcenter,ycenter,radius,start_radians,end_radians,
             x,y,num_pts_in_full_circle) ;

  // normally, n == num_pts_in_full_circle + 1 

  if (n <= 0) {
    printf("Sector flaw\n") ;
  } else {
    G_fill_polygon(x,y,n) ;
  }

  return 1 ;
}



/////////////////////////////////////////////////////////////////

static double mouse_values[2] ;


int G_wait_mouse()
// save off mouse click in reserved variables
{
  G_wait_click(mouse_values) ;
  return 1 ;  
}



double G_x_mouse()
// return x coordinate of last G_wait_mouse
{
  return mouse_values[0] ;
}



double G_y_mouse()
// return y coordinate of last G_wait_mouse
{
  return mouse_values[1] ;
}




//====================================================================
// Time :  


int get_timeI (int *hms)
// hms had better be at least 3 ints long
// returns 1 for success, 0 for failure
// which is the opposite of what the standard
// gettimeofday returns
{
 int failure ;
 struct timeval Tp, *tp ;
 struct timezone Tzp, *tzp ;
 time_t  numseconds, *clock ;
 struct tm *x ;

 tp = &Tp ;
 tzp = &Tzp ;
 failure = gettimeofday(tp,tzp) ; // 1 for fail, 0 for success
 numseconds = tp-> tv_sec ;
 clock = &numseconds ;

 x =  localtime(clock) ; 

 hms[0] =     x->tm_hour ;
 hms[1] =     x->tm_min ;
 hms[2] =     x->tm_sec ;

 return (1 - failure) ;

}




int get_timeD (double *hms)
// hms had better be at least 3 doubles long
// returns 1 for success, 0 for failure
// which is the opposite of what the standard
// gettimeofday returns
{
 int ihms[3] ;
 int s ;

 s = get_timeI (ihms) ;

 hms[0] = ihms[0] ;
 hms[1] = ihms[1] ;
 hms[2] = ihms[2] ;

 return s ;
}



int get_time (double *hms)
// synonym for get_timeD
{
  int s ;
  s = get_timeD(hms) ;
  return s ;
}


int G_get_time (double *hms)
// another synonym for get_timeD
{
  int s ;
  s = get_timeD(hms) ;
  return s ;
}




/////////////////////////////////////////////////////////////////
// bmp file support
/////////////////////////////////////////////////////////////////




static unsigned char bmp_header[54] = {
0x42,0x4D,
0x00,0x00,0x00,0x00, // size of bmp file-overwrite
0x00,0x00,
0x00,0x00,
0x36,0x00,0x00,0x00,
0x28,0x00,0x00,0x00,
0x00,0x00,0x00,0x00, // width of bitmap in pixels-overwrite
0x00,0x00,0x00,0x00, // height of bitmap in pixles-overwrite
0x01,0x00,
0x18,0x00,
0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00, // size of raw bmp data after this bmp_header
0x13,0x0B,0x00,0x00,
0x13,0x0B,0x00,0x00,
0x00,0x00,0x00,0x00,
0x00,0x00,0x00,0x00,
} ;




static void store_int_as_little_endian (int n, int p)
{
  unsigned char h ;

  h = n % 256 ;  bmp_header[p] = h ; 

  p++ ;
  n = n / 256 ;
  h = n % 256 ;  bmp_header[p] = h ; 

  p++ ;
  n = n / 256 ;
  h = n % 256 ;  bmp_header[p] = h ; 

  p++ ;
  n = n / 256 ;
  h = n % 256 ;  bmp_header[p] = h ; 

}


static int get_int_from_little_endian (int p)
{
  int a,b,c,d,r ;

  a = bmp_header[p++] ;
  b = bmp_header[p++] ;
  c = bmp_header[p++] ;
  d = bmp_header[p++] ;

  // probably all of the mask anding is not necessary
  r = ((d << 24) & 0xff000000) |
      ((c << 16) & 0x00ff0000) |
      ((b <<  8) & 0x0000ff00) |
              (a & 0x000000ff) ;


  return r ;
}







int pixel_to_byte_rgb (int pix, char Brgb[3]) 
// Always return 1
{
  Brgb[0] = (char) ((pix >> 16) & 0xff) ;
  Brgb[1] = (char) ((pix >>  8) & 0xff) ;
  Brgb[2] = (char) ((pix      ) & 0xff) ;

  return 1 ;
}




int G_save_to_bmp_file (char *fname)
// return 1 if successful, otherwise return 0 
// (probably because the file could not be opened)
{

  //==================================  
  // X11 stuff
  XImage *pxim ;
  pxim = Get_ximage_of_display() ;
  //==================================


  FILE *f ;
  int s ;

  f = fopen(fname,"wb") ;
  if (f == NULL) {
    printf("G_save_to_bmp_file : can't open file %s\n",fname) ;
    XDestroyImage(pxim) ;
    return 0 ;
  }


  
  int bmp_header_size = 54 ;
  int width_of_bitmap_in_pixels = Xx_Pix_width ;
  int height_of_bitmap_in_pixels = Xx_Pix_height ;
  int rowsize ;
  rowsize = 3*width_of_bitmap_in_pixels ; // 3 bytes per pixel
  rowsize = ((rowsize+3)/4)*4 ; // 4 byte boundary

  int size_of_raw_bmp_data = rowsize*height_of_bitmap_in_pixels ;
  int size_of_bmp_file = size_of_raw_bmp_data + bmp_header_size ;

  // modify bmp_header as appropriate
  store_int_as_little_endian (size_of_bmp_file,0x02) ;
  store_int_as_little_endian (width_of_bitmap_in_pixels,0x12) ;
  store_int_as_little_endian (height_of_bitmap_in_pixels,0x16) ;
  store_int_as_little_endian (size_of_raw_bmp_data,0x22) ;


  // output the bmp_header
  int i,c,x,y,count ;
  for (i = 0 ; i < 54 ; i++) {
    c = bmp_header[i] ;  fputc(c,f) ;
  }


  // output the color data
  //  Pixel pix ;
  int p ;
  
  char Brgb[3] ;

  for (y = 0 ; y < height_of_bitmap_in_pixels ; y++) {
    count = 0 ; 
    for (x = 0 ; x < width_of_bitmap_in_pixels ; x++) {


      
      // pix = G_get_pixel(x,y) ;
      // pixel_to_byte_rgb(pix, Brgb) ;
      p = XGetPixel(pxim,x, Xx_Pix_height - 1 - y) ; // X11 stuff
      pixel_to_byte_rgb(p, Brgb) ;
      


      c = Brgb[2] ;   fputc(c,f) ; count++ ; // blue first
      c = Brgb[1] ;   fputc(c,f) ; count++ ;
      c = Brgb[0] ;   fputc(c,f) ; count++ ;
    }
    while (count < rowsize) {
      c = 0 ; fputc(c,f) ;
      count++ ;
    }
  }


  fclose(f) ;


  //==================================  
  // X11 stuff
  XDestroyImage(pxim) ; // lack of this was causing mem leaks when
  // many images were being saved for movies
  //==================================  
  
  FPT_Offer_Download(fname) ;  // browser : also offer the file as a download
  return 1 ;

}







int get_dimensions_of_bmp_file (char filename[], int dimensions[2])
// return 0 if failure, else return 1
{

  FILE *f ;
  f = fopen(filename,"r") ;
  if (f == NULL) {
    printf("G_display_bmp_file error : can't open file, %s\n",filename) ;
    return 0 ;
  }


  int bmp_header_size = 54 ;
  // header should be 54 bytes...read them
  int i,c ;
  for (i = 0 ; i < bmp_header_size ; i++) {
    c = fgetc(f) ;
    if (c == EOF) return 0 ;
    bmp_header[i] = (unsigned char) c ;
  }

  // check for the proper ID code
  if (bmp_header[0] != 0x42) return 0 ;
  if (bmp_header[1] != 0x4D) return 0 ;


  int size_of_bmp_file = get_int_from_little_endian (0x02) ;
  int width_of_bitmap_in_pixels = get_int_from_little_endian (0x12) ;
  int height_of_bitmap_in_pixels = get_int_from_little_endian (0x16) ;


  
  dimensions[0] = width_of_bitmap_in_pixels ;
  dimensions[1] = height_of_bitmap_in_pixels ;  
  fclose(f) ;
  return 1 ;
}






int G_display_bmp_file (char filename[], int xoffset, int yoffset)
// return 0 if failure, else return 1  
{

  FILE *f ;
  f = fopen(filename,"r") ;
  if (f == NULL) {
    printf("G_display_bmp_file error : can't open file, %s\n",filename) ;
    return 0 ;
  }


  

  int bmp_header_size = 54 ;
  // header should be 54 bytes...read them
  int i,c ;
  for (i = 0 ; i < bmp_header_size ; i++) {
    c = fgetc(f) ;
    if (c == EOF) return 0 ;
    bmp_header[i] = (unsigned char) c ;
  }

  // check for the proper ID code
  if (bmp_header[0] != 0x42) return 0 ;
  if (bmp_header[1] != 0x4D) return 0 ;


  int size_of_bmp_file = get_int_from_little_endian (0x02) ;
  int width_of_bitmap_in_pixels = get_int_from_little_endian (0x12) ;
  int height_of_bitmap_in_pixels = get_int_from_little_endian (0x16) ;
  int size_of_raw_bmp_data = get_int_from_little_endian (0x22) ;


  /////////////////////////////////////////////////////////

  int rowsize ;
  rowsize = 3*width_of_bitmap_in_pixels ; // 3 bytes per pixel
  rowsize = ((rowsize+3)/4)*4 ; // 4 byte boundary

  int computed_size_of_raw_bmp_data = rowsize*height_of_bitmap_in_pixels ;
  int computed_size_of_bmp_file = size_of_raw_bmp_data + bmp_header_size ;

  // do some checks
  if (computed_size_of_raw_bmp_data != size_of_raw_bmp_data ) {
    return 0 ;
  }

  if (computed_size_of_bmp_file != size_of_bmp_file ) {
    return 0 ;
  }


  
  // input the color data
  int y,count,x ;
  unsigned char r,g,b ;

  for (y = 0 ; y < height_of_bitmap_in_pixels ; y++) {
    count = 0 ; 
    for (x = 0 ; x < width_of_bitmap_in_pixels ; x++) {
      c = fgetc(f) ;
      if (c == EOF) return 0 ;
      b = (unsigned char) c ;
      count++ ;

      c = fgetc(f) ;
      if (c == EOF) return 0 ;
      g = (unsigned char) c ;
      count++ ;

      c = fgetc(f) ;
      if (c == EOF) return 0 ;
      r = (unsigned char) c ;
      count++ ;


      Gi_rgb(r,g,b) ;
      G_point(x+xoffset,y+yoffset) ;
      
    }
    while (count < rowsize) {
      c = fgetc(f) ;
      if (c == EOF) return 0 ;
      count++ ;
    }
  }

  c = fgetc(f) ;
  if (c != EOF) return 0 ;
  
  fclose(f) ;

  return 1 ;
}


/*

In an HSL color model, HSL stands for:

H (hue) : Hue is the color's position on the color wheel, measured in 
          degrees.

S (saturation) : Saturation represents a colors purtiy.  The higher the 
                 saturation the purer the color.  Scale is 0% to 100%

L (lightness) : Lightness represents the brightness of the color. As lightness
                increases the color appears brighter.  Scale is 0% to 100%

This program converts HSL space to RGB space using the following:

When 0 ≤ H < 360, 0 ≤ S ≤ 1 and 0 ≤ L ≤ 1:

C = (1 - |2L - 1|) × S

X = C × (1 - |(H / 60°) mod 2 - 1|)

m = L - C/2

(R',G',B') = 

(R,G,B) = ((R'+m)×255, (G'+m)×255,(B'+m)×255)
HSL to RGB color table

*/



void G_hsl(double h, double s, double l)
{
  // NOTE:  c is chroma
  //        Hue is converted to a segment of the color wheel, 0 through 6.
  //        This segment determines which face of the RGB cube contains the color.
  
  if (s < 0) {
    printf("Error : Saturation of %lf out of range 0 <= s <= 100, value made 0\n", s) ;
    s = 0 ; ;
  }

  if (s > 100) {
    printf("Error : Saturation of %lf out of range 0 <= s <= 100, value made 100\n", s) ;
    s = 100 ; ;
  }

  if (l < 0) {
    printf("Error : Lightness of %lf out of range 0 <= l <= 100, value made 0\n", l) ;
    l = 0 ; ;
  }

  if (l > 100) {
    printf("Error : Lightness of %lf out of range 0 <= l <= 100, value made 100\n", l) ;
    l = 100 ; ;
  }  


  double c, x, m, a ;
  double rp, gp, bp ;

  s = s/100.0 ;  l = l/100.0 ; // convert from percentage to decimal

  c = (1 - fabs(2*l - 1))*s ;
  x = c*(1 - fabs( fmod((h/60.0),2) - 1)) ;
  m = l - c/2.0 ;

  //  a = fmod(h,360) ;
  a = h ;
  while (a >= 360) { a = a - 360 ; }
  while (a < 0)    { a = a + 360 ; }  
  

  
  if(a < 60) {
    rp = c ; gp = x ; bp = 0 ;
  }
  else if(a < 120) {
    rp = x ; gp = c ; bp = 0 ;
  }
  else if(a < 180) {
    rp = 0 ; gp = c ; bp = x ;
  }
  else if(a < 240) {
    rp = 0 ; gp = x ; bp = c ;
  }
  else if(a < 300) {
    rp = x ; gp = 0 ; bp = c ;
  }
  else {
    rp = c ; gp = 0 ; bp = x ;
  }

  double r, g, b ;
  
  r = rp + m ;  g = gp + m ;  b = bp + m ;

  G_rgb(r,g,b) ;
  
}

//---------------------------------------------



double G_click_and_save_button_lower_left_x = 0 ;
double G_click_and_save_button_lower_left_y = 0 ;

double G_click_and_save_button_width  = 60 ;
double G_click_and_save_button_height = 40 ;

double G_click_and_save_button_red = 0.33 ;
double G_click_and_save_button_grn = 0.79 ;
double G_click_and_save_button_blu = 0.24 ;

double G_click_and_save_red = 0.92 ;
double G_click_and_save_grn = 0.53 ;
double G_click_and_save_blu = 0.72 ;

double G_click_and_save_dot_radius = 3 ;
int    G_click_and_save_draw_dots = 1 ; // 1 for yes, else don't draw
int    G_click_and_save_draw_lines = 1 ; // 1 for yes, else don't draw


int G_click_and_save (double x[], double y[])
{
  int n ;
  double P[2] ;

  G_rgb(G_click_and_save_button_red,
	G_click_and_save_button_grn,
	G_click_and_save_button_blu) ;
  G_fill_rectangle(
      G_click_and_save_button_lower_left_x,
      G_click_and_save_button_lower_left_y,
      G_click_and_save_button_width,
      G_click_and_save_button_height) ;

  
  G_rgb(G_click_and_save_red,
	G_click_and_save_grn,
	G_click_and_save_blu) ;
  G_wait_click(P);



  n = 0 ;
  while (1) {

    
    if (
         P[0] >= G_click_and_save_button_lower_left_x
	 &&
         P[0] <  G_click_and_save_button_lower_left_x +
                 G_click_and_save_button_width
	 &&
         P[1] >= G_click_and_save_button_lower_left_y
	 &&
         P[1] <  G_click_and_save_button_lower_left_y +
                 G_click_and_save_button_height

    ) { break ; } 


    
    x[n] = P[0] ;
    y[n] = P[1] ;

    if (G_click_and_save_draw_dots == 1) {    
      G_fill_circle(x[n],y[n],G_click_and_save_dot_radius) ;
    }
    
    if (G_click_and_save_draw_lines == 1) {
      if (n > 0) { G_line(x[n-1],y[n-1], x[n],y[n]) ;}
    }
    
    n++ ;
    G_wait_click(P) ;
  }

  return n ;
}



#endif

