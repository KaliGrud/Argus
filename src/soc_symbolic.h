#ifndef SOC_SYMBOLIC_H
#define SOC_SYMBOLIC_H

#include <stdint.h>
#include <stdbool.h>

#define MAX_HANDLES 16

// Domain Type Definitions
typedef uint8_t  HandleID;       // Opaque handle identifier (0-15)
typedef uint16_t PhysAddr;       // Concrete 16-bit memory address
typedef uint16_t BufferSize;     // Memory buffer size in bytes
typedef uint8_t  MailboxStatus;  // Inter-core handshake bitmask

// Directives emitted by the Architect
typedef enum {
    OP_NOP                     = 0x00,
    OP_THREE_TERM_RECURSION    = 0x01, // Arbitrary 3-term recursion engine (An, Bn, Cn)
    OP_GROUP_CAYLEY_LOOKUP     = 0x02, // Algebra core: O(1) Cayley table group product
    OP_MATRIX_ROTATE           = 0x03, // Matrix core: SO(3)/SO(4) rotation
    OP_METRIC_TRANSFORM        = 0x04, // Geometry core: Non-Euclidean metric tensor
    OP_BARNES_HUT_OCTREE       = 0x05, // Geometry core: Spatial Octree & Center-of-Mass build
    OP_GRAVITY_N_BODY          = 0x06, // Physics core: N-body action-at-a-distance field
    OP_DECAY_RASTER            = 0x07, // Graphics core: VRAM trail decay & hardware collision
    OP_SWAP_BUFFERS            = 0x08  // Ping-Pong buffer swap
} DirectiveOpcode;

// Boundary Condition & Event Violation Codes
typedef enum {
    VIOLATION_NONE            = 0x00,
    VIOLATION_OVERFLOW        = 0x01,
    VIOLATION_CONTAINMENT     = 0x02,
    VIOLATION_ENERGY_DIVERGE  = 0x03,
    VIOLATION_SINGULARITY     = 0x04,
    VIOLATION_GROUP_BOUNDS    = 0x05,
    EVENT_COLLISION_DETECTED  = 0x06, // Graphics VRAM or Physics distance collision
    EVENT_OCTREE_OVERFLOW     = 0x07  // Geometry spatial partition overflow
} BoundaryViolationCode;

// Status Register Flags
#define MAILBOX_FLAG_BUSY      (1 << 7)
#define MAILBOX_FLAG_DONE      (1 << 6)
#define MAILBOX_FLAG_VIOLATION (1 << 5)

// Shared Memory Mailbox Structure ($8000)
typedef struct {
    MailboxStatus          status;          // Bit 7: BUSY, Bit 6: DONE, Bit 5: VIOLATION/EVENT
    DirectiveOpcode        opcode;          // Active Directive Opcode
    HandleID               in_handle;       // Source dataset handle ID
    HandleID               out_handle;      // Destination dataset handle ID
    BoundaryViolationCode  violation_code; // Boundary Violation Code or Event Code
    uint16_t               param_word;      // Parameter (Coeff handle, theta threshold, mode)
} Mailbox;

// Handle Registry Record
typedef struct {
    HandleID   handle_id;
    PhysAddr   phys_address;
    BufferSize size_bytes;
    bool       active;
    bool       violated;
} HandleEntry;

// Handle Table (Managed by Director)
typedef struct {
    HandleEntry entries[MAX_HANDLES];
} HandleTable;

#endif // SOC_SYMBOLIC_H
