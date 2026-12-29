#include "FPToolkit.c"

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
		//G_line (0, gap * i, 799, gap * i);
		//G_line (gap * i, 0, gap * i, 799);
		G_line ( 0, gap * i, n * gap, 0);
		n = n - 1.0;	
	};

	// draw a lines
	/*
   	G_rgb (0.0, 1.0, 0.0) ; // green
   	G_line (0,200, 799,200 ) ;
	G_line (0,400, 799,400 ) ;
	G_line (0,600, 799,600 ) ;
	G_line (200,0, 200,799 ) ;
	G_line (400,0, 400,799 ) ;
	G_line (600,0, 600,799 ) ;
	*/


	int key ;
   	key =  G_wait_key() ; // pause so user can see results
}
