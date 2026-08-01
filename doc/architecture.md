# ==============================================================================
# ARCHITECTURAL SPECIFICATION: ARGUS DUAL-CORE SYMBOLIC 6502 SoC
# DATA WIDTH: 32-bit (8.24 Fixed-Point Precision) & 16-Byte Vector Envelopes
# SYNCHRONIZATION: Symbolic Mailbox & Non-Blocking State Machine
# ==============================================================================

## 1. System Topology & Dual-Core Paradigm

```
                          ┌───────────────────────────┐
                          │       ARCHITECT CPU       │
                          │   (High-Level Directives) │
                          └─────────────┬─────────────┘
                                        │
                          ┌─────────────▼─────────────┐
                          │        DIRECTOR CPU       │
                          │ (Symbolic Switchboard/Bus)│
                          └─────────────┬─────────────┘
                                        │
        ┌──────────────┬──────────┬─────┴────┬──────────────┬──────────────┐
        ▼              ▼          ▼          ▼              ▼              ▼
┌──────────────┐┌──────────┐┌──────────┐┌──────────┐┌──────────────┐┌──────────┐
│ ALGEBRA CORE ││ MATRIX   ││ PHYSICS  ││ GEOMETRY ││ GRAPHICS     ││ SIM      │
│ (Cayley LUTs ││ CORE     ││ CORE     ││ CORE     ││ CORE         ││ BUFFER   │
│   Group Q8)  ││ (SO(3/4))││(3-Term   ││(Barnes-  ││(VRAM Render,││ STREAM   │
│              ││          ││Recursion,││Hut Octree││ Hardware VRAM││          │
│              ││          ││ Gravity) ││ Metric)  ││ Collisions)  ││          │
└──────────────┘└──────────┘└──────────┘└──────────┘└──────────────┘└──────────┘
```

The Argus SoC introduces a **Dual-Core Control Paradigm** to completely decouple physical domain logic from memory management and co-processor scheduling:

* **Architect CPU ("The Physicist"):** Emits high-level symbolic directives operating exclusively on opaque `HandleID`s. Never inspects raw scalar numbers or physical memory addresses. Traps boundary condition events and hardware collisions.
* **Director CPU ("The Switchboard & Conductor"):** Resolves opaque `HandleID`s to concrete physical RAM/VRAM addresses using the internal **Handle Table**, dispatches workloads across 5 auxiliary co-processors, and reports status codes and hardware traps.

### 5 Specialized Auxiliary Co-Processors:
1. **Algebra (Cayley) Core:** $O(1)$ discrete symmetry and finite group multiplications ($Q_8$ quaternions, $D_n$, $Z_n$) using pre-computed Cayley lookup tables in private ROM.
2. **Physics Core:** Generalized **Three-Term Recursion Engine** $P_{n+1}(x) = (A_n x + B_n) P_n(x) - C_n P_{n-1}(x)$ for orthogonal polynomial bases (Legendre, Hermite, Laguerre, Chebyshev) and $N$-body Symplectic Velocity Verlet gravitational integration.
3. **Matrix Core:** Continuous 4D Lie algebra rotations in $SO(3)$ and $SO(4)$ groups.
4. **Geometry Core:** Non-Euclidean metric tensor transformations (Euclidean, Minkowski, Hyperbolic) and **Barnes-Hut Octree** spatial partitioning ($O(N \log N)$).
5. **Graphics Core:** VRAM rasterization (`0xC000 - 0xDFFF`), color decay loops, and **Hardware VRAM Collision Detection** (trips collision traps on pixel overlaps).

---

## 2. Updated Shared Memory Map

| Address Range | Size | Component | Access Permissions & Function |
| :--- | :--- | :--- | :--- |
| `0x8000 - 0x800F` | 16 B | **Mailbox Registers** | Inter-core command, opcode, and status handshake |
| `0x8010 - 0x807F` | 112 B | **Handle Table** | Registry mapping `HandleID`s to physical RAM addresses & sizes |
| `0x8080 - 0x9FFF` | 7.875 KB | **Ping-Pong Buffer A** | Stream Buffer A (16-byte aligned vector blocks) |
| `0xA000 - 0xBFFF` | 8 KB | **Ping-Pong Buffer B** | Stream Buffer B (16-byte aligned vector blocks) |
| `0xC000 - 0xDFFF` | 8 KB | **VRAM** | Render / Raster Display Buffer with hardware collision detection |

---

## 3. Data Structures & Fixed-Point Precision

### 8.24 Fixed-Point Format
* **Resolution:** $1 / 2^{24} \approx 5.96 \times 10^{-8}$
* **Width:** 32-bit (1 sign/integer byte, 3 fractional bytes).

### Vector4D (16-Byte Continuous Envelope)
```
Offset +0..+2  : X_FRAC (Low, Mid, High)
Offset +3      : X_INT  (Integer Sign-Extended)
Offset +4..+7  : Y_FRAC / Y_INT
Offset +8..+11 : Z_FRAC / Z_INT
Offset +12..+15: T_FRAC / W_INT (Spacetime Scalar / Quaternion Real Part)
```

### Finite Group Quaternion Q8 Algebra
Quaternion elements ($1, -1, i, -i, j, -j, k, -k$) map to 8-bit IDs (`0x00` through `0x07`). Discrete group multiplications are computed in $O(1)$ time by indexing the Cayley multiplication LUT.

---

## 4. Hardware Exception & Event Traps

When a boundary condition or spatial collision occurs during processing:
1. Co-processors flag the condition in Director status registers (e.g., `BoundaryViolationCode = 0x06` for hardware VRAM collisions).
2. Director traps the condition and flags the involved `HandleID`.
3. Architect CPU intercepts the event trap and dispatches state resolution directives (e.g., routing colliding handles to the Algebra Core for $Q_8$ Cayley state transitions).


