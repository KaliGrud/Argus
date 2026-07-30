#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include "soc_symbolic.h"

#define GRID_DIM 24
#define NUM_SAMPLES (GRID_DIM * GRID_DIM) // 576 samples (18,432 bytes)

// Quantum Orbital Parameters (n, l, m)
typedef struct {
    uint8_t n; // Principal quantum number (1, 2, 3...)
    uint8_t l; // Orbital angular momentum (0=s, 1=p, 2=d...)
    int8_t  m; // Magnetic quantum number (-l ... +l)
} QuantumState;

// 3D Electron Density Cloud Point (32 bytes)
typedef struct {
    float x, y, z;
    float r, theta, phi;
    float psi;          // Wavefunction value \psi(r,\theta,\phi)
    float probability;  // |\psi|^2 probability density
} DensityPoint;

// System Memory & Hardware State (128 KB memory buffer)
typedef struct {
    uint8_t memory[131072];
    HandleTable director_handles;
    QuantumState active_state;
    DensityPoint cloud[NUM_SAMPLES];
    uint16_t step_count;
} Scenario3SoC;

static inline Mailbox* get_mailbox(Scenario3SoC* soc) {
    return (Mailbox*)&soc->memory[0x8000];
}

// Factorial helper for normalization
static float factorial(int n) {
    if (n <= 1) return 1.0f;
    float f = 1.0f;
    for (int i = 2; i <= n; i++) f *= i;
    return f;
}

// Associated Legendre Polynomial P_l^m(x) via 3-Term Recursion
float eval_associated_legendre(int l, int m, float x) {
    int abs_m = abs(m);
    if (abs_m > l) return 0.0f;

    float pmm = 1.0f;
    if (abs_m > 0) {
        float somx2 = sqrtf((1.0f - x) * (1.0f + x));
        float fact = 1.0f;
        for (int i = 1; i <= abs_m; i++) {
            pmm *= -fact * somx2;
            fact += 2.0f;
        }
    }
    if (l == abs_m) return pmm;

    float pmmp1 = x * (2 * abs_m + 1) * pmm;
    if (l == abs_m + 1) return pmmp1;

    float pll = 0.0f;
    for (int ll = abs_m + 2; ll <= l; ll++) {
        pll = ((2 * ll - 1) * x * pmmp1 - (ll + abs_m - 1) * pmm) / (ll - abs_m);
        pmm = pmmp1;
        pmmp1 = pll;
    }
    return pll;
}

// Associated Laguerre Polynomial L_k^\alpha(x) via 3-Term Recursion
float eval_associated_laguerre(int k, int alpha, float x) {
    if (k == 0) return 1.0f;
    if (k == 1) return 1.0f + alpha - x;

    float L0 = 1.0f;
    float L1 = 1.0f + alpha - x;
    float Lk = 0.0f;

    for (int i = 1; i < k; i++) {
        Lk = ((2 * i + 1 + alpha - x) * L1 - (i + alpha) * L0) / (i + 1);
        L0 = L1;
        L1 = Lk;
    }
    return L1;
}

// Full Hydrogenic Wavefunction \psi_{n,l,m}(r, \theta, \phi)
float eval_hydrogenic_psi(int n, int l, int m, float r, float theta, float phi) {
    float a0 = 1.0f;
    float rho = (2.0f * r) / (n * a0);

    int k = n - l - 1;
    int alpha = 2 * l + 1;
    float laguerre = eval_associated_laguerre(k, alpha, rho);

    float norm_r = sqrtf(powf(2.0f / (n * a0), 3) * (factorial(n - l - 1) / (2.0f * n * factorial(n + l))));
    float R_nl = norm_r * expf(-rho / 2.0f) * powf(rho, l) * laguerre;

    float legendre = eval_associated_legendre(l, m, cosf(theta));
    int abs_m = abs(m);
    float norm_y = sqrtf(((2 * l + 1) / (4.0f * M_PI)) * (factorial(l - abs_m) / factorial(l + abs_m)));
    
    float Y_lm = norm_y * legendre * cosf(m * phi);

    return R_nl * Y_lm;
}

