#include <stdio.h>
#include <stdlib.h>
#include <math.h>
#include <stdint.h>
#include <string.h>
#include "soc_symbolic.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// 3x3 Complex Matrix for SU(3) Color Gauge Link Variables
typedef struct {
    float r[3][3]; // Real part
    float i[3][3]; // Imaginary part
} ComplexMatrix3x3;

typedef struct {
    int N;                      // Lattice dimensions (N x N)
    float beta;                 // Gauge coupling constant beta = 6 / g^2
    ComplexMatrix3x3* links_x;  // Links in x-direction U_x(x, y)
    ComplexMatrix3x3* links_y;  // Links in y-direction U_y(x, y)
    float* energy_density;      // Local chromoelectric energy density 1 - 1/3 Re Tr(P)
    int qx, qy;                 // Primary Quark position (q1)
    int aqx, aqy;               // Primary Antiquark position (q1-bar)
    int string_snapped;         // String snapped flag (1 = snapped, 0 = intact)
    int q2x, q2y;               // Produced Quark position (q2)
    int aq2x, aq2y;             // Produced Antiquark position (q2-bar)
} QCDLattice;

static QCDLattice g_qcd = {0, 5.7f, NULL, NULL, NULL, 8, 16, 24, 16, 0, 0, 0, 0, 0};

// Identity SU(3) Matrix
static ComplexMatrix3x3 su3_identity(void) {
    ComplexMatrix3x3 m;
    memset(&m, 0, sizeof(m));
    for (int k = 0; k < 3; k++) m.r[k][k] = 1.0f;
    return m;
}

// SU(3) Matrix Multiplication: C = A * B
static ComplexMatrix3x3 su3_mult(ComplexMatrix3x3 a, ComplexMatrix3x3 b) {
    ComplexMatrix3x3 c;
    memset(&c, 0, sizeof(c));
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            for (int k = 0; k < 3; k++) {
                c.r[row][col] += a.r[row][k] * b.r[k][col] - a.i[row][k] * b.i[k][col];
                c.i[row][col] += a.r[row][k] * b.i[k][col] + a.i[row][k] * b.r[k][col];
            }
        }
    }
    return c;
}

// SU(3) Hermitian Conjugate (Dagger): C = A^dagger
static ComplexMatrix3x3 su3_dagger(ComplexMatrix3x3 a) {
    ComplexMatrix3x3 c;
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            c.r[row][col] =  a.r[col][row];
            c.i[row][col] = -a.i[col][row];
        }
    }
    return c;
}

// Re Tr(A) / 3
static float su3_re_tr_third(ComplexMatrix3x3 a) {
    return (a.r[0][0] + a.r[1][1] + a.r[2][2]) / 3.0f;
}

// Initialize QCD Lattice
void init_qcd_lattice(int grid_size, float beta) {
    if (g_qcd.links_x) {
        free(g_qcd.links_x);
        free(g_qcd.links_y);
        free(g_qcd.energy_density);
    }

    g_qcd.N = grid_size;
    g_qcd.beta = beta;
    int total_sites = grid_size * grid_size;

    g_qcd.links_x = (ComplexMatrix3x3*)malloc(total_sites * sizeof(ComplexMatrix3x3));
    g_qcd.links_y = (ComplexMatrix3x3*)malloc(total_sites * sizeof(ComplexMatrix3x3));
    g_qcd.energy_density = (float*)calloc(total_sites, sizeof(float));

    ComplexMatrix3x3 id = su3_identity();
    for (int i = 0; i < total_sites; i++) {
        g_qcd.links_x[i] = id;
        g_qcd.links_y[i] = id;
    }

    // Default Quark Pair
    g_qcd.qx  = grid_size / 4;
    g_qcd.qy  = grid_size / 2;
    g_qcd.aqx = (3 * grid_size) / 4;
    g_qcd.aqy = grid_size / 2;
}

// Update Quark-Antiquark Positions
void set_quark_pair(int qx, int qy, int aqx, int aqy) {
    g_qcd.qx = qx;
    g_qcd.qy = qy;
    g_qcd.aqx = aqx;
    g_qcd.aqy = aqy;
}

// Compute Plaquette Loop P_xy(x,y) = U_x(x,y) * U_y(x+1,y) * U_x^\dagger(x,y+1) * U_y^\dagger(x,y)
static ComplexMatrix3x3 compute_plaquette(int x, int y) {
    int N = g_qcd.N;
    int x_next = (x + 1) % N;
    int y_next = (y + 1) % N;

    int idx       = y * N + x;
    int idx_r     = y * N + x_next;
    int idx_u     = y_next * N + x;

    ComplexMatrix3x3 ux1 = g_qcd.links_x[idx];
    ComplexMatrix3x3 uy2 = g_qcd.links_y[idx_r];
    ComplexMatrix3x3 ux3_dag = su3_dagger(g_qcd.links_x[idx_u]);
    ComplexMatrix3x3 uy4_dag = su3_dagger(g_qcd.links_y[idx]);

    ComplexMatrix3x3 p12 = su3_mult(ux1, uy2);
    ComplexMatrix3x3 p123 = su3_mult(p12, ux3_dag);
    return su3_mult(p123, uy4_dag);
}

