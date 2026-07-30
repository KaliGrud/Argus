#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <math.h>
#include "soc_symbolic.h"

#define NUM_STARS 8
#define GRAVITY_G 4.0f

// 3D Particle / Star Record
typedef struct {
    float x, y, z;
    float vx, vy, vz;
    float mass;
    uint8_t spin_state; // Q8 group element (0..7)
} Particle;

// System Memory & Hardware State
typedef struct {
    uint8_t memory[65536];
    HandleTable director_handles;
    Particle stars[NUM_STARS];
    uint16_t step_count;
    int last_collision_a;
    int last_collision_b;
    uint8_t last_merged_spin;
    bool collision_occurred;
    int mode; // 0 = Cluster, 1 = Bound System
} Scenario1SoC;

// Helper to access Shared Mailbox at 0x8000
static inline Mailbox* get_mailbox(Scenario1SoC* soc) {
    return (Mailbox*)&soc->memory[0x8000];
}

// Cayley Table for Quaternion Group Q8
static const uint8_t CAYLEY_TABLE_Q8[8][8] = {
    {0, 1, 2, 3, 4, 5, 6, 7}, // 1
    {1, 0, 3, 2, 5, 4, 7, 6}, // -1
    {2, 3, 1, 0, 6, 7, 5, 4}, // i
    {3, 2, 0, 1, 7, 6, 4, 5}, // -i
    {4, 5, 7, 6, 1, 0, 2, 3}, // j
    {5, 4, 6, 7, 0, 1, 3, 2}, // -j
    {6, 7, 4, 5, 3, 2, 1, 0}, // k
    {7, 6, 5, 4, 2, 3, 0, 1}  // -k
};

static const char* Q8_NAMES[8] = {"1", "-1", "i", "-i", "j", "-j", "k", "-k"};

// --- DIRECTOR INITIALIZATION ---
void setup_soc_handles(Scenario1SoC* soc) {
    soc->director_handles.entries[1] = (HandleEntry){
        .handle_id = 1,
        .phys_address = 0x8080,
        .size_bytes = sizeof(Particle) * NUM_STARS,
        .active = true,
        .violated = false
    };

    soc->director_handles.entries[2] = (HandleEntry){
        .handle_id = 2,
        .phys_address = 0xA000,
        .size_bytes = sizeof(Particle) * NUM_STARS,
        .active = true,
        .violated = false
    };

    soc->director_handles.entries[3] = (HandleEntry){
        .handle_id = 3,
        .phys_address = 0x8050,
        .size_bytes = 12,
        .active = true,
        .violated = false
    };

    memcpy(&soc->memory[0x8080], soc->stars, sizeof(Particle) * NUM_STARS);
}

// Mode 0: Collapsing Cluster
Scenario1SoC* create_scenario1_soc() {
    Scenario1SoC* soc = (Scenario1SoC*)malloc(sizeof(Scenario1SoC));
    memset(soc, 0, sizeof(Scenario1SoC));
    soc->mode = 0;

    for (int i = 0; i < NUM_STARS; i++) {
        float angle = (i / (float)NUM_STARS) * 2.0f * M_PI;
        float radius = 4.0f + (i % 2);
        soc->stars[i].x = radius * cosf(angle);
        soc->stars[i].y = radius * sinf(angle);
        soc->stars[i].z = 0.0f;
        soc->stars[i].vx = -0.8f * cosf(angle) - 0.4f * sinf(angle);
        soc->stars[i].vy = -0.8f * sinf(angle) + 0.4f * cosf(angle);
        soc->stars[i].vz = 0.0f;
        soc->stars[i].mass = 1.0f + (i % 3);
        soc->stars[i].spin_state = i % 8;
    }

    setup_soc_handles(soc);
    return soc;
}

