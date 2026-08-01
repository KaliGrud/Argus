#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "soc_symbolic.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

typedef struct {
    int N;             // Grid dimensions (N x N)
    float wave_speed;  // Wave phase speed
    float* u_curr;     // Current wave amplitude field u(t)
    float* u_prev;     // Previous wave amplitude field u(t - dt)
    float* u_next;     // Next wave amplitude field u(t + dt)
    float* metric_g;   // Pre-computed Hyperbolic Poincaré conformal metric scale g(x,y)
} HyperbolicWaveGrid;

static HyperbolicWaveGrid g_wave = {0, 1.0f, NULL, NULL, NULL, NULL};

// Initialize Hyperbolic Poincaré Disk Wave Grid
void init_hyperbolic_wave_grid(int grid_size, float wave_speed) {
    if (g_wave.u_curr) {
        free(g_wave.u_curr);
        free(g_wave.u_prev);
        free(g_wave.u_next);
        free(g_wave.metric_g);
    }

    g_wave.N = grid_size;
    g_wave.wave_speed = wave_speed;
    int total_cells = grid_size * grid_size;

    g_wave.u_curr   = (float*)calloc(total_cells, sizeof(float));
    g_wave.u_prev   = (float*)calloc(total_cells, sizeof(float));
    g_wave.u_next   = (float*)calloc(total_cells, sizeof(float));
    g_wave.metric_g = (float*)calloc(total_cells, sizeof(float));

    // Compute Hyperbolic Metric Factor g(x, y) = 4.0 / (1.0 - (x^2 + y^2))^2
    for (int y = 0; y < grid_size; y++) {
        float ny = ((float)y / (float)(grid_size - 1)) * 2.0f - 1.0f; // Range [-1, 1]
        for (int x = 0; x < grid_size; x++) {
            float nx = ((float)x / (float)(grid_size - 1)) * 2.0f - 1.0f; // Range [-1, 1]
            float r2 = nx * nx + ny * ny;
            int idx = y * grid_size + x;

            if (r2 < 0.96f) { // Inside Poincaré Disk boundary
                float denom = 1.0f - r2;
                g_wave.metric_g[idx] = 4.0f / (denom * denom);
            } else {
                g_wave.metric_g[idx] = 0.0f; // Outside boundary condition
            }
        }
    }
}

// Inject a wave pulse source at (gx, gy)
void pulse_wave_source(int gx, int gy, float amplitude) {
    if (!g_wave.u_curr || gx < 0 || gx >= g_wave.N || gy < 0 || gy >= g_wave.N) return;
    int idx = gy * g_wave.N + gx;
    g_wave.u_curr[idx] += amplitude;
    g_wave.u_prev[idx] += amplitude; // Set zero initial velocity du/dt = 0
}

// 3-Term Recursion Wave Solver on Poincaré Disk
void step_hyperbolic_wave(float dt, float damping) {
    if (!g_wave.u_curr) return;

    int N = g_wave.N;
    float c2 = g_wave.wave_speed * g_wave.wave_speed;
    float dx = 2.0f / (float)(N - 1); // Grid spatial step dx in range [-1, 1]
    float dx2 = dx * dx;

    for (int y = 1; y < N - 1; y++) {
        for (int x = 1; x < N - 1; x++) {
            int idx = y * N + x;
            float g_factor = g_wave.metric_g[idx];

            if (g_factor <= 0.0001f) {
                g_wave.u_next[idx] = 0.0f;
                continue;
            }

            // Physical 5-point discrete Laplacian stencil: (u_x+1 + u_x-1 + u_y+1 + u_y-1 - 4*u) / dx^2
            float laplacian = (g_wave.u_curr[idx - 1] + g_wave.u_curr[idx + 1] +
                               g_wave.u_curr[idx - N] + g_wave.u_curr[idx + N] -
                               4.0f * g_wave.u_curr[idx]) / dx2;

            // Hyperbolic metric scaled wave equation step
            float c2_eff = c2 / g_factor;
            float acceleration = c2_eff * laplacian;

            // 3-Term Time Recursion integration: u(t+dt) = 2*u(t) - u(t-dt) + acc*dt^2
            float u_new = (2.0f * g_wave.u_curr[idx] - (1.0f - damping) * g_wave.u_prev[idx] + acceleration * dt * dt) / (1.0f + damping);
            g_wave.u_next[idx] = u_new;
        }
    }

    // Cycle wave buffers (u_prev <= u_curr, u_curr <= u_next)
    float* temp = g_wave.u_prev;
    g_wave.u_prev = g_wave.u_curr;
    g_wave.u_curr = g_wave.u_next;
    g_wave.u_next = temp;
}

// Copy wave field buffer for Python visualizer
void get_wave_field(float* out_field) {
    if (!g_wave.u_curr) return;
    memcpy(out_field, g_wave.u_curr, g_wave.N * g_wave.N * sizeof(float));
}

// Free memory
void free_hyperbolic_wave_grid(void) {
    if (g_wave.u_curr) {
        free(g_wave.u_curr);
        free(g_wave.u_prev);
        free(g_wave.u_next);
        free(g_wave.metric_g);
        g_wave.u_curr = NULL;
    }
    g_wave.N = 0;
}
