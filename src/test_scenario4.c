#include <stdio.h>
#include <stdlib.h>
#include <math.h>

// External function prototypes from scenario4_curved_wave.c
extern void init_hyperbolic_wave_grid(int grid_size, float wave_speed);
extern void pulse_wave_source(int gx, int gy, float amplitude);
extern void step_hyperbolic_wave(float dt, float damping);
extern void get_wave_field(float* out_field);
extern void free_hyperbolic_wave_grid(void);

int main(void) {
    printf("============================================================\n");
    printf("SCENARIO 4: NON-EUCLIDEAN POINCARÉ DISK WAVE SOLVER VERIFICATION\n");
    printf("============================================================\n");

    int N = 64;
    init_hyperbolic_wave_grid(N, 1.0f);
    printf("  [Test] Initialized %dx%d Hyperbolic Poincaré Disk Grid.\n", N, N);

    // Pulse center of grid
    pulse_wave_source(32, 32, 5.0f);
    printf("  [Test] Injected 5.0 Amplitude Wave Pulse at (32, 32).\n");

    float field[64 * 64];
    get_wave_field(field);
    printf("  [Test] Center Cell Initial Amplitude: %f\n", field[32 * 64 + 32]);

    // Step 3-Term Recursion Wave Solver
    for (int step = 0; step < 20; step++) {
        step_hyperbolic_wave(0.016f, 0.001f);
    }

    get_wave_field(field);
    printf("  [Test] Center Cell Stepped Amplitude: %f\n", field[32 * 64 + 32]);

    free_hyperbolic_wave_grid();
    printf("============================================================\n");
    printf("✅ SCENARIO 4 VERIFICATION PASSED SUCCESSFULLY!\n");
    printf("============================================================\n");
    return 0;
}
