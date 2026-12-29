#include "FPToolkit_sdl3.c"
#include <math.h>

#define WIDTH  1000.0
#define HEIGHT 1000.0

#define PP_STEP   0.001
#define FRAME_US  30000        // pause between frames (microseconds)

#define SPREAD 0.75             // +/- range for b, c, d around their base values

// ranges

double pmin[4] = { -2.0-SPREAD,  1.45,            -0.453,       -1.12-SPREAD } ;
double pmax[4] = { -1.0+SPREAD,  1.45+(SPREAD*2), -0.453+SPREAD,       -1.12 } ;

void clifford(double x, double y,
              double *nx, double *ny,
              double a, double b, double c, double d)
{
   *nx = sin(a*y) + c*cos(a*x) ;
   *ny = sin(b*x) + d*cos(b*y) ;
}

// BURN_IN points
#define BURN_IN 1000

// auto_placer
void attractor_bounds(long npoints,
                      double a, double b, double c, double d,
                      double *cx, double *cy, double *dx, double *dy)
{
   double x = 0.1, y = 0.1 ;
   double nx, ny ;
   double minx, maxx, miny, maxy ;
   long i ;

   minx = maxx = miny = maxy = 0 ;

   for (i = 0 ; i < BURN_IN + npoints ; i++) {
      clifford(x, y, &nx, &ny, a, b, c, d) ;
      x = nx ;  y = ny ;

      if (i < BURN_IN) continue ;

      if (x < minx) minx = x ;
      if (x > maxx) maxx = x ;
      if (y < miny) miny = y ;
      if (y > maxy) maxy = y ;
   }

   *cx = (minx + maxx)/2 ;  *dx = maxx - minx ;
   *cy = (miny + maxy)/2 ;  *dy = maxy - miny ;
}

void draw_attractor(long npoints,
                    double a, double b, double c, double d)
{
   double x = 0.1, y = 0.1 ;
   double nx, ny ;
   double cx, cy, ddx, ddy ;
   double step, sx, sy, px, py ;
   long i ;

   // smoothed fit, carried across frames:
   static double sm_cx = 0, sm_cy = 0, sm_big = 0 ;
   static int first = 1 ;

   #define FIT_SMOOTH 1     // 0 = frozen, 1 = no smoothing

   attractor_bounds(npoints, a, b, c, d, &cx, &cy, &ddx, &ddy) ;

   double big = (ddx > ddy) ? ddx : ddy ;
   if (big <= 0) big = 1 ;

   if (first) {
      sm_cx = cx ;  sm_cy = cy ;  sm_big = big ;
      first = 0 ;
   }
   else {
      sm_cx += FIT_SMOOTH * (cx    - sm_cx) ;
      sm_cy += FIT_SMOOTH * (cy    - sm_cy) ;
      sm_big += FIT_SMOOTH * (big - sm_big) ;
   }

   step = 0.9 * ((WIDTH < HEIGHT) ? WIDTH : HEIGHT) / sm_big ;
   sx = WIDTH/2  - sm_cx*step ;
   sy = HEIGHT/2 - sm_cy*step ;

   G_rgb(1.0, 0.8, 0.2) ;      // pen: warm gold

   for (i = 0 ; i < BURN_IN ; i++) {
      clifford(x, y, &nx, &ny, a, b, c, d) ;
      x = nx ;  y = ny ;
   }

   for (i = 0 ; i < npoints ; i++) {
      clifford(x, y, &nx, &ny, a, b, c, d) ;
      x = nx ;  y = ny ;

      px = sx + x*step ;
      py = sy + y*step ;
      G_point(px, py) ;
   }
}

int main()
{
   long npoints = 300000 ;                // points per frame (speed knob)

   double p[4] ;                          // a, b, c, d
   double pd[4] = { +1.0, +1.0, +1.0, +1.0 } ;   // ping-pong directions
   int k ;

   for (k = 0 ; k < 4 ; k++) { p[k] = pmin[k] ; }

   G_init_graphics(WIDTH, HEIGHT) ;

   while (1) {

      printf("a = %6.3f   b = %6.3f   c = %6.3f   d = %6.3f\n",
             p[0], p[1], p[2], p[3]) ;

      G_rgb(0, 0, 0) ;  G_clear() ;
      draw_attractor(npoints, p[0], p[1], p[2], p[3]) ;
      G_display_image() ;

      usleep(FRAME_US) ;                  // pace the animation

      for (k = 0 ; k < 4 ; k++) {

         p[k] += pd[k]*PP_STEP ;

         // ping-pong the animation
         if (p[k] >= pmax[k]) { p[k] = pmax[k] ; pd[k] = -1.0 ; }
         else if (p[k] <= pmin[k]) { p[k] = pmin[k] ; pd[k] = +1.0 ; }
      }
   }

   return 0 ;
}