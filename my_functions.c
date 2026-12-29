#include "FPToolkit_sdl3.c"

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