// Re-project 3x3 Complex Matrix back onto SU(3) Unitary Manifold using Gram-Schmidt
static void su3_unitarize(ComplexMatrix3x3* u) {
    // 1. Normalize Row 0
    float norm0 = 0.0f;
    for (int col = 0; col < 3; col++) {
        norm0 += u->r[0][col] * u->r[0][col] + u->i[0][col] * u->i[0][col];
    }
    norm0 = sqrtf(norm0) + 1e-9f;
    for (int col = 0; col < 3; col++) {
        u->r[0][col] /= norm0;
        u->i[0][col] /= norm0;
    }

    // 2. Orthogonalize Row 1 against Row 0: u1 = u1 - (u0* . u1) u0
    float dot_r = 0.0f, dot_i = 0.0f;
    for (int col = 0; col < 3; col++) {
        dot_r += u->r[0][col] * u->r[1][col] + u->i[0][col] * u->i[1][col];
        dot_i += u->r[0][col] * u->i[1][col] - u->i[0][col] * u->r[1][col];
    }
    for (int col = 0; col < 3; col++) {
        u->r[1][col] -= (dot_r * u->r[0][col] - dot_i * u->i[0][col]);
        u->i[1][col] -= (dot_r * u->i[0][col] + dot_i * u->r[0][col]);
    }

    // Normalize Row 1
    float norm1 = 0.0f;
    for (int col = 0; col < 3; col++) {
        norm1 += u->r[1][col] * u->r[1][col] + u->i[1][col] * u->i[1][col];
    }
    norm1 = sqrtf(norm1) + 1e-9f;
    for (int col = 0; col < 3; col++) {
        u->r[1][col] /= norm1;
        u->i[1][col] /= norm1;
    }

    // 3. Row 2 = Conjugate Cross Product (u0 x u1)*
    u->r[2][0] =  (u->r[0][1] * u->r[1][2] - u->i[0][1] * u->i[1][2]) - (u->r[0][2] * u->r[1][1] - u->i[0][2] * u->i[1][1]);
    u->i[2][0] = -(u->r[0][1] * u->i[1][2] + u->i[0][1] * u->r[1][2]) + (u->r[0][2] * u->i[1][1] + u->i[0][2] * u->r[1][1]);

    u->r[2][1] =  (u->r[0][2] * u->r[1][0] - u->i[0][2] * u->i[1][0]) - (u->r[0][0] * u->r[1][2] - u->i[0][0] * u->i[1][2]);
    u->i[2][1] = -(u->r[0][2] * u->i[1][0] + u->i[0][2] * u->r[1][0]) + (u->r[0][0] * u->i[1][2] + u->i[0][0] * u->r[1][2]);

    u->r[2][2] =  (u->r[0][0] * u->r[1][1] - u->i[0][0] * u->i[1][1]) - (u->r[0][1] * u->r[1][0] - u->i[0][1] * u->i[1][0]);
    u->i[2][2] = -(u->r[0][0] * u->i[1][1] + u->i[0][0] * u->r[1][1]) + (u->r[0][1] * u->i[1][0] + u->i[0][1] * u->r[1][0]);
}

// Helper: Calculate flux tube energy contribution for a single q-qbar pair
static float compute_single_tube_flux(int x, int y, int qx, int qy, int aqx, int aqy, float string_tension) {
    float dx_q = (float)(x - qx);
    float dy_q = (float)(y - qy);
    float dx_aq = (float)(x - aqx);
    float dy_aq = (float)(y - aqy);

    float r_q = sqrtf(dx_q * dx_q + dy_q * dy_q);
    float r_aq = sqrtf(dx_aq * dx_aq + dy_aq * dy_aq);

    float line_dx = (float)(aqx - qx);
    float line_dy = (float)(aqy - qy);
    float line_len = sqrtf(line_dx * line_dx + line_dy * line_dy) + 1e-5f;

    float proj = (dx_q * line_dx + dy_q * line_dy) / line_len;
    float perp_dist = 0.0f;

    if (proj <= 0.0f) {
        perp_dist = r_q;
    } else if (proj >= line_len) {
        perp_dist = r_aq;
    } else {
        perp_dist = fabsf(dx_q * line_dy - dy_q * line_dx) / line_len;
    }

    return string_tension * expf(-perp_dist * 0.9f);
}