// --- DIRECTOR INITIALIZATION ---
Scenario3SoC* create_scenario3_soc(uint8_t n, uint8_t l, int8_t m) {
    Scenario3SoC* soc = (Scenario3SoC*)malloc(sizeof(Scenario3SoC));
    memset(soc, 0, sizeof(Scenario3SoC));

    soc->active_state.n = n;
    soc->active_state.l = l;
    soc->active_state.m = m;

    int idx = 0;
    float r_max = n * n * 3.5f;
    for (int i = 0; i < GRID_DIM; i++) {
        for (int j = 0; j < GRID_DIM; j++) {
            float r = (i / (float)(GRID_DIM - 1)) * r_max + 0.1f;
            float theta = (j / (float)(GRID_DIM - 1)) * M_PI;
            float phi = (i * j % 8) * (M_PI / 4.0f);

            soc->cloud[idx].r = r;
            soc->cloud[idx].theta = theta;
            soc->cloud[idx].phi = phi;
            idx++;
        }
    }

    // Buffer A at 0x8080 (18,432 bytes), Buffer B at 0xD000
    soc->director_handles.entries[1] = (HandleEntry){.handle_id = 1, .phys_address = 0x8080, .size_bytes = sizeof(DensityPoint) * NUM_SAMPLES, .active = true};
    soc->director_handles.entries[2] = (HandleEntry){.handle_id = 2, .phys_address = 0xD000, .size_bytes = sizeof(DensityPoint) * NUM_SAMPLES, .active = true};

    memcpy(&soc->memory[0x8080], soc->cloud, sizeof(DensityPoint) * NUM_SAMPLES);
    return soc;
}

void free_scenario3_soc(Scenario3SoC* soc) {
    if (soc) free(soc);
}

// --- AUXILIARY CORE 1: PHYSICS CORE ---
BoundaryViolationCode execute_physics_quantum_wave(Scenario3SoC* soc, PhysAddr in_addr, PhysAddr out_addr, BufferSize size) {
    DensityPoint* in_pts = (DensityPoint*)&soc->memory[in_addr];
    DensityPoint* out_pts = (DensityPoint*)&soc->memory[out_addr];
    int count = size / sizeof(DensityPoint);

    int n = soc->active_state.n;
    int l = soc->active_state.l;
    int m = soc->active_state.m;

    for (int i = 0; i < count; i++) {
        out_pts[i] = in_pts[i];
        float psi = eval_hydrogenic_psi(n, l, m, in_pts[i].r, in_pts[i].theta, in_pts[i].phi);
        out_pts[i].psi = psi;
        out_pts[i].probability = psi * psi;
    }

    memcpy(in_pts, out_pts, size);
    memcpy(soc->cloud, out_pts, size);
    return VIOLATION_NONE;
}

// --- AUXILIARY CORE 2: GEOMETRY CORE ---
BoundaryViolationCode execute_geometry_spherical_transform(Scenario3SoC* soc, PhysAddr in_addr, BufferSize size) {
    DensityPoint* pts = (DensityPoint*)&soc->memory[in_addr];
    int count = size / sizeof(DensityPoint);

    for (int i = 0; i < count; i++) {
        pts[i].x = pts[i].r * sinf(pts[i].theta) * cosf(pts[i].phi);
        pts[i].y = pts[i].r * sinf(pts[i].theta) * sinf(pts[i].phi);
        pts[i].z = pts[i].r * cosf(pts[i].theta);
    }

    memcpy(soc->cloud, pts, size);
    return VIOLATION_NONE;
}

