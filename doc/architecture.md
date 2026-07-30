# ==============================================================================
# ARCHITECTURAL SPECIFICATION: MULTI-CORE 8-BIT HETEROGENEOUS SoC 
# TARGET ENVIRONMENT: Python SoC Emulation Loop (py65emu) & Bare-Metal Silicon
# DATA WIDTH: 32-bit (8.24 Fixed-Point Precision)
# SYNCHRONIZATION: Non-Blocking Polled State Machine
# ==============================================================================

[system_topology]
total_cores = 5
core_assignments = [
    "Main (System Conductor & State Machine)",
    "Matrix (4D Hyper-Sphere Rotations & SO(3)/SO(4) Algebras)",
    "Physics (Kinematic Integration & Finite Group Cayley Inversions)",
    "Geometry (Non-Euclidean Projection, Metric Tensor Routing, CORDIC/Taylor)",
    "Graphics (VRAM Rasterization, Vector Lines, Retro Bleed Color Decay)"
]

[memory_map]
# --- Global Shared Buses ---
0x8000 = { size = "16KB", label = "GlobalSharedRAM", access = "ALL_CPUS" }
0xC000 = { size = "8KB",  label = "VRAM",            access = "Main + Graphics" }
0xE000 = { size = "256B", label = "SpacetimeBuffer", access = "Geometry + Graphics" }

# --- Private Sandboxes (Instantiated per CPU Core) ---
0x0000 = { size = "2KB",  label = "PrivateRAM",      note = "Isolated Zero Page, Stack, Scratchpad" }
0x0800 = { size = "2KB",  label = "PrivateCode",     note = "Isolated Core Firmware Execution Space" }

[mailbox_protocol]
# Shared memory mailboxes instantiated at the base of GlobalSharedRAM ($8000)
PHYS_STATUS  = "0x8000"  # Bit 7: Busy/Go Flag. Bits 0-3: Kinematic Opcode
MAT_STATUS   = "0x8010"  # Bit 7: Busy/Go Flag. Bits 0-3: Rotation Opcode
MAT_PTR      = "0x8011"  # 16-bit reference pointer to input dataset in Shared RAM
GEO_STATUS   = "0x8020"  # Bit 7: Busy/Go Flag. Bits 0-3: Projection Opcode
GEO_PTR      = "0x8021"  # 16-bit reference pointer to target tensor buffer
METRIC_MODE  = "0x8023"  # Metric Space Selector (00=Euclidean, 01=Minkowski, 02=Hyperbolic)
GRAPHICS_CMD = "0x8030"  # Rasterizer Control Gate Flag

[data_structures]
# 8.24 Fixed Point: 1 Integer Byte, 3 Fractional Bytes. Total Width = 4 Bytes.
# Resolution: 1 / 2^24 (~0.000000059)

# Continuous 16-Byte Envelope (4D Spacetime Vector / H-Quaternion Element)
Vector4D = [
    "Offset +0..+2: X_FRAC (Low, Mid, High)", "Offset +3: X_INT (Integer Sign-Extended)",
    "Offset +4..+7: Y_FRAC/Y_INT",
    "Offset +8..+11: Z_FRAC/Z_INT",
    "Offset +12..+15: T_FRAC/W_INT (Spacetime Scalar / Quaternion Real)"
]

# Discrete Group Map (Quaternion Group Q8 Elements mapped to 8-bit IDs)
GroupQ8 = { 0x00="1", 0x01="-1", 0x02="i", 0x03="-i", 0x04="j", 0x05="-j", 0x06="k", 0x07="-k" }

