#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "soc_symbolic.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// 4D Particle structure aligned with 16-byte Vector4D concept
typedef struct {
    float x, y, z, w;     // 4D Spacetime Position (w = ct)
    float vx, vy, vz, vw; // 4D Velocity Vector
    uint8_t spin_state;   // Q8 Quaternion Spin ID (0x00 to 0x07)
    uint8_t reserved[3];  // Padding for 16-byte alignment
} Particle4D;

typedef struct {
    Particle4D* particles;
    int count;
    float time_elapsed;
} SwarmState;

static SwarmState g_swarm = {NULL, 0, 0.0f};

// Q8 Cayley Multiplication Table
static const uint8_t Q8_CAYLEY[8][8] = {
    // 1   -1    i   -i    j   -j    k   -k
    {0, 1, 2, 3, 4, 5, 6, 7}, // 1
    {1, 0, 3, 2, 5, 4, 7, 6}, // -1
    {2, 3, 1, 0, 6, 7, 5, 4}, // i
    {3, 2, 0, 1, 7, 6, 4, 5}, // -i
    {4, 5, 7, 6, 1, 0, 2, 3}, // j
    {5, 4, 6, 7, 0, 1, 3, 2}, // -j
    {6, 7, 4, 5, 3, 2, 1, 0}, // k
    {7, 6, 5, 4, 2, 3, 0, 1}  // -k
};

// Compute 4D Minkowski Spacetime Invariant Interval: ds^2 = -c^2 dt^2 + dx^2 + dy^2 + dz^2
double compute_minkowski_invariant(float x, float y, float z, float w_ct) {
    return (double)(x * x + y * y + z * z - w_ct * w_ct);
}

// Initialize 4D Relativistic Swarm
void init_particle_swarm(int n_particles) {
    if (g_swarm.particles) {
        free(g_swarm.particles);
    }
    g_swarm.count = n_particles;
    g_swarm.particles = (Particle4D*)malloc(n_particles * sizeof(Particle4D));
    g_swarm.time_elapsed = 0.0f;

    for (int i = 0; i < n_particles; i++) {
        // Distribute in a 4D hyper-ball
        float u1 = (float)rand() / RAND_MAX;
        float u2 = (float)rand() / RAND_MAX;
        float u3 = (float)rand() / RAND_MAX;
        float u4 = (float)rand() / RAND_MAX;

        float r = 2.5f * cbrtf(u1);
        float theta = u2 * 2.0f * (float)M_PI;
        float phi = acosf(2.0f * u3 - 1.0f);
        float psi = u4 * (float)M_PI;

        g_swarm.particles[i].x = r * sinf(psi) * sinf(phi) * cosf(theta);
        g_swarm.particles[i].y = r * sinf(psi) * sinf(phi) * sinf(theta);
        g_swarm.particles[i].z = r * sinf(psi) * cosf(phi);
        g_swarm.particles[i].w = r * cosf(psi);

        g_swarm.particles[i].vx = (float)(rand() % 100 - 50) * 0.005f;
        g_swarm.particles[i].vy = (float)(rand() % 100 - 50) * 0.005f;
        g_swarm.particles[i].vz = (float)(rand() % 100 - 50) * 0.005f;
        g_swarm.particles[i].vw = (float)(rand() % 100 - 50) * 0.005f;

        g_swarm.particles[i].spin_state = (uint8_t)(rand() % 8);
    }
}

// Apply 4D SO(4) Rotation Matrix & Relativistic Step
void step_relativistic_swarm(float dt, float angle_xy, float angle_zw) {
    if (!g_swarm.particles) return;

    g_swarm.time_elapsed += dt;

    float cos_xy = cosf(angle_xy);
    float sin_xy = sinf(angle_xy);
    float cos_zw = cosf(angle_zw);
    float sin_zw = sinf(angle_zw);

    for (int i = 0; i < g_swarm.count; i++) {
        Particle4D* p = &g_swarm.particles[i];

        // 1. Move particle along velocity vector
        p->x += p->vx * dt;
        p->y += p->vy * dt;
        p->z += p->vz * dt;
        p->w += p->vw * dt;

        // 2. SO(4) Hyper-Spherical Rotation (Double Rotation in XY and ZW planes)
        float rx = p->x * cos_xy - p->y * sin_xy;
        float ry = p->x * sin_xy + p->y * cos_xy;
        float rz = p->z * cos_zw - p->w * sin_zw;
        float rw = p->z * sin_zw + p->w * cos_zw;

        p->x = rx;
        p->y = ry;
        p->z = rz;
        p->w = rw;

        // 3. Discrete Q8 Cayley Spin Flip on boundary contact or periodic trigger
        if ((i + (int)(g_swarm.time_elapsed * 10)) % 40 == 0) {
            uint8_t flip_op = 2 + (i % 6); // Pick i, -i, j, -j, k, -k
            p->spin_state = Q8_CAYLEY[p->spin_state][flip_op];
        }
    }
}

// Get 4D Swarm State buffer for Python visualizer
void get_particle_swarm_data(float* out_coords, uint8_t* out_spins) {
    if (!g_swarm.particles) return;
    for (int i = 0; i < g_swarm.count; i++) {
        out_coords[i * 4 + 0] = g_swarm.particles[i].x;
        out_coords[i * 4 + 1] = g_swarm.particles[i].y;
        out_coords[i * 4 + 2] = g_swarm.particles[i].z;
        out_coords[i * 4 + 3] = g_swarm.particles[i].w;
        out_spins[i]           = g_swarm.particles[i].spin_state;
    }
}

// Clean up memory
void free_particle_swarm(void) {
    if (g_swarm.particles) {
        free(g_swarm.particles);
        g_swarm.particles = NULL;
    }
    g_swarm.count = 0;
}
