#include "FPToolkit_sdl3.c"
// 60 degree * (M_PI/180.0) is the radian conversion
// next class solar system animation

typedef struct {
   double x0; double y0;
   double x1; double y1;
   double x2; double y2;
   double x3; double y3;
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
   
   p.x0 += 300.0; p.y0 += 300.0; p.x1 += 300.0; p.y1 += 300.0;
   p.x2 += 300.0; p.y2 += 300.0; p.x3 += 300.0; p.y3 += 300.0;
   return p;
}
int main()
{
   Polygon myPolygon;
   double degree;
   printf("boop: ");
	scanf("%lf", &degree);
   double theta = degree * (M_PI/180.0);
   double frame = 0.0;
   
   G_init_graphics(600, 600) ;      // open a 600 x 600 window
   G_rgb(0, 0, 0) ;  G_clear() ;    // black background
   G_rgb(1, 0.5, 0) ;               // orange pen  (red, green, blue : 0 to 1)

   //step = theta;
   myPolygon.x0 = myPolygon.x3 = 200;
   myPolygon.x1 = myPolygon.x2 = 400;
   myPolygon.y0 = myPolygon.y1 = 200;
   myPolygon.y2 = myPolygon.y3 = 400;
   
   while(frame >= 0){
      
      G_line(myPolygon.x0, myPolygon.y0, myPolygon.x1, myPolygon.y1);
      G_line(myPolygon.x1, myPolygon.y1, myPolygon.x2, myPolygon.y2);
      G_line(myPolygon.x2, myPolygon.y2, myPolygon.x3, myPolygon.y3);
      G_line(myPolygon.x3, myPolygon.y3, myPolygon.x0, myPolygon.y0);
      G_wait_key();
      
      double amplitude = 0.5;
      double speed = 0.2;
      double s = 1.0 + amplitude * cos(frame * speed);
      
      myPolygon = new_square(myPolygon, theta, s);
      G_rgb(0, 0, 0) ;  G_clear() ;    // black background
      G_rgb(1, 0.5, 0) ;               // orange pen  (red, green, blue : 0 to 1)
      
      frame += 1.0;
   }

   G_wait_key() ;                   // wait for a key press, then finish
   return 0 ;
}
