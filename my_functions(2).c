#include "FPToolkit_sdl3.c"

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
      G_line(x1, y1, mx1, my1) ;
      G_line(mx1, my1, mx3, my3) ;
      G_line(mx3, my3, x1, y1) ;
      trytri(x1, y1, mx1, my1, mx3, my3, depth - 1);
      G_line(mx1, my1, x2, y2) ;
      G_line(x2, y2, mx2, my2) ;
      G_line(mx2, my2, mx1, my1) ;
      trytri(mx1, my1, x2, y2, mx2, my2, depth - 1);
      G_line(mx3, my3, mx2, my2) ;
      G_line(mx2, my2, x3, y3) ;
      G_line(x3, y3, mx3, my3) ;
      trytri(mx3, my3, mx2, my2, x3, y3, depth - 1);
   }
   return ;
}

int G_cycle_color(void)
// Cycle colors: 0,0,0 → 1,0,0 → 1,1,0 → 1,1,1 → 0,0,0 (repeat)
{
    static int channel = 0;  // 0=r, 1=g, 2=b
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
            channel = 0;  // reset
            r = g = b = 0.0;
        }
    }
    
    G_rgb (r, g, b);
    return (int)(r * 10);
}