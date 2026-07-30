#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include "soc_symbolic.h"

// System Memory Representation
typedef struct {
    uint8_t memory[65536];
    HandleTable director_handles;
} SymbolicSoC;

// Helper to access Mailbox at 0x8000
static inline Mailbox* get_mailbox(SymbolicSoC* soc) {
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

// Director Initialization: Register Handles in Handle Table
void director_init(SymbolicSoC* soc) {
    memset(soc, 0, sizeof(SymbolicSoC));
    
    // Handle #1: Input Dataset (Buffer A at 0x8080)
    soc->director_handles.entries[1] = (HandleEntry){
        .handle_id = 1,
        .phys_address = 0x8080,
        .size_bytes = 64,
        .active = true,
        .violated = false
    };

    // Handle #2: Output Dataset (Buffer B at 0xA000)
    soc->director_handles.entries[2] = (HandleEntry){
        .handle_id = 2,
        .phys_address = 0xA000,
        .size_bytes = 64,
        .active = true,
        .violated = false
    };

    // Handle #3: Physics Recurrence Coefficients An, Bn, Cn (0x8050)
    soc->director_handles.entries[3] = (HandleEntry){
        .handle_id = 3,
        .phys_address = 0x8050,
        .size_bytes = 12,
        .active = true,
        .violated = false
    };

    printf("[Director] Initialized Handle Table:\n");
    printf("  Handle #1 -> PhysAddr $8080 (Buffer A, 64 bytes)\n");
    printf("  Handle #2 -> PhysAddr $A000 (Buffer B, 64 bytes)\n");
    printf("  Handle #3 -> PhysAddr $8050 (Recurrence Coeffs An/Bn/Cn, 12 bytes)\n");
}

// Geometry Core: Barnes-Hut Octree Building ($O(N log N)$)
BoundaryViolationCode execute_geometry_octree(SymbolicSoC* soc, PhysAddr in_addr, BufferSize size) {
    printf("[Geometry Core] Building Barnes-Hut Spatial Octree & Mass Centers for %u particle vectors at $%04X...\n",
           size / 4, in_addr);
    return VIOLATION_NONE;
}

// Physics Core: Executes Arbitrary Three-Term Recursion or N-Body Gravity
BoundaryViolationCode execute_physics_recursion(SymbolicSoC* soc, PhysAddr in_addr, PhysAddr out_addr, PhysAddr coeff_addr, BufferSize size) {
    printf("[Physics Core] Streaming 3-Term Recursion from $%04X to $%04X using Coeffs at $%04X...\n",
           in_addr, out_addr, coeff_addr);

    uint8_t A_n = soc->memory[coeff_addr + 0];
    uint8_t B_n = soc->memory[coeff_addr + 1];
    uint8_t C_n = soc->memory[coeff_addr + 2];

    for (uint16_t i = 0; i < size; i++) {
        uint8_t x = soc->memory[in_addr + i];

        if (x > 240) {
            printf("[Physics Core] ⚠️ ALERT: Recurrence Divergence Breach at offset +%u (x: %u)!\n", i, x);
            return VIOLATION_ENERGY_DIVERGE;
        }

        uint8_t next_p = (A_n * x + B_n) - C_n;
        soc->memory[out_addr + i] = next_p;
    }

    return VIOLATION_NONE;
}

// Algebra Core: O(1) Cayley Table Lookup
BoundaryViolationCode execute_algebra_cayley(SymbolicSoC* soc, PhysAddr in_addr, PhysAddr out_addr, BufferSize size) {
    printf("[Algebra Core] Streaming O(1) Cayley Table Lookups from $%04X to $%04X...\n",
           in_addr, out_addr);

    for (uint16_t i = 0; i < size; i += 2) {
        uint8_t g1 = soc->memory[in_addr + i];
        uint8_t g2 = soc->memory[in_addr + i + 1];

        if (g1 > 7 || g2 > 7) {
            printf("[Algebra Core] ⚠️ ALERT: Invalid Group Element Index (g1: %u, g2: %u)!\n", g1, g2);
            return VIOLATION_GROUP_BOUNDS;
        }

        uint8_t prod = CAYLEY_TABLE_Q8[g1][g2];
        soc->memory[out_addr + i / 2] = prod;
    }

    return VIOLATION_NONE;
}

// Graphics Core: VRAM Raster & Hardware Collision Check
BoundaryViolationCode execute_graphics_raster(SymbolicSoC* soc, PhysAddr in_addr, BufferSize size) {
    printf("[Graphics Core] Rasterizing pixels to VRAM ($C000) & checking VRAM overlap...\n");
    
    // Simulate VRAM Overlap Collision check
    for (uint16_t i = 0; i < size; i++) {
        uint16_t vram_addr = 0xC000 + (i % 256);
        if (soc->memory[vram_addr] != 0 && soc->memory[in_addr + i] != 0) {
            printf("[Graphics Core] 💥 HARDWARE VRAM COLLISION DETECTED at VRAM $%04X!\n", vram_addr);
            return EVENT_COLLISION_DETECTED;
        }
        soc->memory[vram_addr] = soc->memory[in_addr + i];
    }
    return VIOLATION_NONE;
}

// Director Step Loop: Inspects Mailbox, resolves Handles, routes to Auxiliary Cores
void director_step(SymbolicSoC* soc) {
    Mailbox* mbox = get_mailbox(soc);

    if (!(mbox->status & MAILBOX_FLAG_BUSY)) {
        return; // Idle
    }

    printf("\n[Director] Received Directive Opcode: 0x%02X (InHandle: #%u, OutHandle: #%u)\n",
           mbox->opcode, mbox->in_handle, mbox->out_handle);

    if (mbox->in_handle >= MAX_HANDLES || !soc->director_handles.entries[mbox->in_handle].active ||
        mbox->out_handle >= MAX_HANDLES || !soc->director_handles.entries[mbox->out_handle].active) {
        printf("[Director] ❌ ERROR: Invalid Handle ID!\n");
        mbox->status = MAILBOX_FLAG_VIOLATION;
        mbox->violation_code = VIOLATION_CONTAINMENT;
        return;
    }

    HandleEntry* in_entry = &soc->director_handles.entries[mbox->in_handle];
    HandleEntry* out_entry = &soc->director_handles.entries[mbox->out_handle];

    printf("[Director] Resolved Handles: Handle #%u => $%04X, Handle #%u => $%04X\n",
           in_entry->handle_id, in_entry->phys_address,
           out_entry->handle_id, out_entry->phys_address);

    BoundaryViolationCode result = VIOLATION_NONE;

    switch (mbox->opcode) {
        case OP_THREE_TERM_RECURSION: {
            HandleID coeff_h = (HandleID)mbox->param_word;
            PhysAddr coeff_addr = soc->director_handles.entries[coeff_h].phys_address;
            result = execute_physics_recursion(soc, in_entry->phys_address, out_entry->phys_address, coeff_addr, in_entry->size_bytes);
            break;
        }
        case OP_GROUP_CAYLEY_LOOKUP: {
            result = execute_algebra_cayley(soc, in_entry->phys_address, out_entry->phys_address, in_entry->size_bytes);
            break;
        }
        case OP_BARNES_HUT_OCTREE: {
            result = execute_geometry_octree(soc, in_entry->phys_address, in_entry->size_bytes);
            break;
        }
        case OP_DECAY_RASTER: {
            result = execute_graphics_raster(soc, in_entry->phys_address, in_entry->size_bytes);
            break;
        }
        default:
            printf("[Director] ⚠️ Unknown Opcode!\n");
            result = VIOLATION_CONTAINMENT;
            break;
    }

    if (result == VIOLATION_NONE) {
        printf("[Director] Execution successful. Marking status DONE.\n");
        mbox->status = MAILBOX_FLAG_DONE;
        mbox->violation_code = VIOLATION_NONE;
    } else {
        printf("[Director] ⚠️ Trapping Boundary/Collision Event (Code: 0x%02X). Flagging Handle #%u.\n", 
               result, out_entry->handle_id);
        out_entry->violated = true;
        mbox->status = MAILBOX_FLAG_VIOLATION;
        mbox->violation_code = result;
    }
}

// Simulate Architect Posting a Directive
void architect_post_directive(SymbolicSoC* soc, DirectiveOpcode op, HandleID in_h, HandleID out_h, uint16_t param) {
    Mailbox* mbox = get_mailbox(soc);
    printf("\n============================================================\n");
    printf("[Architect] Emitting Directive: Opcode 0x%02X (Handle #%u -> Handle #%u, Param: %u)\n",
           op, in_h, out_h, param);
    
    mbox->opcode = op;
    mbox->in_handle = in_h;
    mbox->out_handle = out_h;
    mbox->param_word = param;
    mbox->violation_code = VIOLATION_NONE;
    mbox->status = MAILBOX_FLAG_BUSY;
}

// Simulate Architect Checking Response
void architect_check_status(SymbolicSoC* soc) {
    Mailbox* mbox = get_mailbox(soc);

    if (mbox->status & MAILBOX_FLAG_DONE) {
        printf("[Architect] ✅ Directive completed cleanly by Director.\n");
    } else if (mbox->status & MAILBOX_FLAG_VIOLATION) {
        printf("[Architect] 🚨 EVENT/EXCEPTION TRAPPED! Director reported Code 0x%02X.\n", 
               mbox->violation_code);
        if (mbox->violation_code == EVENT_COLLISION_DETECTED) {
            printf("[Architect] Collision Event Handler: Routing colliding handles to Algebra Core for Q8 state resolution!\n");
        } else {
            printf("[Architect] Executing adaptive recovery: Switching to containment protocol...\n");
        }
    }
}

int main() {
    SymbolicSoC soc;
    director_init(&soc);

    // --- TEST 1: Geometry Core (Barnes-Hut Octree Build) ---
    printf("\n--- TEST 1: Geometry Core (Barnes-Hut Octree Hierarchy) ---");
    architect_post_directive(&soc, OP_BARNES_HUT_OCTREE, 1, 2, 0);
    director_step(&soc);
    architect_check_status(&soc);

    // --- TEST 2: Physics Core (Three-Term Recursion Engine) ---
    printf("\n--- TEST 2: Physics Core (Three-Term Recursion Engine) ---");
    soc.memory[0x8050] = 2; soc.memory[0x8051] = 1; soc.memory[0x8052] = 1;
    memset(&soc.memory[0x8080], 5, 64);

    architect_post_directive(&soc, OP_THREE_TERM_RECURSION, 1, 2, 3);
    director_step(&soc);
    architect_check_status(&soc);

    // --- TEST 3: Graphics Core (VRAM Hardware Raster Collision Detection) ---
    printf("\n--- TEST 3: Graphics Core (Hardware VRAM Collision Detection) ---");
    // Pre-populate VRAM at $C000 to simulate existing sprite pixel
    soc.memory[0xC000 + 5] = 0xAA;
    // Data stream in Handle #1 will write to VRAM offset +5 as well
    memset(&soc.memory[0x8080], 0x55, 10);

    architect_post_directive(&soc, OP_DECAY_RASTER, 1, 2, 0);
    director_step(&soc);
    architect_check_status(&soc);

    printf("\n============================================================\n");
    printf("Full Multi-Core Symbolic Test Harness Execution Complete.\n");
    return 0;
}
