# Dual-Core & Auxiliary Symbolic SoC Architecture Specification

## System Architecture Overview

This document specifies the multi-core symbolic System-on-Chip (SoC) architecture, separating high-level physical directive generation (**Architect**) from symbolic handle routing and memory execution (**Director**), which coordinates 5 auxiliary co-processors.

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

---

## 1. Core Roles & Principles of Operation

1. **Architect Core ("The Physicist"):** 
   - Acts as the domain-level decision maker.
   - Emits symbolic directives (`[OPCODE, IN_HANDLE, OUT_HANDLE, PARAM_HANDLE]`).
   - Operates purely on opaque handles (`HandleID`), never inspecting raw data numbers or memory addresses.
   - Handles boundary condition exceptions and collision events reported by the Director.

2. **Director Core ("The Switchboard & Conductor"):**
   - Acts as the symbolic switchboard and execution conductor.
   - Maintains the **Handle Table** mapping opaque `HandleID`s to concrete physical RAM/VRAM addresses (`PhysAddr`).
   - Directs execution to the appropriate auxiliary co-processor without inspecting scalar numbers.
   - Monitors hardware boundary condition flags (`BoundaryViolationCode`).

3. **Algebra (Cayley) Core:**
   - Executes $O(1)$ finite group products ($Q_8$, $D_n$, $Z_n$) using Cayley table LUTs in private ROM/RAM.
   - Handles discrete post-collision state changes (spin swaps, discrete reflections, state transitions).

4. **Physics Core:**
   - Executes arbitrary **Three-Term Recursion** relations $P_{n+1}(x) = (A_n x + B_n) P_n(x) - C_n P_{n-1}(x)$ using coefficient handles $(A_n, B_n, C_n)$ for orthogonal polynomial bases (Legendre, Hermite, Laguerre, Chebyshev, or custom quantum wavefunctions).
   - Computes long-range $N$-body gravitational and electrostatic field forces (`OP_GRAVITY_N_BODY`).
   - Traps energy divergence and containment boundary breaches.

5. **Matrix Core:**
   - Executes continuous 4D spatial and hyper-spherical rotations in $SO(3)$ and $SO(4)$ Lie algebras and continuous quaternion operations.

6. **Geometry Core:**
   - Executes non-Euclidean metric tensor transformations (Euclidean, Minkowski, Hyperbolic).
   - Constructs **Barnes-Hut Octree** spatial hierarchies (`OP_BARNES_HUT_OCTREE`) for $O(N \log N)$ spatial partitioning and center-of-mass clustering.

7. **Graphics Core:**
   - Performs VRAM rasterization (`0xC000 - 0xDFFF`) and real-time color decay loops (`DECAY_SCREEN`).
   - Executes **Hardware VRAM Collision Detection**: Automatically trips `EVENT_COLLISION_DETECTED` when pixel writes overlap existing sprite/object pixels in VRAM without extra math overhead.

---

## 2. Interaction & Collision Pipeline Architecture

```mermaid
sequenceDiagram
    autonumber
    participant A as Architect CPU
    participant D as Director CPU
    participant G as Geometry Core (Octree)
    participant C as Graphics Core (VRAM)
    participant P as Physics Core
    participant AL as Algebra Core (Cayley)

    note over A,AL: Phase 1: Spatial Partitioning & Action-at-a-Distance
    A->>D: Directive: OP_BARNES_HUT_OCTREE (Handle #1)
    D->>G: Build Spatial Octree & Center-of-Mass Clusters
    A->>D: Directive: OP_GRAVITY_N_BODY (Handle #1 -> Handle #2)
    D->>P: Compute N-Body Gravity Acceleration & 3-Term Recursion

    note over A,AL: Phase 2: Hardware Rasterization & Collision Detection
    A->>D: Directive: OP_DECAY_RASTER (Handle #2 -> VRAM)
    D->>C: Draw Pixels to VRAM
    alt Pixel Overlap Detected in VRAM
        C-->>D: Hardware Collision Flag (Handle #2 Hits Handle #4)
        D-->>A: Trip EVENT_COLLISION_DETECTED
        A->>D: Directive: OP_GROUP_CAYLEY_LOOKUP (Resolve Collision State)
        D->>AL: Lookup Post-Collision State in Q8 Cayley Table
    end
```

---

## 3. Shared Memory Map & Mailbox Protocol

| Address Range | Component | Description |
| :--- | :--- | :--- |
| `0x8000 - 0x800F` | **Mailbox** | Inter-core handshake registers |
| `0x8010 - 0x807F` | **Handle Table** | Registry mapping Handle IDs to physical memory regions |
| `0x8080 - 0x9FFF` | **Ping-Pong Buffer A** | Stream Buffer A (16-byte aligned vector blocks) |
| `0xA000 - 0xBFFF` | **Ping-Pong Buffer B** | Stream Buffer B (16-byte aligned vector blocks) |
| `0xC000 - 0xDFFF` | **VRAM** | Render / Raster Display Buffer |