// Mode 1: Gravitationally Bound Keplerian Solar System (Sun Zero Acceleration at Origin)
Scenario1SoC* create_bound_system_soc() {
    Scenario1SoC* soc = (Scenario1SoC*)malloc(sizeof(Scenario1SoC));
    memset(soc, 0, sizeof(Scenario1SoC));
    soc->mode = 1;

    // Star #0: Central Heavy Sun (Fixed at Origin, Acceleration = 0)
    soc->stars[0].x = 0.0f;
    soc->stars[0].y = 0.0f;
    soc->stars[0].z = 0.0f;
    soc->stars[0].vx = 0.0f;
    soc->stars[0].vy = 0.0f;
    soc->stars[0].vz = 0.0f;
    soc->stars[0].mass = 50.0f;
    soc->stars[0].spin_state = 0;

    // Stars #1..7: Bound Planets in Stable Circular Keplerian Orbits
    for (int i = 1; i < NUM_STARS; i++) {
        float radius = 2.0f + i * 1.1f;
        float angle = (i / (float)(NUM_STARS - 1)) * 2.0f * M_PI;

        soc->stars[i].x = radius * cosf(angle);
        soc->stars[i].y = radius * sinf(angle);
        soc->stars[i].z = 0.0f;

        // Exact circular orbital velocity: v = sqrt(G * M_sun / r)
        float v_orbit = sqrtf((GRAVITY_G * soc->stars[0].mass) / radius);

        soc->stars[i].vx = -v_orbit * sinf(angle);
        soc->stars[i].vy = v_orbit * cosf(angle);
        soc->stars[i].vz = 0.0f;
        soc->stars[i].mass = 0.0001f;
        soc->stars[i].spin_state = i % 8;
    }

    setup_soc_handles(soc);
    return soc;
}

void free_scenario1_soc(Scenario1SoC* soc) {
    if (soc) free(soc);
}

// --- AUXILIARY CORE 1: GEOMETRY CORE (Barnes-Hut Octree) ---
BoundaryViolationCode execute_geometry_octree(Scenario1SoC* soc, PhysAddr in_addr, BufferSize size) {
    Particle* particles = (Particle*)&soc->memory[in_addr];
    int count = size / sizeof(Particle);

    float total_mass = 0.0f;
    float cm_x = 0.0f, cm_y = 0.0f, cm_z = 0.0f;
    for (int i = 0; i < count; i++) {
        total_mass += particles[i].mass;
        cm_x += particles[i].x * particles[i].mass;
        cm_y += particles[i].y * particles[i].mass;
        cm_z += particles[i].z * particles[i].mass;
    }
    cm_x /= total_mass; cm_y /= total_mass; cm_z /= total_mass;
    return VIOLATION_NONE;
}

// --- AUXILIARY CORE 2: PHYSICS CORE (N-Body Gravity & 3-Term Recurrence) ---
BoundaryViolationCode execute_physics_nbody(Scenario1SoC* soc, PhysAddr in_addr, PhysAddr out_addr, BufferSize size) {
    Particle* in_stars = (Particle*)&soc->memory[in_addr];
    Particle* out_stars = (Particle*)&soc->memory[out_addr];
    int count = size / sizeof(Particle);

    float dt = (soc->mode == 1) ? 0.05f : 0.3f;

    for (int i = 0; i < count; i++) {
        float ax = 0.0f, ay = 0.0f, az = 0.0f;

        // In Bound Mode, Central Sun (i == 0) receives zero acceleration: a_sun = (0, 0, 0)
        if (!(soc->mode == 1 && i == 0)) {
            for (int j = 0; j < count; j++) {
                if (i == j) continue;
                float dx = in_stars[j].x - in_stars[i].x;
                float dy = in_stars[j].y - in_stars[i].y;
                float dz = in_stars[j].z - in_stars[i].z;
                float dist_sq = dx*dx + dy*dy + dz*dz + 0.1f;
                float dist = sqrtf(dist_sq);
                float force = (GRAVITY_G * in_stars[j].mass) / (dist_sq * dist);
                ax += force * dx;
                ay += force * dy;
                az += force * dz;
            }
        }

        // Standard 3-term recurrence / Leapfrog update applied uniformly to ALL particles
        out_stars[i] = in_stars[i];
        out_stars[i].vx += ax * dt;
        out_stars[i].vy += ay * dt;
        out_stars[i].vz += az * dt;

        out_stars[i].x += out_stars[i].vx * dt;
        out_stars[i].y += out_stars[i].vy * dt;
        out_stars[i].z += out_stars[i].vz * dt;

        float speed_sq = out_stars[i].vx*out_stars[i].vx + out_stars[i].vy*out_stars[i].vy;
        if (speed_sq > 600.0f) {
            return VIOLATION_ENERGY_DIVERGE;
        }
    }

    memcpy(in_stars, out_stars, size);
    memcpy(soc->stars, out_stars, size);
    return VIOLATION_NONE;
}

