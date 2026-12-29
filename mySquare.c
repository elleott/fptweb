#include "FPToolkit_sdl3.c"
#include "my_functions.c"

int main()
{
   G_init_graphics(600, 600) ;      // open a 600 x 600 window
   G_rgb(0, 0, 0) ;  G_clear() ;    // black background
   G_rgb(1, 0.5, 0) ;               // orange pen  (red, green, blue : 0 to 1)

   double p[2], q[2] ;
   
   G_wait_click(p) ;
   G_fill_circle(p[0],p[1],2) ;

   G_wait_click(q) ;
   G_fill_circle(q[0],q[1],2) ;   

   G_line(p[0],p[1], q[0],q[1]) ;
   
   int key ;   
   key =  G_wait_key() ;

   G_wait_key() ;                   // wait for a key press, then finish
   return 0 ;
}
