#!/usr/bin/env python3
import ctypes
import os
import sys
import math
import tkinter as tk
from tkinter import ttk, scrolledtext

# C Structure mapping
class DensityPoint(ctypes.Structure):
    _fields_ = [
        ("x", ctypes.c_float),
        ("y", ctypes.c_float),
        ("z", ctypes.c_float),
        ("r", ctypes.c_float),
        ("theta", ctypes.c_float),
        ("phi", ctypes.c_float),
        ("psi", ctypes.c_float),
        ("probability", ctypes.c_float)
    ]

# Load C Shared Library
LIB_PATH = os.path.join(os.path.dirname(__file__), "libscenario3.so")
if not os.path.exists(LIB_PATH):
    print(f"Error: {LIB_PATH} not found. Please compile scenario3_quantum.c first.")
    sys.exit(1)

lib = ctypes.CDLL(LIB_PATH)

# C Functions setup
lib.create_scenario3_soc.argtypes = [ctypes.c_uint8, ctypes.c_uint8, ctypes.c_int8]
lib.create_scenario3_soc.restype = ctypes.c_void_p

lib.free_scenario3_soc.argtypes = [ctypes.c_void_p]
lib.compute_quantum_orbital.argtypes = [ctypes.c_void_p]

lib.get_quantum_cloud.argtypes = [ctypes.c_void_p]
lib.get_quantum_cloud.restype = ctypes.POINTER(DensityPoint)

lib.get_quantum_vram.argtypes = [ctypes.c_void_p]
lib.get_quantum_vram.restype = ctypes.POINTER(ctypes.c_uint8)

lib.set_quantum_state.argtypes = [ctypes.c_void_p, ctypes.c_uint8, ctypes.c_uint8, ctypes.c_int8]

ORBITAL_PRESETS = [
    ("1s", 1, 0, 0, "Spherical Ground State"),
    ("2s", 2, 0, 0, "Spherical Node State"),
    ("2pz", 2, 1, 0, "Z-Axis Dumbbell"),
    ("3pz", 3, 1, 0, "Radial Node Dumbbell"),
    ("3dz²", 3, 2, 0, "Donut Ring & Dumbbell"),
    ("3dxy", 3, 2, 2, "4-Clover Leaf Pattern")
]

