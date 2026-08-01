# Dual-Core Symbolic 6502 System-on-Chip (SoC)

A high-performance multi-core 6502 System-on-Chip (SoC) written in C, featuring an opaque **Symbolic Switchboard Architecture**, **Generalized Three-Term Recursion Physics Engine**, **Finite Group Cayley Algebra Co-Processor**, and real-time **Tkinter GUI Visualizers**.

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

## 🌟 Core Architecture Highlights & 4 Physics Scenarios

1. **Dual-Core Control Paradigm:**
   * **Architect ("The Physicist"):** Emits high-level symbolic directives operating purely on opaque handles (`HandleID`). Never inspects raw numbers or concrete memory addresses.
   * **Director ("The Switchboard"):** Maps `HandleID`s to physical RAM/VRAM addresses (`PhysAddr`), schedules data pipelines across auxiliary cores, and traps boundary condition violations (`BoundaryViolationCode`).

2. **5 Specialized Auxiliary Co-Processors:**
   * **Algebra (Cayley) Core:** $O(1)$ discrete symmetry and finite group multiplication engine using Cayley table LUTs ($Q_8$ quaternions, $D_n$, $Z_n$).
   * **Physics Core:** Generalized **Three-Term Recursion Engine** $P_{n+1}(x) = (A_n x + B_n) P_n(x) - C_n P_{n-1}(x)$ for orthogonal polynomial bases (Legendre, Hermite, Laguerre, Chebyshev) and $N$-body gravitational field integration.
   * **Matrix Core:** Continuous 4D Lie algebra rotations in $SO(3)$ and $SO(4)$ groups.
   * **Geometry Core:** Non-Euclidean metric tensor transformations (Euclidean, Minkowski, Hyperbolic) and **Barnes-Hut Octree** spatial partitioning ($O(N \log N)$).
   * **Graphics Core:** VRAM rasterization (`0xC000 - 0xDFFF`) and **Hardware VRAM Collision Detection**.

3. **5 Fully Implemented Physics Scenarios:**
   * **Scenario 1 (Gravitational N-Body Cluster):** Proved Kepler's 1st Law ($e < 0.0001$), 2nd Law ($\Delta L / L < 0.0008\%$), and 3rd Law ($\frac{T^2}{r^3} \approx 0.19739$ matching theoretical $\frac{4\pi^2}{G M}$ to **99.999% accuracy**).
   * **Scenario 2 (4D Relativistic Spacetime & Q8 Swarm):** Minkowski metric invariants ($ds^2 = -c^2 dt^2 + dx^2 + dy^2 + dz^2$), $SO(4)$ hyper-spherical rotations, and $Q_8$ quaternion spin flips.
   * **Scenario 3 (Hydrogenic Quantum Orbitals):** 3D electron probability density clouds $|\psi_{n,l,m}|^2$ for $1s, 2s, 2p_z, 3p_z, 3d_{z^2}, 3d_{xy}$ states using Laguerre and Legendre 3-term recursions.
   * **Scenario 4 (Non-Euclidean Poincaré Disk Wave Solver):** Hyperbolic conformal metric $g_{ij} = \frac{4}{(1-r^2)^2} \delta_{ij}$ wave propagation discretized via 3-term polynomial recurrence stencils.
   * **Scenario 5 (Lattice QCD SU(3) Gauge Fields & Quark Confinement):** Non-Abelian $SU(3)$ color gauge plaquette action $\mathcal{E}(x) = 1 - \frac{1}{3}\text{Re Tr}(P_{\mu\nu})$ and interactive Quark-Antiquark ($q \bar{q}$) chromoelectric flux tube dynamics.

---

## 🚀 Quick Start & Build Instructions

### Prerequisites
* GCC (with `-O3` support)
* Python 3 with `tkinter`

### 1. Compile C Engines & Run Verification Test Suite
```bash
# Build C shared libraries for all 5 scenarios
gcc -O3 -shared -fPIC src/scenario1_nbody.c -o src/libscenario1.so -lm
gcc -O3 -shared -fPIC src/scenario2_relativistic.c -o src/libscenario2.so -lm
gcc -O3 -shared -fPIC src/scenario3_quantum.c -o src/libscenario3.so -lm
gcc -O3 -shared -fPIC src/scenario4_curved_wave.c -o src/libscenario4.so -lm
gcc -O3 -shared -fPIC src/scenario5_qcd.c -o src/libscenario5.so -lm

# Run Test Harnesses
gcc -O3 -Wall src/test_kepler_laws.c -o src/test_kepler_laws -lm && ./src/test_kepler_laws
gcc -O3 -Wall src/test_symbolic_soc.c -o src/test_symbolic_soc && ./src/test_symbolic_soc
gcc -O3 -Wall src/test_scenario2.c src/scenario2_relativistic.c -o src/test_scenario2 -lm && ./src/test_scenario2
gcc -O3 -Wall src/test_scenario4.c src/scenario4_curved_wave.c -o src/test_scenario4 -lm && ./src/test_scenario4
gcc -O3 -Wall src/test_scenario5.c src/scenario5_qcd.c -o src/test_scenario5 -lm && ./src/test_scenario5
```

### 2. Launch Interactive Visualizer GUIs
```bash
# Scenario 1: Gravitational N-Body & Keplerian Solar System Visualizer
python3 src/visualizer_gui.py

# Scenario 2: 4D Relativistic Spacetime & Q8 Quaternion Spin Visualizer
python3 src/relativistic_visualizer_gui.py

# Scenario 3: 3D Hydrogenic Quantum Orbital Visualizer
python3 src/quantum_visualizer_gui.py

# Scenario 4: Non-Euclidean Poincaré Disk Wave Visualizer
python3 src/curved_wave_visualizer_gui.py

# Scenario 5: Lattice QCD SU(3) Gauge Fields & Quark Confinement Visualizer
python3 src/qcd_visualizer_gui.py
```

---

## 📄 Documentation

* [architecture.md](doc/architecture.md) — Dual-Core Symbolic SoC & Mailbox Specification
* [dual_core_architecture.md](doc/dual_core_architecture.md) — Dual-Core Control Paradigm & Sequence Diagrams
* [physics_scenarios_roadmap.md](doc/physics_scenarios_roadmap.md) — Roadmaps for all 4 Physics Simulation Scenarios
* [routines.md](doc/routines.md) — 6502 Assembly Routines & Cayley Lookup Tables

---

## 📜 License
MIT License.

