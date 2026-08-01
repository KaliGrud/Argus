# Physics Scenario Execution Roadmaps

This document sketches out the execution roadmaps for 4 distinct physics simulation scenarios on our dual-core symbolic SoC architecture (**Architect** + **Director** + **Auxiliary Cores**).

---

## Scenario 1: Gravitational $N$-Body Star Cluster with Mergers

### Physics Description
Simulation of a self-gravitating star cluster where stars attract each other long-range via $N$-body gravity, with spatial octree partitioning, and physical collisions detected when stars overlap.

```
                          ┌───────────────────────────┐
                          │       ARCHITECT CPU       │
                          │   (High-Level Directives) │
                          └─────────────┬─────────────┘
                                        │
             1. OP_BARNES_HUT_OCTREE    │  2. OP_GRAVITY_N_BODY
             (Handle #1 -> Octree)      │  (Handle #1 -> Handle #2)
                                        ▼
                          ┌───────────────────────────┐
                          │        DIRECTOR CPU       │
                          │  (Handle Table & Router)  │
                          └─────────────┬─────────────┘
                                        │
        ┌───────────────────────────────┼───────────────────────────────┐
        ▼                               ▼                               ▼
┌──────────────┐                ┌──────────────┐                ┌──────────────┐
│ GEOMETRY     │                │ PHYSICS      │                │ GRAPHICS     │
│ CORE         │                │ CORE         │                │ CORE         │
│ Builds 3D    │                │ Computes     │                │ Rasterizes   │
│ Octree & Mass│                │ N-Body Force │                │ VRAM & Detects│
│ Centers      │                │ & Recurrence │                │ Pixel Overlap│
└──────────────┘                └──────────────┘                └──────┬───────┘
                                                                       │
                                                       3. EVENT_COLLISION_DETECTED
                                                                       │
                                                                       ▼
                                                               ┌──────────────┐
                                                               │ ALGEBRA      │
                                                               │ CORE (Q8)    │
                                                               │ Resolves Star│
                                                               │ Merger State │
                                                               └──────────────┘
```

### Directive Sequence
1. **Architect** emits `OP_BARNES_HUT_OCTREE(Handle #1)`.
   - **Geometry Core** constructs 3D Octree hierarchy & mass centers ($O(N \log N)$).
2. **Architect** emits `OP_GRAVITY_N_BODY(Handle #1 -> Handle #2, CoeffHandle #3)`.
   - **Physics Core** computes $N$-body gravitational accelerations using the Octree and integrates velocity via **3-Term Recursion Engine**.
3. **Architect** emits `OP_DECAY_RASTER(Handle #2 -> VRAM)`.
   - **Graphics Core** draws stars into VRAM. If pixel overlap occurs, trips `EVENT_COLLISION_DETECTED`.
4. **Director** traps collision event and routes handles to **Algebra Core**.
   - **Algebra Core** resolves discrete post-collision state (star merger / spin swap) via $Q_8$ Cayley table lookup.

---

## Scenario 2: 4D Relativistic Spacetime & Quantum Particle Swarm

### Physics Description
Simulation of relativistic 4D spacetime particle trajectories in Minkowski space ($ds^2 = -c^2 dt^2 + dx^2 + dy^2 + dz^2$) with 4D hyper-spherical rotations and $Q_8$ spin flips.

### Directive Sequence
1. **Architect** emits `OP_METRIC_TRANSFORM(Handle #1 -> Handle #2, Mode: MINKOWSKI)`.
   - **Geometry Core** applies 4D Minkowski metric tensor transformations to spacetime vector stream.
2. **Architect** emits `OP_MATRIX_ROTATE(Handle #2 -> Handle #3, Mode: SO4)`.
   - **Matrix Core** applies 4D hyper-spherical rotation matrices in $SO(4)$ Lie algebra.
3. **Architect** emits `OP_GROUP_CAYLEY_LOOKUP(Handle #3 -> Handle #4)`.
   - **Algebra Core** looks up $Q_8$ quaternion spin transformations in Cayley table.
