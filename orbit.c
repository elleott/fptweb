#include "FPToolkit_sdl3.c"

int main()
{
   G_init_graphics(600, 600);

   double x = 100.0;
   double vx = 24.0;
   double radius = 25.0;

   while (1) {
      G_rgb(0, 0, 0);  G_clear();
      
      if (vx > 0) {
         G_rgb(1, 1, 0); G_fill_circle(300, 300, 120);     // sun
         G_rgb(0, 0, 1); G_fill_circle(x, 300, radius);    // planet
      } else {
         G_rgb(0, 0, 1); G_fill_circle(x, 300, radius);    // planet
         G_rgb(1, 1, 0); G_fill_circle(300, 300, 120);     // sun
      }
      if(x < 300) radius += 7.0;
         else radius -= 7.0;
      G_wait_key();

      x += vx;
      if (x >= 500.0) { x = 500.0; vx = -vx; }
      if (x <= 100.0) { x = 100.0; vx = -vx; }
   }

   G_wait_key();
   return 0;
}