#!/usr/bin/env python3
import ctypes
import os
import sys
import math
import tkinter as tk
from tkinter import ttk

# Load C shared library libscenario5.so
script_dir = os.path.dirname(os.path.abspath(__file__))
lib_path = os.path.join(script_dir, "libscenario5.so")

if not os.path.exists(lib_path):
    print(f"Error: Shared library {lib_path} not found. Please compile scenario5_qcd.c first.")
    sys.exit(1)

lib = ctypes.CDLL(lib_path)

lib.init_qcd_lattice.argtypes = [ctypes.c_int, ctypes.c_float]
lib.init_qcd_lattice.restype = None

lib.set_quark_pair.argtypes = [ctypes.c_int, ctypes.c_int, ctypes.c_int, ctypes.c_int]
lib.set_quark_pair.restype = None

lib.step_qcd_lattice.argtypes = [ctypes.c_float, ctypes.c_int]
lib.step_qcd_lattice.restype = None

lib.get_chromoelectric_density.argtypes = [ctypes.POINTER(ctypes.c_float)]
lib.get_chromoelectric_density.restype = None

lib.get_string_snap_info.argtypes = [
    ctypes.POINTER(ctypes.c_int),
    ctypes.POINTER(ctypes.c_int),
    ctypes.POINTER(ctypes.c_int),
    ctypes.POINTER(ctypes.c_int),
    ctypes.POINTER(ctypes.c_int)
]
lib.get_string_snap_info.restype = None

lib.free_qcd_lattice.argtypes = []
lib.free_qcd_lattice.restype = None

