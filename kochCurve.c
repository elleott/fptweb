#include "FPToolkit_sdl3.c"
void kochCurve(double x0, double y0, double x1, double y1, double depth)
{
   double mx, my, dx, dy, thirdx, thirdy, x2, y2, x3, y3, x4, y4;

   if (depth <= 0) {
      G_line(x0, y0, x1, y1);
      return;
   }

   dx = x1 - x0;
   dy = y1 - y0;
   mx = x0 + dx / 2;
   my = y0 + dy / 2;
   thirdx = dx / 3;
   thirdy = dy / 3;
   x2 = x0 + thirdx;          y2 = y0 + thirdy;
   x3 = x2 + thirdx;          y3 = y2 + thirdy;
   x4 = mx - (sqrt(3.0)/6.0) * dy;
   y4 = my + (sqrt(3.0)/6.0) * dx;

   kochCurve(x0, y0, x2, y2, depth - 1);
   kochCurve(x2, y2, x4, y4, depth - 1);
   kochCurve(x4, y4, x3, y3, depth - 1);
   kochCurve(x3, y3, x1, y1, depth - 1);
}

int main()
{
   double depth;
   printf("boop: ");
	scanf("%lf", &depth);
   G_init_graphics(600, 600) ;      // open a 600 x 600 window

   G_rgb(0, 0, 0) ;  G_clear() ;    // black background

   G_rgb(1, 0.5, 0) ;               // orange pen  (red, green, blue : 0 to 1)
   
   double p[2], q[2] ;
   
   G_wait_click(p) ;
   //G_fill_circle(p[0],p[1],1) ;

   G_wait_click(q) ;
   //G_fill_circle(q[0],q[1],2) ;   

   kochCurve(p[0],p[1], q[0],q[1], depth) ;

   G_wait_key() ;                   // wait for a key press, then finish
   return 0 ;
}
