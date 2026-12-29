// Starter programs.  All of them use  #include "FPToolkit_sdl3.c"  exactly like the
// programs you compile on your own computer, so you can copy them back and forth.
export const TEMPLATE = `#include "FPToolkit_sdl3.c"

int main()
{
   G_init_graphics(600, 600) ;      // open a 600 x 600 window

   G_rgb(0, 0, 0) ;  G_clear() ;    // black background

   G_rgb(1, 0.5, 0) ;               // orange pen  (red, green, blue : 0 to 1)
   G_fill_circle(300, 300, 120) ;

   G_wait_key() ;                   // wait for a key press, then finish
   return 0 ;
}
`;

export const EXAMPLES = [
  { file: "shapes.c", title: "Shapes and colors", desc: "Points, lines, rectangles, triangles, circles and polygons.",
    code: `#include "FPToolkit_sdl3.c"
#include <math.h>

int main()
{
   double x[5], y[5], a ;
   int i ;

   G_init_graphics(600, 600) ;

   G_rgb(0.12, 0.12, 0.18) ;  G_clear() ;

   G_rgb(1, 1, 1) ;                         // white lines
   G_line(20, 20, 580, 580) ;
   G_line(20, 580, 580, 20) ;

   G_rgb(0.9, 0.2, 0.2) ;   G_rectangle(60, 60, 140, 90) ;
   G_rgb(0.2, 0.6, 1.0) ;   G_fill_rectangle(60, 450, 140, 90) ;

   G_rgb(1, 0.85, 0.1) ;    G_fill_triangle(250, 80,  350, 80,  300, 170) ;
   G_rgb(0.3, 0.9, 0.5) ;   G_triangle(250, 430,  350, 430,  300, 520) ;

   G_rgb(1, 0.5, 0) ;       G_circle(450, 150, 60) ;
                            G_fill_circle(450, 450, 60) ;

   // a star : the five corners of a pentagon, joined in the order 0, 2, 4, 1, 3
   G_rgb(0.8, 0.4, 1.0) ;
   for (i = 0 ; i < 5 ; i++) {
      a = 2 * M_PI * (2 * i) / 5 + M_PI / 2 ;
      x[i] = 300 + 90 * cos(a) ;
      y[i] = 300 + 90 * sin(a) ;
   }
   G_fill_polygon(x, y, 5) ;

   G_rgb(1, 1, 1) ;
   G_draw_string("Press any key to finish", 20, 585) ;
   G_wait_key() ;
   return 0 ;
}
` },
  { file: "clicks.c", title: "Click to draw", desc: "Connects the points you click.  Click near a corner to stop.",
    code: `#include "FPToolkit_sdl3.c"

int main()
{
   double p[2], last[2] ;
   int n = 0 ;

   G_init_graphics(600, 600) ;
   G_rgb(0.08, 0.1, 0.16) ;  G_clear() ;
   G_rgb(1, 1, 1) ;
   G_draw_string("Click to add points.  Click in the top-left corner to stop.", 10, 580) ;

   while (1) {
      G_wait_click(p) ;                       // waits, then fills in p[0] = x, p[1] = y
      if (p[0] < 30 && p[1] > 570) break ;    // top-left corner : quit

      G_rgb(1, 0.4, 0.2) ;
      G_fill_circle(p[0], p[1], 4) ;
      if (n > 0) { G_rgb(0.4, 0.9, 1) ;  G_line(last[0], last[1], p[0], p[1]) ; }
      last[0] = p[0] ;  last[1] = p[1] ;
      n++ ;
   }

   printf("You clicked %d points.\\n", n) ;
   return 0 ;
}
` },
  { file: "bounce.c", title: "Bouncing ball (animation)", desc: "Draw a frame, show it, wait a moment, repeat.",
    code: `#include "FPToolkit_sdl3.c"
#include <math.h>

int main()
{
   double x = 100, y = 300, vx = 4.1, vy = 2.7, r = 22 ;
   int w = 600, h = 400, frame ;

   G_init_graphics(w, h) ;

   for (frame = 0 ; frame < 1500 ; frame++) {
      G_rgb(0.05, 0.07, 0.12) ;  G_clear() ;         // erase the last frame

      G_rgb(0.2, 0.25, 0.35) ;                       // a floor line
      G_line(0, 30, w, 30) ;

      G_rgb(1, 0.55, 0.1) ;
      G_fill_circle(x, y, r) ;
      G_rgb(1, 0.9, 0.6) ;
      G_circle(x, y, r) ;

      G_display_image() ;                            // show the finished frame
      usleep(16000) ;                                // about 60 frames per second

      x += vx ;  y += vy ;
      if (x < r || x > w - r)  vx = -vx ;
      if (y < r + 30 || y > h - r) vy = -vy ;
      if (G_no_wait_key() >= 0) break ;             // a key was pressed (>= 0) ?  stop early
   }
   return 0 ;
}
` },
  { file: "sine.c", title: "Plot sine and cosine", desc: "Uses math.h to draw two curves with axes.",
    code: `#include "FPToolkit_sdl3.c"
#include <math.h>

int main()
{
   int w = 700, h = 400, px ;
   double t, prev_s, prev_c, s, c ;

   G_init_graphics(w, h) ;
   G_rgb(1, 1, 1) ;  G_clear() ;

   G_rgb(0.6, 0.6, 0.6) ;                       // axes
   G_line(0, h/2, w, h/2) ;
   G_line(20, 0, 20, h) ;

   for (px = 20 ; px < w ; px++) {
      t = (px - 20) / 100.0 ;                   // 100 pixels per unit
      s = h/2 + 150 * sin(t) ;
      c = h/2 + 150 * cos(t) ;
      if (px > 20) {
         G_rgb(0.85, 0.15, 0.15) ;  G_line(px-1, prev_s, px, s) ;
         G_rgb(0.15, 0.35, 0.9) ;   G_line(px-1, prev_c, px, c) ;
      }
      prev_s = s ;  prev_c = c ;
   }

   G_rgb(0.85, 0.15, 0.15) ;  G_draw_string("sin(t)", 40, 370) ;
   G_rgb(0.15, 0.35, 0.9) ;   G_draw_string("cos(t)", 40, 350) ;
   G_wait_key() ;
   return 0 ;
}
` },
  { file: "mandelbrot.c", title: "Mandelbrot set", desc: "A pixel-by-pixel picture, colored with G_hsl.",
    code: `#include "FPToolkit_sdl3.c"

int main()
{
   int w = 420, h = 360, px, py, i, maxit = 120 ;
   double cr, ci, zr, zi, t ;

   G_init_graphics(w, h) ;

   for (py = 0 ; py < h ; py++) {
      for (px = 0 ; px < w ; px++) {
         cr = -2.2 + 3.4 * px / w ;
         ci = -1.2 + 2.4 * py / h ;
         zr = 0 ;  zi = 0 ;
         for (i = 0 ; i < maxit && zr*zr + zi*zi < 4 ; i++) {
            t  = zr*zr - zi*zi + cr ;
            zi = 2*zr*zi + ci ;
            zr = t ;
         }
         if (i == maxit) G_rgb(0, 0, 0) ;
         else            G_hsl(360.0 * i / maxit, 90, 50) ;   // hue 0-360, saturation 0-100, lightness 0-100
         G_point(px, py) ;
      }
      if (py % 20 == 0) G_display_image() ;     // show progress now and then
   }
   G_display_image() ;
   G_wait_key() ;
   return 0 ;
}
` },
  { file: "hello_input.c", title: "Text only: names and numbers", desc: "No graphics: printf and scanf in the terminal.",
    code: `#include <stdio.h>

int main()
{
   char name[100] ;
   int n, i ;

   printf("What is your name? ") ;
   scanf("%99s", name) ;

   printf("Hello, %s!  How many squares should I print? ", name) ;
   scanf("%d", &n) ;

   for (i = 1 ; i <= n ; i++) printf("%2d squared is %4d\\n", i, i*i) ;
   return 0 ;
}
` },
  { file: "FPToolkitDemoB.c", title: "FPToolkit demo B", desc: "Shapes, two mouse clicks, and saving demo.bmp (it downloads).",
    code: `/*
    FPToolkitDemoB.c  : a tour of the basic drawing tools.
    Click twice in the window, then press a key.  The picture is saved as demo.bmp.
*/

#include "FPToolkit_sdl3.c"


int main()
{
   int    swidth, sheight ;
   double lowleftx, lowlefty, width, height ;
   double x[10], y[10] ;
   double numxy ;
   double a[20], b[20] ;
   double numab ;


   // must do this before you do 'almost' any other graphical tasks
   swidth = 400 ;  sheight = 600 ;
   G_init_graphics (swidth,sheight) ;  // interactive graphics


   // clear the screen in a given color
   G_rgb (0.3, 0.3, 0.3) ; // dark gray
   G_clear () ;


   // draw a point
   G_rgb (1.0, 0.0, 0.0) ; // red
   G_point (200, 580) ; // hard to see


   // draw a line
   G_rgb (0.0, 1.0, 0.0) ; // green
   G_line (0,0, swidth-1, sheight-1) ;


   // aligned rectangles
   G_rgb (0.0, 0.0, 1.0) ; // blue
   lowleftx = 200 ; lowlefty = 50 ; width = 10 ; height = 30 ;
   G_rectangle (lowleftx, lowlefty, width, height) ;
   lowleftx = 250 ;
   G_fill_rectangle (lowleftx, lowlefty, width, height) ;


   // triangles
   G_rgb (1.0, 1.0, 0.0) ; // yellow
   G_triangle (10, 300,  40,300,  60,250) ;
   G_fill_triangle (10,100,  40,100,  60,150) ;


   // circles
   G_rgb (1.0, 0.5, 0.0) ; // orange
   G_circle (100, 300, 75) ;
   G_fill_circle (370, 200, 50) ;


   // polygons
   G_rgb (0.0, 0.0, 0.0) ; // black
   x[0] = 100 ;   y[0] = 100 ;
   x[1] = 100 ;   y[1] = 300 ;
   x[2] = 300 ;   y[2] = 300 ;
   x[3] = 300 ;   y[3] = 100 ;
   x[4] = 200 ;   y[4] = 175 ;
   numxy = 5 ;
   G_polygon (x,y,numxy) ;


   G_rgb (0.4, 0.2, 0.1) ; // brown
   a[0] = 300 ;   b[0] = 400 ;
   a[1] = 350 ;   b[1] = 450 ;
   a[2] = 275 ;   b[2] = 500 ;
   a[3] = 125 ;   b[3] = 400 ;
   numab = 4 ;
   G_fill_polygon (a,b,numab) ;



   //===============================================

   double p[2], q[2] ;

   G_rgb(1,0,0) ;

   G_wait_click(p) ;
   G_fill_circle(p[0],p[1],2) ;

   G_wait_click(q) ;
   G_fill_circle(q[0],q[1],2) ;

   G_rgb(0,1,0.5) ;
   G_line(p[0],p[1], q[0],q[1]) ;

   int key ;
   key =  G_wait_key() ; // pause so user can see results

   G_save_to_bmp_file("demo.bmp") ;
}
` },
];
