#include "FPToolkit_sdl3.c"

int main()
{
   double n;
	double n2;
	double gap;

	printf("boop: ");
	scanf("%lf", &n);

	gap = 800 / (n +1);
	n2 = n;
   
   G_init_graphics(800, 800);
   
   G_rgb(0,0,0);
	G_clear();
	G_rgb (0.0, 1.0, 0.0);
   
   for(int i=1; i<=n2; i++){
		G_line (0, gap * i, 799, gap * i);
		G_line (gap * i, 0, gap * i, 799);
	};

   G_wait_key() ;                   // wait for a key press, then finish
   return 0 ;
}
