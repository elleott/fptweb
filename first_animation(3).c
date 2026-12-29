#include "FPToolkit_sdl3.c"
// 60 degree * (M_PI/180.0) is the radian conversion
// next class solar system animation

typedef struct {
   double x0, y0, x1, y1, x2, y2, x3, y3;
} Polygon;
static void rotatePoint(double *x, double *y, double theta, double s)
{
   double oldx = *x;
   *x = s * (cos(theta)*oldx - sin(theta)**y);
   *y = s * (sin(theta)*oldx + cos(theta)**y);
}

Polygon new_square(Polygon p, double theta, double s)
{
   // translate to origin
   p.x0 -= 300.0; p.y0 -= 300.0; p.x1 -= 300.0; p.y1 -= 300.0;
   p.x2 -= 300.0; p.y2 -= 300.0; p.x3 -= 300.0; p.y3 -= 300.0;
   
   rotatePoint(&p.x0, &p.y0, theta, s);
   rotatePoint(&p.x1, &p.y1, theta, s);
   rotatePoint(&p.x2, &p.y2, theta, s);
   rotatePoint(&p.x3, &p.y3, theta, s);
   
   // back to the center
   p.x0 += 300.0; p.y0 += 300.0; p.x1 += 300.0; p.y1 += 300.0;
   p.x2 += 300.0; p.y2 += 300.0; p.x3 += 300.0; p.y3 += 300.0;
   return p;
}
int main()
{
   double degree = 9.0;
   double theta = degree * (M_PI/180.0);
   double frame = 0.0;
   const double amp = 0.5;
   const double speed = 0.2;

   G_init_graphics(600, 600);
   G_rgb(0, 0, 0);  G_clear();
   G_rgb(1, 0.5, 0);

   Polygon base;
   base.x0 = base.x3 = 200;
   base.x1 = base.x2 = 400;
   base.y0 = base.y1 = 200;
   base.y2 = base.y3 = 400;

   double angle = 0.0;

   while (1) {
      double s = 1.0 + amp * cos(frame * speed);

      Polygon myPolygon = new_square(base, angle, s);
      
      G_line(myPolygon.x0, myPolygon.y0, myPolygon.x1, myPolygon.y1);
      G_line(myPolygon.x1, myPolygon.y1, myPolygon.x2, myPolygon.y2);
      G_line(myPolygon.x2, myPolygon.y2, myPolygon.x3, myPolygon.y3);
      G_line(myPolygon.x3, myPolygon.y3, myPolygon.x0, myPolygon.y0);
      G_wait_key();

      angle += theta;
      frame += 1.0;

      G_rgb(0, 0, 0);  G_clear();
      G_rgb(1, 0.5, 0);
   }
}