4. **Architect** emits `OP_DECAY_RASTER(Handle #4 -> VRAM)`.
   - **Graphics Core** projects 4D spacetime stream to 2D screen and renders fading motion trails.

---

## Scenario 3: Quantum Atomic Orbital Wavefunctions ($H$-Atom)

### Physics Description
Evaluation and visualization of 3D hydrogenic electron orbital wavefunctions $\psi_{n,l,m}(r, \theta, \phi) = R_{n,l}(r) \cdot Y_{l,m}(\theta, \phi)$ using associated Laguerre and Spherical Harmonics (Legendre) polynomial bases.

### Directive Sequence
1. **Architect** emits `OP_THREE_TERM_RECURSION(Handle_Radial -> Handle_OutR, CoeffHandle_Laguerre)`.
   - **Physics Core** evaluates radial hydrogen wavefunctions $R_{n,l}(r)$ using Laguerre 3-term recurrence coefficients.
2. **Architect** emits `OP_THREE_TERM_RECURSION(Handle_Angular -> Handle_OutY, CoeffHandle_Legendre)`.
   - **Physics Core** evaluates angular spherical harmonics $Y_{l,m}(\theta)$ using Associated Legendre 3-term recurrence coefficients.
3. **Architect** emits `OP_METRIC_TRANSFORM(Handle_Out -> Handle_Probability, Mode: SPHERICAL_TO_CARTESIAN)`.
   - **Geometry Core** converts spherical coordinates $(r, \theta, \phi)$ to Cartesian 3D space $(x,y,z)$.
4. **Architect** emits `OP_DECAY_RASTER(Handle_Probability -> VRAM)`.
   - **Graphics Core** renders electron probability density clouds $|\psi|^2$ into VRAM.

---

## Scenario 4: Non-Euclidean Wave Propagation in Curved Space

### Physics Description
Simulation of quantum/scalar wave propagation across a curved Poincare disk / Hyperbolic geometry ($g_{ij} = \frac{4}{(1 - r^2)^2} \delta_{ij}$).

### Directive Sequence
1. **Architect** emits `OP_METRIC_TRANSFORM(Handle_Grid -> Handle_CurvedGrid, Mode: HYPERBOLIC)`.
   - **Geometry Core** applies non-Euclidean hyperbolic metric tensor mapping.
2. **Architect** emits `OP_THREE_TERM_RECURSION(Handle_CurvedGrid -> Handle_WaveState, CoeffHandle_Bessel)`.
   - **Physics Core** solves wave propagation using Bessel / Chebyshev 3-term recurrence discretization.
3. **Architect** emits `OP_DECAY_RASTER(Handle_WaveState -> VRAM)`.
   - **Graphics Core** visualizes curved space wave interference patterns.

---

## Scenario 5: Lattice Quantum Chromodynamics (Lattice QCD) $SU(3)$ Color Gauge & Quark Confinement

### Physics Description
Simulation of $SU(3)$ non-Abelian color gauge fields on a $32 \times 32$ spatial lattice, evaluating Wilson action plaquette loops $P_{\mu\nu}$ and visualizing chromoelectric flux tube formation between Quark ($q$) and Antiquark ($\bar{q}$) color charges.

### Directive Sequence
1. **Architect** emits `OP_GROUP_CAYLEY_LOOKUP(Handle_Links -> Handle_Plaquette, Mode: SU3_MULT)`.
   - **Algebra Core** computes non-Abelian $SU(3)$ complex matrix products along plaquette links $U_\mu(x)$.
2. **Architect** emits `OP_THREE_TERM_RECURSION(Handle_Plaquette -> Handle_Action, Mode: WILSON_ACTION)`.
   - **Physics Core** evaluates Wilson action density $\mathcal{E}(x) = 1 - \frac{1}{3}\text{Re Tr}(P_{\mu\nu})$ and exponential string tension $\sigma(r)$.
3. **Architect** emits `OP_DECAY_RASTER(Handle_Action -> VRAM)`.
   - **Graphics Core** renders the glowing chromoelectric flux tube connecting the Quark-Antiquark pair.