// Perform Metropolis Thermalization Sweeps with Boltzmann Acceptance & String Snapping
void step_qcd_lattice(float dt, int sweeps) {
    if (!g_qcd.links_x) return;

    int N = g_qcd.N;
    float noise_scale = 0.05f / sqrtf(g_qcd.beta + 0.1f);

    for (int sweep = 0; sweep < sweeps; sweep++) {
        for (int y = 0; y < N; y++) {
            for (int x = 0; x < N; x++) {
                int idx = y * N + x;

                // 1. Evaluate Old Plaquette Action
                ComplexMatrix3x3 p_old = compute_plaquette(x, y);
                float s_old = 1.0f - su3_re_tr_third(p_old);

                // Propose trial update to link_x
                ComplexMatrix3x3 old_link_x = g_qcd.links_x[idx];
                float noise_r = (float)(rand() % 200 - 100) * 0.01f * noise_scale;
                float noise_i = (float)(rand() % 200 - 100) * 0.01f * noise_scale;

                g_qcd.links_x[idx].r[0][1] += noise_r;
                g_qcd.links_x[idx].i[0][1] += noise_i;
                su3_unitarize(&g_qcd.links_x[idx]);

                // 2. Evaluate New Plaquette Action
                ComplexMatrix3x3 p_new = compute_plaquette(x, y);
                float s_new = 1.0f - su3_re_tr_third(p_new);
                float ds = s_new - s_old;

                // 3. Metropolis Boltzmann Acceptance Check: P = min(1, e^(-beta * dS))
                float accept_prob = (ds <= 0.0f) ? 1.0f : expf(-g_qcd.beta * ds * 10.0f);
                float rand_val = (float)rand() / (float)RAND_MAX;

                if (rand_val > accept_prob) {
                    // Reject update -> restore old link
                    g_qcd.links_x[idx] = old_link_x;
                }
            }
        }
    }

    // Check String Snapping Condition: Separation L > L_snap (14 lattice units)
    float separation = sqrtf((float)((g_qcd.qx - g_qcd.aqx) * (g_qcd.qx - g_qcd.aqx) +
                                    (g_qcd.qy - g_qcd.aqy) * (g_qcd.qy - g_qcd.aqy)));
    float snap_threshold = 14.0f;

    if (separation > snap_threshold) {
        g_qcd.string_snapped = 1;

        // Calculate midpoint for q'-qbar' pair creation
        int mx = (g_qcd.qx + g_qcd.aqx) / 2;
        int my = (g_qcd.qy + g_qcd.aqy) / 2;

        int dir_x = (g_qcd.aqx > g_qcd.qx) ? 1 : -1;
        int dir_y = (g_qcd.aqy > g_qcd.qy) ? 1 : -1;

        // Produced Antiquark qbar' pairs with q1
        g_qcd.aq2x = mx - dir_x;
        g_qcd.aq2y = my - dir_y;

        // Produced Quark q' pairs with q1bar
        g_qcd.q2x = mx + dir_x;
        g_qcd.q2y = my + dir_y;
    } else {
        g_qcd.string_snapped = 0;
    }

    // Compute Chromoelectric Field Energy Density + String Tension
    float string_tension = 1.0f / (g_qcd.beta * 0.2f + 0.1f);

    for (int y = 0; y < N; y++) {
        for (int x = 0; x < N; x++) {
            int idx = y * N + x;
            ComplexMatrix3x3 p = compute_plaquette(x, y);
            float gauge_energy = 1.0f - su3_re_tr_third(p);
            float flux_tube = 0.0f;

            if (g_qcd.string_snapped) {
                // String Snapped: Two separate Meson flux tubes (q1-aq2) and (q2-aq1)
                float tube1 = compute_single_tube_flux(x, y, g_qcd.qx, g_qcd.qy, g_qcd.aq2x, g_qcd.aq2y, string_tension);
                float tube2 = compute_single_tube_flux(x, y, g_qcd.q2x, g_qcd.q2y, g_qcd.aqx, g_qcd.aqy, string_tension);
                flux_tube = (tube1 > tube2) ? tube1 : tube2;
            } else {
                // Single intact flux tube (q1-aq1)
                flux_tube = compute_single_tube_flux(x, y, g_qcd.qx, g_qcd.qy, g_qcd.aqx, g_qcd.aqy, string_tension);
            }

            g_qcd.energy_density[idx] = gauge_energy * 0.3f + flux_tube;
        }
    }
}

// Copy Chromoelectric Field Density Buffer for Python Visualizer
void get_chromoelectric_density(float* out_density) {
    if (!g_qcd.energy_density) return;
    memcpy(out_density, g_qcd.energy_density, g_qcd.N * g_qcd.N * sizeof(float));
}

// Get String Snapping Status and Pair Production Coordinates
void get_string_snap_info(int* out_snapped, int* out_q2x, int* out_q2y, int* out_aq2x, int* out_aq2y) {
    *out_snapped = g_qcd.string_snapped;
    *out_q2x    = g_qcd.q2x;
    *out_q2y    = g_qcd.q2y;
    *out_aq2x   = g_qcd.aq2x;
    *out_aq2y   = g_qcd.aq2y;
}

// Free Memory
void free_qcd_lattice(void) {
    if (g_qcd.links_x) {
        free(g_qcd.links_x);
        free(g_qcd.links_y);
        free(g_qcd.energy_density);
        g_qcd.links_x = NULL;
    }
    g_qcd.N = 0;
}