// --- AUXILIARY CORE 3: GRAPHICS CORE ---
BoundaryViolationCode execute_graphics_quantum_raster(Scenario3SoC* soc, PhysAddr in_addr, BufferSize size) {
    DensityPoint* pts = (DensityPoint*)&soc->memory[in_addr];
    int count = size / sizeof(DensityPoint);

    memset(&soc->memory[0xC000], 0, 256);

    float max_prob = 1e-6f;
    for (int i = 0; i < count; i++) {
        if (pts[i].probability > max_prob) max_prob = pts[i].probability;
    }

    for (int i = 0; i < count; i++) {
        float r_scale = soc->active_state.n * soc->active_state.n * 3.5f;
        int grid_x = (int)(((pts[i].x / r_scale) + 1.0f) * 7.5f);
        int grid_y = (int)(((pts[i].z / r_scale) + 1.0f) * 7.5f);

        if (grid_x < 0) grid_x = 0; if (grid_x > 15) grid_x = 15;
        if (grid_y < 0) grid_y = 0; if (grid_y > 15) grid_y = 15;

        uint16_t vram_offset = grid_y * 16 + grid_x;
        uint8_t intensity = (uint8_t)((pts[i].probability / max_prob) * 255.0f);

        if (intensity > soc->memory[0xC000 + vram_offset]) {
            soc->memory[0xC000 + vram_offset] = intensity;
        }
    }

    return VIOLATION_NONE;
}

// --- DIRECTOR STEP ROUTER ---
void director_step_quantum(Scenario3SoC* soc) {
    Mailbox* mbox = get_mailbox(soc);
    if (!(mbox->status & MAILBOX_FLAG_BUSY)) return;

    HandleEntry* in_entry = &soc->director_handles.entries[mbox->in_handle];
    HandleEntry* out_entry = &soc->director_handles.entries[mbox->out_handle];

    BoundaryViolationCode result = VIOLATION_NONE;

    switch (mbox->opcode) {
        case OP_THREE_TERM_RECURSION:
            result = execute_physics_quantum_wave(soc, in_entry->phys_address, out_entry->phys_address, in_entry->size_bytes);
            break;
        case OP_METRIC_TRANSFORM:
            result = execute_geometry_spherical_transform(soc, in_entry->phys_address, in_entry->size_bytes);
            break;
        case OP_DECAY_RASTER:
            result = execute_graphics_quantum_raster(soc, in_entry->phys_address, in_entry->size_bytes);
            break;
        default:
            result = VIOLATION_CONTAINMENT;
            break;
    }

    if (result == VIOLATION_NONE) {
        mbox->status = MAILBOX_FLAG_DONE;
        mbox->violation_code = VIOLATION_NONE;
    } else {
        mbox->status = MAILBOX_FLAG_VIOLATION;
        mbox->violation_code = result;
    }
}

void architect_post_quantum_directive(Scenario3SoC* soc, DirectiveOpcode op, HandleID in_h, HandleID out_h, uint16_t param) {
    Mailbox* mbox = get_mailbox(soc);
    mbox->opcode = op;
    mbox->in_handle = in_h;
    mbox->out_handle = out_h;
    mbox->param_word = param;
    mbox->violation_code = VIOLATION_NONE;
    mbox->status = MAILBOX_FLAG_BUSY;
    director_step_quantum(soc);
}

void compute_quantum_orbital(Scenario3SoC* soc) {
    soc->step_count++;
    architect_post_quantum_directive(soc, OP_THREE_TERM_RECURSION, 1, 2, 0);
    architect_post_quantum_directive(soc, OP_METRIC_TRANSFORM, 1, 2, 0);
    architect_post_quantum_directive(soc, OP_DECAY_RASTER, 1, 2, 0);
}

DensityPoint* get_quantum_cloud(Scenario3SoC* soc) {
    return (DensityPoint*)&soc->memory[0x8080];
}

uint8_t* get_quantum_vram(Scenario3SoC* soc) {
    return &soc->memory[0xC000];
}

void set_quantum_state(Scenario3SoC* soc, uint8_t n, uint8_t l, int8_t m) {
    soc->active_state.n = n;
    soc->active_state.l = l;
    soc->active_state.m = m;
    compute_quantum_orbital(soc);
}
