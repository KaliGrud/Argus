#!/usr/bin/env python3
import ctypes
import os
import sys
import math
import tkinter as tk
from tkinter import ttk

# Load C shared library libscenario4.so
script_dir = os.path.dirname(os.path.abspath(__file__))
lib_path = os.path.join(script_dir, "libscenario4.so")

if not os.path.exists(lib_path):
    print(f"Error: Shared library {lib_path} not found. Please compile scenario4_curved_wave.c first.")
    sys.exit(1)

lib = ctypes.CDLL(lib_path)

lib.init_hyperbolic_wave_grid.argtypes = [ctypes.c_int, ctypes.c_float]
lib.init_hyperbolic_wave_grid.restype = None

lib.pulse_wave_source.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_float]
lib.pulse_wave_source.restype = None

lib.step_hyperbolic_wave.argtypes = [ctypes.c_float, ctypes.c_float]
lib.step_hyperbolic_wave.restype = None

lib.get_wave_field.argtypes = [ctypes.POINTER(ctypes.c_float)]
lib.get_wave_field.restype = None

lib.free_hyperbolic_wave_grid.argtypes = []
lib.free_hyperbolic_wave_grid.restype = None

class HyperbolicWaveVisualizerGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("Argus SoC — Scenario 4: Non-Euclidean Poincaré Disk Wave Solver")
        self.root.geometry("1024x768")
        self.root.configure(bg="#0b0e14")

        self.N = 64
        self.wave_speed = 1.0
        self.damping = 0.002
        self.running = True

        lib.init_hyperbolic_wave_grid(self.N, self.wave_speed)
        # Pulse initial center wave
        lib.pulse_wave_source(self.N // 2, self.N // 2, 8.0)

        self.field_buf = (ctypes.c_float * (self.N * self.N))()

        self._build_ui()
        self._animate()

    def _build_ui(self):
        # Header Frame
        header = tk.Frame(self.root, bg="#161b22", bd=0)
        header.pack(fill="x", padx=10, pady=10)

        title = tk.Label(
            header,
            text="🌀 NON-EUCLIDEAN POINCARÉ DISK WAVE SOLVER",
            font=("Helvetica", 14, "bold"),
            fg="#a371f7",
            bg="#161b22"
        )
        title.pack(anchor="w", padx=10, pady=5)

        subtitle = tk.Label(
            header,
            text="Hyperbolic Metric g_ij = 4/(1-r²)² • 3-Term Recursion Stencil • Curved Space Wave Propagation",
            font=("Helvetica", 9),
            fg="#8b949e",
            bg="#161b22"
        )
        subtitle.pack(anchor="w", padx=10, pady=(0, 5))

        # Main Layout Frame
        main_frame = tk.Frame(self.root, bg="#0b0e14")
        main_frame.pack(fill="both", expand=True, padx=10, pady=(0, 10))

        # Canvas for Wave Rendering
        self.canvas = tk.Canvas(
            main_frame,
            width=650,
            height=600,
            bg="#05070a",
            highlightthickness=1,
            highlightbackground="#30363d"
        )
        self.canvas.pack(side="left", fill="both", expand=True)
        self.canvas.bind("<Button-1>", self._on_canvas_click)

        # Control Panel Sidebar
        sidebar = tk.Frame(main_frame, width=280, bg="#161b22", highlightthickness=1, highlightbackground="#30363d")
        sidebar.pack(side="right", fill="y", padx=(10, 0))

        # Controls Title
        ctrl_title = tk.Label(sidebar, text="WAVE HYPER-PARAMETERS", font=("Helvetica", 11, "bold"), fg="#c9d1d9", bg="#161b22")
        ctrl_title.pack(padx=10, pady=10, anchor="w")

        # Wave Speed Slider
        tk.Label(sidebar, text="Phase Velocity Speed:", font=("Helvetica", 9), fg="#8b949e", bg="#161b22").pack(anchor="w", padx=10)
        self.slider_speed = ttk.Scale(sidebar, from_=0.2, to=2.5, value=1.0, command=self._update_params)
        self.slider_speed.pack(fill="x", padx=10, pady=(0, 10))

        # Damping Slider
        tk.Label(sidebar, text="Damping Coefficient:", font=("Helvetica", 9), fg="#8b949e", bg="#161b22").pack(anchor="w", padx=10)
        self.slider_damping = ttk.Scale(sidebar, from_=0.0, to=0.01, value=0.002, command=self._update_params)
        self.slider_damping.pack(fill="x", padx=10, pady=(0, 10))

        # Action Buttons
        btn_frame = tk.Frame(sidebar, bg="#161b22")
        btn_frame.pack(fill="x", padx=10, pady=10)

        self.btn_pause = tk.Button(btn_frame, text="Pause / Play", command=self._toggle_pause, bg="#21262d", fg="#c9d1d9", bd=0, pady=5)
        self.btn_pause.pack(side="left", expand=True, fill="x", padx=(0, 5))

        self.btn_pulse = tk.Button(btn_frame, text="Pulse Center", command=self._pulse_center, bg="#21262d", fg="#c9d1d9", bd=0, pady=5)
        self.btn_pulse.pack(side="right", expand=True, fill="x", padx=(5, 0))

        # Instructions Label
        instr = tk.Label(
            sidebar,
            text="💡 Tip: Click anywhere inside the Poincaré Disk on the canvas to spawn custom wave pulses!",
            font=("Helvetica", 9, "italic"),
            fg="#8b949e",
            bg="#161b22",
            wraplength=240,
            justify="left"
        )
        instr.pack(padx=10, pady=20, anchor="w")

    def _update_params(self, val=None):
        self.wave_speed = float(self.slider_speed.get())
        self.damping = float(self.slider_damping.get())

    def _toggle_pause(self):
        self.running = not self.running

    def _pulse_center(self):
        lib.pulse_wave_source(self.N // 2, self.N // 2, 8.0)

    def _on_canvas_click(self, event):
        w_width = self.canvas.winfo_width() or 650
        w_height = self.canvas.winfo_height() or 600
        cx, cy = w_width / 2.0, w_height / 2.0
        disk_radius = min(w_width, w_height) * 0.42

        # Convert click pixel to grid coords (gx, gy)
        gx = int(((event.x - (cx - disk_radius)) / (2.0 * disk_radius)) * self.N)
        gy = int(((event.y - (cy - disk_radius)) / (2.0 * disk_radius)) * self.N)

        if 0 <= gx < self.N and 0 <= gy < self.N:
            lib.pulse_wave_source(gx, gy, 10.0)

    def _animate(self):
        if self.running:
            lib.step_hyperbolic_wave(0.016, self.damping)

        lib.get_wave_field(self.field_buf)

        self.canvas.delete("all")
        w_width = self.canvas.winfo_width() or 650
        w_height = self.canvas.winfo_height() or 600
        cx, cy = w_width / 2.0, w_height / 2.0
        disk_radius = min(w_width, w_height) * 0.42

        # Draw Poincaré Disk Boundary Circle
        self.canvas.create_oval(cx - disk_radius, cy - disk_radius, cx + disk_radius, cy + disk_radius, outline="#a371f7", width=2)

        # Draw Grid Cells inside Poincaré Disk
        cell_size = (2.0 * disk_radius) / self.N

        for y in range(0, self.N, 2): # Subsample 2x for smooth rendering
            for x in range(0, self.N, 2):
                nx = ((float(x) / (self.N - 1)) * 2.0 - 1.0)
                ny = ((float(y) / (self.N - 1)) * 2.0 - 1.0)
                r2 = nx * nx + ny * ny

                if r2 < 0.94: # Inside Poincaré Disk
                    amp = self.field_buf[y * self.N + x]
                    px = (cx - disk_radius) + x * cell_size
                    py = (cy - disk_radius) + y * cell_size

                    # Map wave amplitude to color palette
                    val = max(-1.0, min(1.0, amp * 0.25))
                    if abs(val) < 0.02:
                        color = "#05070a" # Dark baseline flat space
                    elif val > 0:
                        # Positive Wave Peak: Bright Cyan (#00f0ff)
                        r = int(0 * (1 - val) + 0 * val)
                        g = int(20 * (1 - val) + 240 * val)
                        b = int(40 * (1 - val) + 255 * val)
                        color = f"#{r:02x}{g:02x}{b:02x}"
                    else:
                        # Negative Wave Trough: Bright Magenta (#ff0088)
                        val_abs = abs(val)
                        r = int(255 * val_abs)
                        g = int(0 * val_abs)
                        b = int(136 * val_abs)
                        color = f"#{r:02x}{g:02x}{b:02x}"

                    self.canvas.create_rectangle(px, py, px + cell_size * 2, py + cell_size * 2, fill=color, outline="")

        self.root.after(16, self._animate)

    def on_closing(self):
        lib.free_hyperbolic_wave_grid()
        self.root.destroy()

if __name__ == "__main__":
    root = tk.Tk()
    app = HyperbolicWaveVisualizerGUI(root)
    root.protocol("WM_DELETE_WINDOW", app.on_closing)
    root.mainloop()