// --- AUXILIARY CORE 3: GRAPHICS CORE (VRAM Rasterization & Hardware Collision Detection) ---
BoundaryViolationCode execute_graphics_raster(Scenario1SoC* soc, PhysAddr in_addr, BufferSize size) {
    Particle* stars = (Particle*)&soc->memory[in_addr];
    int count = size / sizeof(Particle);

    memset(&soc->memory[0xC000], 0, 256);

    for (int i = 0; i < count; i++) {
        int grid_x = (int)((stars[i].x + 10.0f) * 0.8f);
        int grid_y = (int)((stars[i].y + 10.0f) * 0.8f);

        if (grid_x < 0) grid_x = 0; if (grid_x > 15) grid_x = 15;
        if (grid_y < 0) grid_y = 0; if (grid_y > 15) grid_y = 15;

        uint16_t vram_offset = grid_y * 16 + grid_x;

        if (soc->memory[0xC000 + vram_offset] != 0) {
            uint8_t other_star_id = soc->memory[0xC000 + vram_offset] - 1;
            Mailbox* mbox = get_mailbox(soc);
            mbox->param_word = (i << 8) | other_star_id;
            return EVENT_COLLISION_DETECTED;
        }

        soc->memory[0xC000 + vram_offset] = i + 1;
    }

    return VIOLATION_NONE;
}

// --- AUXILIARY CORE 4: ALGEBRA CORE (Cayley Q8 Merger Resolution) ---
BoundaryViolationCode execute_algebra_cayley_merger(Scenario1SoC* soc, int star_a, int star_b) {
    Particle* stars = (Particle*)&soc->memory[0x8080];
    uint8_t spin_a = stars[star_a].spin_state;
    uint8_t spin_b = stars[star_b].spin_state;

    uint8_t merged_spin = CAYLEY_TABLE_Q8[spin_a][spin_b];
    stars[star_a].spin_state = merged_spin;
    soc->stars[star_a].spin_state = merged_spin;

    soc->last_collision_a = star_a;
    soc->last_collision_b = star_b;
    soc->last_merged_spin = merged_spin;
    soc->collision_occurred = true;
    return VIOLATION_NONE;
}

// --- DIRECTOR STEP ROUTER ---
void director_step(Scenario1SoC* soc) {
    Mailbox* mbox = get_mailbox(soc);
    if (!(mbox->status & MAILBOX_FLAG_BUSY)) return;

    HandleEntry* in_entry = &soc->director_handles.entries[mbox->in_handle];
    HandleEntry* out_entry = &soc->director_handles.entries[mbox->out_handle];

    BoundaryViolationCode result = VIOLATION_NONE;

    switch (mbox->opcode) {
        case OP_BARNES_HUT_OCTREE:
            result = execute_geometry_octree(soc, in_entry->phys_address, in_entry->size_bytes);
            break;
        case OP_GRAVITY_N_BODY:
            result = execute_physics_nbody(soc, in_entry->phys_address, out_entry->phys_address, in_entry->size_bytes);
            break;
        case OP_DECAY_RASTER:
            result = execute_graphics_raster(soc, in_entry->phys_address, in_entry->size_bytes);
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

void architect_post_directive(Scenario1SoC* soc, DirectiveOpcode op, HandleID in_h, HandleID out_h, uint16_t param) {
    Mailbox* mbox = get_mailbox(soc);
    mbox->opcode = op;
    mbox->in_handle = in_h;
    mbox->out_handle = out_h;
    mbox->param_word = param;
    mbox->violation_code = VIOLATION_NONE;
    mbox->status = MAILBOX_FLAG_BUSY;
    director_step(soc);
}

// Frame Step API for CTypes / GUI
void step_simulation_frame(Scenario1SoC* soc) {
    soc->step_count++;
    soc->collision_occurred = false;

    architect_post_directive(soc, OP_BARNES_HUT_OCTREE, 1, 2, 0);
    architect_post_directive(soc, OP_GRAVITY_N_BODY, 1, 2, 0);
    architect_post_directive(soc, OP_DECAY_RASTER, 1, 2, 0);

    Mailbox* mbox = get_mailbox(soc);
    if (mbox->status & MAILBOX_FLAG_VIOLATION) {
        if (mbox->violation_code == EVENT_COLLISION_DETECTED) {
            int star_a = (mbox->param_word >> 8) & 0xFF;
            int star_b = mbox->param_word & 0xFF;
            execute_algebra_cayley_merger(soc, star_a, star_b);
        }
    }
}

Particle* get_star_particles(Scenario1SoC* soc) {
    return (Particle*)&soc->memory[0x8080];
}

uint8_t* get_vram_buffer(Scenario1SoC* soc) {
    return &soc->memory[0xC000];
}

const char* get_spin_name(uint8_t spin_id) {
    if (spin_id < 8) return Q8_NAMES[spin_id];
    return "?";
}
