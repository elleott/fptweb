#include "FPToolkit_sdl3.c"

int main()
{
   G_init_graphics(600, 600) ;      // open a 600 x 600 window

   G_rgb(0, 0, 0) ;  G_clear() ;    // black background

   G_rgb(1, 0.5, 0) ;               // orange pen  (red, green, blue : 0 to 1)
   
   double p[2] , q[2], r[2] ;
   p[0], p[1] = 50;
   q[0] = 600 - 50; q[1] = 50;
   r[0] = q[0] - p[0] ; r[1] = 600 - 50 ;
   
   G_line(p[0], p[1], q[0], q[1]) ; 
   G_line(q[0], q[1], r[0], r[1]) ;
   G_line(r[0], r[1], p[0], p[1]) ;

   G_wait_key() ;                   // wait for a key press, then finish
   return 0 ;
}
