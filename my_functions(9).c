#include "FPToolkit_sdl3.c"
void G_cycle_color(void)
// Cycle colors from 0,0,0 -> 1,0,0 -> 1,1,0 -> 1,1,1 -> 0,0,0
{
    static int channel = 0;
    static double r=0.0, g=0.0, b=0.0;
    
    if (channel == 0) {
        r += 0.1;
        if (r > 1.0) {
            r = 1.0;
            channel = 1;
        }
    } else if (channel == 1) {
        g += 0.1;
        if (g > 1.0) {
            g = 1.0;
            channel = 2;
        }
    } else {
        b += 0.1;
        if (b > 1.0) {
            b = 1.0;
            channel = 0;
            r = g = b = 0.0;
        }
    }
    
    G_rgb (r, g, b);
    return;
}
void myLine(double x0, double y0, double x1, double y1) {
   double t = 0.001;
   double x, y;
   while(t < 1){
      G_cycle_color();
      x = x0 + t * (x1 -x0);
      y = y0 + t * (y1 - y0);
      G_point(x,y);
      t = t + 0.001;
   }
}
void trytri(double x1, double y1, 
            double x2, double y2, 
            double x3, double y3, double depth) {
   
   if (depth > 0) {
      G_line(x1, y1, x2, y2) ;
      G_line(x2, y2, x3, y3) ;
      G_line(x3, y3, x1, y1) ;
      double mx1 = (x1 + x2) / 2;
      double my1 = (y1 + y2) / 2;
      double mx2 = (x2 + x3) / 2;
      double my2 = (y2 + y3) / 2;
      double mx3 = (x3 + x1) / 2;
      double my3 = (y3 + y1) / 2;
      
      trytri(mx1, my1, mx2, my2, mx3, my3, depth - 1);
   }
   return ;
}
void sierTri(double x1, double y1, 
            double x2, double y2, 
            double x3, double y3, double depth) {
   
   if (depth > 0) {
      double mx1 = (x1 + x2) / 2;
      double my1 = (y1 + y2) / 2;
      double mx2 = (x2 + x3) / 2;
      double my2 = (y2 + y3) / 2;
      double mx3 = (x3 + x1) / 2;
      double my3 = (y3 + y1) / 2;
      myLine(x1, y1, x2, y2) ;
      myLine(x2, y2, x3, y3) ;
      myLine(x3, y3, x1, y1) ;
      sierTri(x1, y1, mx1, my1, mx3, my3, depth - 1);
      sierTri(mx1, my1, x2, y2, mx2, my2, depth - 1);
      sierTri(mx3, my3, mx2, my2, x3, y3, depth - 1);
   }
   return ;
}
void mySquare(double x0, double y0, double x1, double y1){
   double x2, y2, x3, y3, dx, dy ;
   
   dx = x1 - x0 ;
   dy = y1 - y0 ;
   
   x2 = x1 - dy ;
   y2 = y1 + dx ;
   
   x3 = x0 - dy ;
   y3 = y0 + dx ;
   
   G_line(x0, y0, x1, y1) ;
   G_line(x1, y1, x2, y2) ;
   G_line(x2, y2, x3, y3) ;
   G_line(x3, y3, x0, y0) ;
   
   return ;
}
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