class QuantumVisualizerApp(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("Dual-Core Symbolic 6502 SoC — Hydrogenic Quantum Orbital Visualizer")
        self.geometry("1180x800")
        self.configure(bg="#0B0E14")

        # Initial Quantum State: 2pz (n=2, l=1, m=0)
        self.current_preset = ORBITAL_PRESETS[2] # 2pz
        self.soc_ptr = lib.create_scenario3_soc(2, 1, 0)
        lib.compute_quantum_orbital(self.soc_ptr)

        self.rot_angle = 0.0
        self.is_rotating = True

        self.setup_ui()
        self.update_displays()
        self.animate_rotation()

    def setup_ui(self):
        # --- TITLE BANNER ---
        header = tk.Frame(self, bg="#131B2A", height=50)
        header.pack(fill=tk.X, side=tk.TOP)
        title_lbl = tk.Label(header, text="DUAL-CORE SYMBOLIC SoC: HYDROGENIC QUANTUM ORBITALS (Ψ_n,l,m)",
                             font=("Consolas", 14, "bold"), fg="#80DEEA", bg="#131B2A")
        title_lbl.pack(pady=10)

        # --- MAIN CONTAINER ---
        main_frame = tk.Frame(self, bg="#0B0E14")
        main_frame.pack(fill=tk.BOTH, expand=True, padx=10, pady=10)

        # LEFT COLUMN: CANVASES
        left_col = tk.Frame(main_frame, bg="#0B0E14")
        left_col.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=5)

        # 1. Quantum Probability Density Cloud Canvas
        cloud_lbl = tk.Label(left_col, text="3D Quantum Density Cloud |Ψ|² (Laguerre & Legendre Cores)",
                             font=("Consolas", 10, "bold"), fg="#EA80FC", bg="#0B0E14")
        cloud_lbl.pack(anchor=tk.W)

        self.cloud_canvas = tk.Canvas(left_col, width=460, height=460, bg="#030508", highlightthickness=1, highlightbackground="#1E2A38")
        self.cloud_canvas.pack(pady=5)

        # 2. VRAM 16x16 Framebuffer Canvas
        vram_lbl = tk.Label(left_col, text="Hardware VRAM Density Map ($C000) (Graphics Core)",
                            font=("Consolas", 10, "bold"), fg="#80CBC4", bg="#0B0E14")
        vram_lbl.pack(anchor=tk.W, pady=(5, 0))

        self.vram_canvas = tk.Canvas(left_col, width=240, height=180, bg="#030508", highlightthickness=1, highlightbackground="#1E2A38")
        self.vram_canvas.pack(anchor=tk.W, pady=5)

        # RIGHT COLUMN: CONTROLS, INFO & LOGS
        right_col = tk.Frame(main_frame, bg="#131B2A", width=460, highlightthickness=1, highlightbackground="#1E2A38")
        right_col.pack(side=tk.RIGHT, fill=tk.BOTH, expand=True, padx=5)

        dash_lbl = tk.Label(right_col, text="QUANTUM ORBITAL SELECTOR & DIRECTIVE LOG",
                            font=("Consolas", 11, "bold"), fg="#FFD54F", bg="#131B2A")
        dash_lbl.pack(anchor=tk.W, padx=10, pady=5)

        # Orbital Buttons Frame
        btn_grid = tk.Frame(right_col, bg="#131B2A")
        btn_grid.pack(fill=tk.X, padx=10, pady=5)

        for idx, preset in enumerate(ORBITAL_PRESETS):
            name, n, l, m, desc = preset
            b = tk.Button(btn_grid, text=f"{name}", font=("Consolas", 9, "bold"),
                          bg="#1E2A38", fg="#00E676", width=8,
                          command=lambda p=preset: self.select_orbital(p))
            row = idx // 3
            col = idx % 3
            b.grid(row=row, column=col, padx=3, pady=3)

        # Active State Label
        self.state_lbl = tk.Label(right_col, text="", font=("Consolas", 10, "bold"),
                                  fg="#FF80AB", bg="#131B2A", anchor=tk.W)
        self.state_lbl.pack(fill=tk.X, padx=10, pady=5)

        # Log Output Box
        self.log_box = scrolledtext.ScrolledText(right_col, height=22, font=("Consolas", 9),
                                                 bg="#030508", fg="#00FF66", insertbackground="white")
        self.log_box.pack(fill=tk.BOTH, expand=True, padx=10, pady=10)

        self.log("==========================================================")
        self.log("[System] Initialized Hydrogenic Quantum Orbital Engine.")
        self.log("[Physics Core] 3-Term Recurrence: Laguerre L_k^alpha & Legendre P_l^m.")
        self.log("[Geometry Core] Spherical (r, theta, phi) -> Cartesian (x,y,z).")
        self.log("==========================================================")

    def log(self, msg):
        self.log_box.insert(tk.END, msg + "\n")
        self.log_box.see(tk.END)

    def select_orbital(self, preset):
        name, n, l, m, desc = preset
        self.current_preset = preset
        lib.set_quantum_state(self.soc_ptr, n, l, m)

        self.log(f"\n[Architect] Switched Quantum State: {name} (n={n}, l={l}, m={m})")
        self.log(f"[Physics Core] Evaluated Laguerre L_{n-l-1}^{2*l+1}(r) & Legendre P_{l}^{m}(cos theta)")
        self.log(f"[Geometry Core] Converted 1024 density points to 3D Cartesian coordinates")

        self.update_displays()

    def animate_rotation(self):
        if self.is_rotating:
            self.rot_angle += 0.04
            self.update_displays()
        self.after(40, self.animate_rotation)

    def update_displays(self):
        name, n, l, m, desc = self.current_preset
        self.state_lbl.config(text=f"Active Orbital: {name} (n={n}, l={l}, m={m}) — {desc}")

        # 1. Render 3D Probability Density Cloud
        self.cloud_canvas.delete("all")

        cx, cy = 230, 230
        cos_a = math.cos(self.rot_angle)
        sin_a = math.sin(self.rot_angle)

        pts_ptr = lib.get_quantum_cloud(self.soc_ptr)
        max_prob = 1e-6
        for i in range(1024):
            if pts_ptr[i].probability > max_prob:
                max_prob = pts_ptr[i].probability

        r_scale = n * n * 3.5
        scale_px = 120.0 / r_scale

        for i in range(0, 1024, 2):
            pt = pts_ptr[i]
            if pt.probability < max_prob * 0.05:
                continue # Filter background noise

            # 3D Y-axis Rotation
            rx = pt.x * cos_a - pt.z * sin_a
            ry = pt.y
            rz = pt.x * sin_a + pt.z * cos_a

            # 2D Screen Projection
            screen_x = cx + rx * scale_px
            screen_y = cy - ry * scale_px - rz * (scale_px * 0.3)

            norm_p = pt.probability / max_prob
            size = 1 + int(norm_p * 4)

            # Color intensity gradient: Cyan -> Magenta -> Yellow
            if norm_p > 0.6:
                col = "#FFD54F" # Yellow (High density)
            elif norm_p > 0.2:
                col = "#EA80FC" # Magenta (Mid density)
            else:
                col = "#80DEEA" # Cyan (Low density)

            self.cloud_canvas.create_oval(screen_x - size, screen_y - size, screen_x + size, screen_y + size,
                                          fill=col, outline="")

        # 2. Render VRAM 16x16 Framebuffer
        self.vram_canvas.delete("all")
        vram_ptr = lib.get_quantum_vram(self.soc_ptr)

        cell_w = 14
        cell_h = 10
        for y in range(16):
            for x in range(16):
                val = vram_ptr[y * 16 + x]
                rx = 10 + x * cell_w
                ry = 10 + y * cell_h

                if val > 0:
                    intensity = val / 255.0
                    if intensity > 0.6:
                        col = "#FFD54F"
                    elif intensity > 0.2:
                        col = "#EA80FC"
                    else:
                        col = "#80DEEA"
                    self.vram_canvas.create_rectangle(rx, ry, rx + cell_w - 1, ry + cell_h - 1,
                                                      fill=col, outline="")
                else:
                    self.vram_canvas.create_rectangle(rx, ry, rx + cell_w - 1, ry + cell_h - 1,
                                                      fill="#0B0E14", outline="#1E2A38")

    def destroy(self):
        lib.free_scenario3_soc(self.soc_ptr)
        super().destroy()

if __name__ == "__main__":
    app = QuantumVisualizerApp()
    app.mainloop()
