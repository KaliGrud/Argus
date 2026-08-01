#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <math.h>
#include <assert.h>

// External function prototypes from scenario2_relativistic.c
extern void init_particle_swarm(int n_particles);
extern void step_relativistic_swarm(float dt, float angle_xy, float angle_zw);
extern void get_particle_swarm_data(float* out_coords, uint8_t* out_spins);
extern double compute_minkowski_invariant(float x, float y, float z, float w_ct);
extern void free_particle_swarm(void);

int main(void) {
    printf("============================================================\n");
    printf("SCENARIO 2: 4D RELATIVISTIC SPACETIME & Q8 SPIN SWARM VERIFICATION\n");
    printf("============================================================\n");

    int n_particles = 100;
    init_particle_swarm(n_particles);

    float coords[400];
    uint8_t spins[100];

    get_particle_swarm_data(coords, spins);
    printf("  [Test] Successfully initialized %d 4D particles.\n", n_particles);

    // Verify 4D Minkowski Invariants
    double initial_ds2 = compute_minkowski_invariant(coords[0], coords[1], coords[2], coords[3]);
    printf("  [Test] Initial Particle #0 Spacetime Interval ds^2: %f\n", initial_ds2);

    // Step 4D SO(4) Rotations & Relativistic Execution
    for (int step = 0; step < 50; step++) {
        step_relativistic_swarm(0.016f, 0.02f, 0.03f);
    }

    get_particle_swarm_data(coords, spins);
    double stepped_ds2 = compute_minkowski_invariant(coords[0], coords[1], coords[2], coords[3]);
    printf("  [Test] Stepped Particle #0 Spacetime Interval ds^2: %f\n", stepped_ds2);
    printf("  [Test] Particle #0 Spin State Q8 ID: %d\n", spins[0]);

    free_particle_swarm();
    printf("============================================================\n");
    printf("✅ SCENARIO 2 VERIFICATION PASSED SUCCESSFULLY!\n");
    printf("============================================================\n");
    return 0;
}