class QCDVisualizerGUI:
    def __init__(self, root):
        self.root = root
        self.root.title("Argus SoC — Scenario 5: Lattice QCD SU(3) Gauge Fields & Quark Confinement")
        self.root.geometry("1024x768")
        self.root.configure(bg="#0b0e14")

        self.N = 32
        self.beta = 5.7
        self.sweeps = 3
        self.running = True

        # Quark and Antiquark positions
        self.qx, self.qy = 8, 16
        self.aqx, self.aqy = 24, 16
        self.active_quark = None # Dragging state ('q' or 'aq')

        lib.init_qcd_lattice(self.N, self.beta)
        lib.set_quark_pair(self.qx, self.qy, self.aqx, self.aqy)

        self.density_buf = (ctypes.c_float * (self.N * self.N))()

        self._build_ui()
        self._animate()

    def _build_ui(self):
        # Header Frame
        header = tk.Frame(self.root, bg="#161b22", bd=0)
        header.pack(fill="x", padx=10, pady=10)

        title = tk.Label(
            header,
            text="🔴🟢🔵 LATTICE QCD SU(3) GAUGE & QUARK CONFINEMENT",
            font=("Helvetica", 14, "bold"),
            fg="#f85149",
            bg="#161b22"
        )
        title.pack(anchor="w", padx=10, pady=5)

        subtitle = tk.Label(
            header,
            text="Non-Abelian SU(3) Plaquette Action • Chromoelectric Flux Tube • Dynamical q-q̄ Pair Production & String Snapping",
            font=("Helvetica", 9),
            fg="#8b949e",
            bg="#161b22"
        )
        subtitle.pack(anchor="w", padx=10, pady=(0, 5))

        # Main Layout Frame
        main_frame = tk.Frame(self.root, bg="#0b0e14")
        main_frame.pack(fill="both", expand=True, padx=10, pady=(0, 10))

        # Canvas for QCD Field & Flux Tube Rendering
        self.canvas = tk.Canvas(
            main_frame,
            width=650,
            height=600,
            bg="#05070a",
            highlightthickness=1,
            highlightbackground="#30363d"
        )
        self.canvas.pack(side="left", fill="both", expand=True)

        self.canvas.bind("<ButtonPress-1>", self._on_drag_start)
        self.canvas.bind("<B1-Motion>", self._on_drag_motion)
        self.canvas.bind("<ButtonRelease-1>", self._on_drag_release)

        # Control Panel Sidebar
        sidebar = tk.Frame(main_frame, width=280, bg="#161b22", highlightthickness=1, highlightbackground="#30363d")
        sidebar.pack(side="right", fill="y", padx=(10, 0))

        # Controls Title
        ctrl_title = tk.Label(sidebar, text="QCD GAUGE PARAMETERS", font=("Helvetica", 11, "bold"), fg="#c9d1d9", bg="#161b22")
        ctrl_title.pack(padx=10, pady=10, anchor="w")

        # Beta Coupling Slider
        tk.Label(sidebar, text="Gauge Coupling β (6/g²):", font=("Helvetica", 9), fg="#8b949e", bg="#161b22").pack(anchor="w", padx=10)
        self.slider_beta = ttk.Scale(sidebar, from_=1.0, to=10.0, value=5.7, command=self._update_params)
        self.slider_beta.pack(fill="x", padx=10, pady=(0, 10))

        # Sweeps Slider
        tk.Label(sidebar, text="Metropolis Sweeps / Frame:", font=("Helvetica", 9), fg="#8b949e", bg="#161b22").pack(anchor="w", padx=10)
        self.slider_sweeps = ttk.Scale(sidebar, from_=1, to=10, value=3, command=self._update_params)
        self.slider_sweeps.pack(fill="x", padx=10, pady=(0, 10))

        # Buttons
        btn_frame = tk.Frame(sidebar, bg="#161b22")
        btn_frame.pack(fill="x", padx=10, pady=10)

        self.btn_pause = tk.Button(btn_frame, text="Pause / Play", command=self._toggle_pause, bg="#21262d", fg="#c9d1d9", bd=0, pady=5)
        self.btn_pause.pack(side="left", expand=True, fill="x", padx=(0, 5))

        self.btn_reset = tk.Button(btn_frame, text="Reset Quarks", command=self._reset_quarks, bg="#21262d", fg="#c9d1d9", bd=0, pady=5)
        self.btn_reset.pack(side="right", expand=True, fill="x", padx=(5, 0))

        # Instructions
        instr = tk.Label(
            sidebar,
            text="💡 Interactive String Snapping:\nDrag the Red Quark (q) and Cyan Antiquark (q-bar) far apart (> 14 units). When energy exceeds 2 m_q, the string SNAPS and a virtual q'-q̄' pair pops out of the vacuum!",
            font=("Helvetica", 9, "italic"),
            fg="#8b949e",
            bg="#161b22",
            wraplength=240,
            justify="left"
        )
        instr.pack(padx=10, pady=20, anchor="w")

    def _update_params(self, val=None):
        self.beta = float(self.slider_beta.get())
        self.sweeps = int(self.slider_sweeps.get())
        lib.init_qcd_lattice(self.N, self.beta)
        lib.set_quark_pair(self.qx, self.qy, self.aqx, self.aqy)

    def _toggle_pause(self):
        self.running = not self.running

    def _reset_quarks(self):
        self.qx, self.qy = 8, 16
        self.aqx, self.aqy = 24, 16
        lib.set_quark_pair(self.qx, self.qy, self.aqx, self.aqy)

    def _pixel_to_grid(self, px, py):
        w_width = self.canvas.winfo_width() or 650
        w_height = self.canvas.winfo_height() or 600
        cell_size = min(w_width, w_height) / self.N
        gx = int(px / cell_size)
        gy = int(py / cell_size)
        return max(0, min(self.N - 1, gx)), max(0, min(self.N - 1, gy))

    def _on_drag_start(self, event):
        gx, gy = self._pixel_to_grid(event.x, event.y)
        d_q = math.hypot(gx - self.qx, gy - self.qy)
        d_aq = math.hypot(gx - self.aqx, gy - self.aqy)

        if d_q <= d_aq and d_q < 4:
            self.active_quark = 'q'
        elif d_aq < 4:
            self.active_quark = 'aq'

    def _on_drag_motion(self, event):
        if not self.active_quark: return
        gx, gy = self._pixel_to_grid(event.x, event.y)
        if self.active_quark == 'q':
            self.qx, self.qy = gx, gy
        else:
            self.aqx, self.aqy = gx, gy
        lib.set_quark_pair(self.qx, self.qy, self.aqx, self.aqy)

    def _on_drag_release(self, event):
        self.active_quark = None

    def _animate(self):
        if self.running:
            lib.step_qcd_lattice(0.016, self.sweeps)

        lib.get_chromoelectric_density(self.density_buf)

        snapped = ctypes.c_int()
        q2x, q2y = ctypes.c_int(), ctypes.c_int()
        aq2x, aq2y = ctypes.c_int(), ctypes.c_int()
        lib.get_string_snap_info(ctypes.byref(snapped), ctypes.byref(q2x), ctypes.byref(q2y), ctypes.byref(aq2x), ctypes.byref(aq2y))

        self.canvas.delete("all")
        w_width = self.canvas.winfo_width() or 650
        w_height = self.canvas.winfo_height() or 600
        cell_size = min(w_width, w_height) / self.N

        # Render Chromoelectric Field Energy Heatmap
        for y in range(self.N):
            for x in range(self.N):
                density = self.density_buf[y * self.N + x]
                norm = math.tanh(density * 1.5)

                if norm > 0.01:
                    r = int(min(255, 300 * norm))
                    g = int(min(255, 200 * max(0.0, norm - 0.2)))
                    b = int(min(255, 255 * max(0.0, norm - 0.6)))
                    color = f"#{r:02x}{g:02x}{b:02x}"
                else:
                    color = "#05070a"

                px = x * cell_size
                py = y * cell_size
                self.canvas.create_rectangle(px, py, px + cell_size, py + cell_size, fill=color, outline="")

        # Render Primary Quark (q1) - Red Sphere
        q_px = (self.qx + 0.5) * cell_size
        q_py = (self.qy + 0.5) * cell_size
        r_q = cell_size * 0.8
        self.canvas.create_oval(q_px - r_q, q_py - r_q, q_px + r_q, q_py + r_q, fill="#ff0044", outline="#ffffff", width=2)
        self.canvas.create_text(q_px, q_py, text="q₁", font=("Helvetica", 10, "bold"), fill="#ffffff")

        # Render Primary Antiquark (q1-bar) - Cyan Sphere
        aq_px = (self.aqx + 0.5) * cell_size
        aq_py = (self.aqy + 0.5) * cell_size
        self.canvas.create_oval(aq_px - r_q, aq_py - r_q, aq_px + r_q, aq_py + r_q, fill="#00f0ff", outline="#ffffff", width=2)
        self.canvas.create_text(aq_px, aq_py, text="q̄₁", font=("Helvetica", 10, "bold"), fill="#000000")

        # If String Snapped, Render Produced Virtual Quark-Antiquark Pair (q2, q2-bar)
        if snapped.value:
            # Render Produced Antiquark (q2-bar) - Green Sphere
            aq2_px = (aq2x.value + 0.5) * cell_size
            aq2_py = (aq2y.value + 0.5) * cell_size
            self.canvas.create_oval(aq2_px - r_q, aq2_py - r_q, aq2_px + r_q, aq2_py + r_q, fill="#00ff66", outline="#ffffff", width=2)
            self.canvas.create_text(aq2_px, aq2_py, text="q̄₂", font=("Helvetica", 10, "bold"), fill="#000000")

            # Render Produced Quark (q2) - Orange Sphere
            q2_px = (q2x.value + 0.5) * cell_size
            q2_py = (q2y.value + 0.5) * cell_size
            self.canvas.create_oval(q2_px - r_q, q2_py - r_q, q2_px + r_q, q2_py + r_q, fill="#ff9900", outline="#ffffff", width=2)
            self.canvas.create_text(q2_px, q2_py, text="q₂", font=("Helvetica", 10, "bold"), fill="#000000")

            # Draw "STRING SNAPPED!" Alert Text
            self.canvas.create_text(w_width / 2.0, 30, text="⚡ STRING SNAPPED! Virtual q₂-q̄₂ Pair Produced from Vacuum!", font=("Helvetica", 11, "bold"), fill="#ffcc00")

        self.root.after(16, self._animate)

    def on_closing(self):
        lib.free_qcd_lattice()
        self.root.destroy()

if __name__ == "__main__":
    root = tk.Tk()
    app = QCDVisualizerGUI(root)
    root.protocol("WM_DELETE_WINDOW", app.on_closing)
    root.mainloop()
