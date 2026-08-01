#!/usr/bin/env python3
import ctypes
import os
import sys
import math
import tkinter as tk
from tkinter import ttk

# Load C shared library libscenario2.so
script_dir = os.path.dirname(os.path.abspath(__file__))
lib_path = os.path.join(script_dir, "libscenario2.so")

if not os.path.exists(lib_path):
    print(f"Error: Shared library {lib_path} not found. Please compile scenario2_relativistic.c first.")
    sys.exit(1)

lib = ctypes.CDLL(lib_path)

# Define function signatures
lib.init_particle_swarm.argtypes = [ctypes.c_int]
lib.init_particle_swarm.restype = None

lib.step_relativistic_swarm.argtypes = [ctypes.c_float, ctypes.c_float, ctypes.c_float]
lib.step_relativistic_swarm.restype = None

lib.get_particle_swarm_data.argtypes = [ctypes.POINTER(ctypes.c_float), ctypes.POINTER(ctypes.c_uint8)]
lib.get_particle_swarm_data.restype = None

lib.free_particle_swarm.argtypes = []
lib.free_particle_swarm.restype = None

# Color map for Q8 Quaternion Spin States
SPIN_COLORS = [
    "#00f0ff", # 1  (Cyan)
    "#ff0055", # -1 (Neon Red)
    "#00ff66", # i  (Bright Green)
    "#ff00ff", # -i (Magenta)
    "#ffcc00", # j  (Yellow)
    "#aa00ff", # -j (Purple)
    "#ffffff", # k  (White)
    "#ff6600"  # -k (Orange)
]

SPIN_LABELS = ["1", "-1", "i", "-i", "j", "-j", "k", "-k"]

class RelativisticVisualizerGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("Argus SoC — Scenario 2: 4D Relativistic Spacetime & Q8 Spin Swarm")
        self.root.geometry("1024x768")
        self.root.configure(bg="#0b0e14")

        self.n_particles = 250
        self.angle_xy = 0.015
        self.angle_zw = 0.025
        self.running = True

        lib.init_particle_swarm(self.n_particles)

        self.coords_buf = (ctypes.c_float * (self.n_particles * 4))()
        self.spins_buf = (ctypes.c_uint8 * self.n_particles)()

        self._build_ui()
        self._animate()

    def _build_ui(self):
        # Header Frame
        header = tk.Frame(self.root, bg="#161b22", bd=0, relief="flat")
        header.pack(fill="x", padx=10, pady=10)

        title = tk.Label(
            header,
            text="🌌 4D RELATIVISTIC SPACETIME & Q8 SPIN SWARM",
            font=("Helvetica", 14, "bold"),
            fg="#58a6ff",
            bg="#161b22"
        )
        title.pack(anchor="w", padx=10, pady=5)

        subtitle = tk.Label(
            header,
            text="SO(4) Hyper-Spherical Rotations • Minkowski Spacetime Invariant ds² • Q8 Quaternion Cayley Spin Inversions",
            font=("Helvetica", 9),
            fg="#8b949e",
            bg="#161b22"
        )
        subtitle.pack(anchor="w", padx=10, pady=(0, 5))

        # Main Layout Frame
        main_frame = tk.Frame(self.root, bg="#0b0e14")
        main_frame.pack(fill="both", expand=True, padx=10, pady=(0, 10))

        # Canvas for 4D Projection
        self.canvas = tk.Canvas(
            main_frame,
            width=700,
            height=600,
            bg="#05070a",
            highlightthickness=1,
            highlightbackground="#30363d"
        )
        self.canvas.pack(side="left", fill="both", expand=True)

        # Control Panel Sidebar
        sidebar = tk.Frame(main_frame, width=280, bg="#161b22", highlightthickness=1, highlightbackground="#30363d")
        sidebar.pack(side="right", fill="y", padx=(10, 0))

        # Controls Header
        ctrl_title = tk.Label(sidebar, text="CONTROLS & HYPER-PARAMS", font=("Helvetica", 11, "bold"), fg="#c9d1d9", bg="#161b22")
        ctrl_title.pack(padx=10, pady=10, anchor="w")

        # XY Plane Speed Slider
        tk.Label(sidebar, text="SO(4) XY Plane Speed:", font=("Helvetica", 9), fg="#8b949e", bg="#161b22").pack(anchor="w", padx=10)
        self.slider_xy = ttk.Scale(sidebar, from_=0.0, to=0.08, value=0.015, command=self._update_params)
        self.slider_xy.pack(fill="x", padx=10, pady=(0, 10))

        # ZW Plane Speed Slider
        tk.Label(sidebar, text="SO(4) ZW Plane Speed:", font=("Helvetica", 9), fg="#8b949e", bg="#161b22").pack(anchor="w", padx=10)
        self.slider_zw = ttk.Scale(sidebar, from_=0.0, to=0.08, value=0.025, command=self._update_params)
        self.slider_zw.pack(fill="x", padx=10, pady=(0, 10))

        # Buttons
        btn_frame = tk.Frame(sidebar, bg="#161b22")
        btn_frame.pack(fill="x", padx=10, pady=10)

        self.btn_pause = tk.Button(btn_frame, text="Pause / Play", command=self._toggle_pause, bg="#21262d", fg="#c9d1d9", activebackground="#30363d", activeforeground="#ffffff", bd=0, padding=5)
        self.btn_pause.pack(side="left", expand=True, fill="x", padx=(0, 5))

        self.btn_reset = tk.Button(btn_frame, text="Reset Swarm", command=self._reset_swarm, bg="#21262d", fg="#c9d1d9", activebackground="#30363d", activeforeground="#ffffff", bd=0, padding=5)
        self.btn_reset.pack(side="right", expand=True, fill="x", padx=(5, 0))

        # Spin Legend Frame
        legend_frame = tk.Frame(sidebar, bg="#161b22")
        legend_frame.pack(fill="x", padx=10, pady=10)

        tk.Label(legend_frame, text="Q8 QUATERNION SPINS", font=("Helvetica", 10, "bold"), fg="#58a6ff", bg="#161b22").pack(anchor="w", pady=(0, 5))

        for i in range(8):
            row = tk.Frame(legend_frame, bg="#161b22")
            row.pack(fill="x", pady=2)
            swatch = tk.Canvas(row, width=12, height=12, bg=SPIN_COLORS[i], highlightthickness=0)
            swatch.pack(side="left", padx=(0, 5))
            lbl = tk.Label(row, text=f"Spin [{SPIN_LABELS[i]}]", font=("Helvetica", 9), fg="#c9d1d9", bg="#161b22")
            lbl.pack(side="left")

    def _update_params(self, val=None):
        self.angle_xy = float(self.slider_xy.get())
        self.angle_zw = float(self.slider_zw.get())

    def _toggle_pause(self):
        self.running = not self.running

    def _reset_swarm(self):
        lib.init_particle_swarm(self.n_particles)

    def _animate(self):
        if self.running:
            lib.step_relativistic_swarm(0.016, self.angle_xy, self.angle_zw)

        lib.get_particle_swarm_data(self.coords_buf, self.spins_buf)

        self.canvas.delete("all")
        w_width = self.canvas.winfo_width() or 700
        w_height = self.canvas.winfo_height() or 600
        cx, cy = w_width / 2.0, w_height / 2.0
        scale = min(w_width, w_height) / 8.0

        # Draw 4D Hypercube / Coordinate Axes Guidelines
        self.canvas.create_oval(cx - 3.0 * scale, cy - 3.0 * scale, cx + 3.0 * scale, cy + 3.0 * scale, outline="#21262d", width=1, dash=(2, 4))
        self.canvas.create_line(cx - 3.5 * scale, cy, cx + 3.5 * scale, cy, fill="#161b22")
        self.canvas.create_line(cx, cy - 3.5 * scale, cx, cy + 3.5 * scale, fill="#161b22")

        # Project and Draw Particles
        for i in range(self.n_particles):
            x = self.coords_buf[i * 4 + 0]
            y = self.coords_buf[i * 4 + 1]
            z = self.coords_buf[i * 4 + 2]
            w = self.coords_buf[i * 4 + 3]
            spin = self.spins_buf[i]

            # Perspective projection from 4D (w) to 3D to 2D
            perspective = 1.0 / (1.0 + w * 0.15)
            px = cx + x * scale * perspective
            py = cy - y * scale * perspective
            size = max(2.0, (z + 4.0) * 1.5 * perspective)

            color = SPIN_COLORS[spin % 8]
            self.canvas.create_oval(px - size, py - size, px + size, py + size, fill=color, outline="")

        self.root.after(16, self._animate)

    def on_closing(self):
        lib.free_particle_swarm()
        self.root.destroy()

if __name__ == "__main__":
    root = tk.Tk()
    app = RelativisticVisualizerGUI(root)
    root.protocol("WM_DELETE_WINDOW", app.on_closing)
    root.mainloop()
