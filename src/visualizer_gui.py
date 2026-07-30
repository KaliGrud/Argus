#!/usr/bin/env python3
import ctypes
import os
import sys
import tkinter as tk
from tkinter import ttk, scrolledtext

# C Structures mapping
class Particle(ctypes.Structure):
    _fields_ = [
        ("x", ctypes.c_float),
        ("y", ctypes.c_float),
        ("z", ctypes.c_float),
        ("vx", ctypes.c_float),
        ("vy", ctypes.c_float),
        ("vz", ctypes.c_float),
        ("mass", ctypes.c_float),
        ("spin_state", ctypes.c_uint8)
    ]

# Load C Shared Library
LIB_PATH = os.path.join(os.path.dirname(__file__), "libscenario1.so")
if not os.path.exists(LIB_PATH):
    print(f"Error: {LIB_PATH} not found. Please compile scenario1_nbody.c first.")
    sys.exit(1)

lib = ctypes.CDLL(LIB_PATH)

# C Functions setup
lib.create_scenario1_soc.restype = ctypes.c_void_p
lib.create_bound_system_soc.restype = ctypes.c_void_p
lib.free_scenario1_soc.argtypes = [ctypes.c_void_p]

lib.step_simulation_frame.argtypes = [ctypes.c_void_p]

lib.get_star_particles.argtypes = [ctypes.c_void_p]
lib.get_star_particles.restype = ctypes.POINTER(Particle)

lib.get_vram_buffer.argtypes = [ctypes.c_void_p]
lib.get_vram_buffer.restype = ctypes.POINTER(ctypes.c_uint8)

lib.get_spin_name.argtypes = [ctypes.c_uint8]
lib.get_spin_name.restype = ctypes.c_char_p

STAR_COLORS = [
    "#FFD700", "#FF5722", "#E91E63", "#9C27B0",
    "#673AB7", "#3F51B5", "#2196F3", "#00BCD4"
]

class SoCVisualizerApp(tk.Tk):
    def __init__(self):
        super().__init__()
        self.title("Dual-Core Symbolic 6502 SoC — N-Body & Q8 Spin Visualizer")
        self.geometry("1150x780")
        self.configure(bg="#121212")

        # Init C SoC Instance (Default: Bound Keplerian System)
        self.soc_ptr = lib.create_bound_system_soc()
        self.mode_name = "Bound Keplerian System"
        self.is_running = False
        self.frame_count = 0
        self.delay_ms = 80

        self.setup_ui()
        self.update_displays()

    def setup_ui(self):
        # --- TITLE BANNER ---
        header = tk.Frame(self, bg="#1E1E1E", height=50)
        header.pack(fill=tk.X, side=tk.TOP)
        title_lbl = tk.Label(header, text="DUAL-CORE SYMBOLIC SoC: GRAVITATIONAL SYSTEM VISUALIZER",
                             font=("Consolas", 14, "bold"), fg="#00E676", bg="#1E1E1E")
        title_lbl.pack(pady=10)

        # --- MAIN CONTAINER ---
        main_frame = tk.Frame(self, bg="#121212")
        main_frame.pack(fill=tk.BOTH, expand=True, padx=10, pady=10)

        # LEFT COLUMN: CANVASES
        left_col = tk.Frame(main_frame, bg="#121212")
        left_col.pack(side=tk.LEFT, fill=tk.BOTH, expand=True, padx=5)

        # 1. Continuous Orbital Space Canvas
        orb_lbl = tk.Label(left_col, text="Orbital Continuous Space (Geometry & Physics Cores)",
                           font=("Consolas", 10, "bold"), fg="#BB86FC", bg="#121212")
        orb_lbl.pack(anchor=tk.W)

        self.orb_canvas = tk.Canvas(left_col, width=440, height=440, bg="#050508", highlightthickness=1, highlightbackground="#333333")
        self.orb_canvas.pack(pady=5)

        # 2. VRAM 16x16 Grid Canvas
        vram_lbl = tk.Label(left_col, text="Hardware VRAM Framebuffer ($C000) (Graphics Core)",
                            font=("Consolas", 10, "bold"), fg="#03DAC6", bg="#121212")
        vram_lbl.pack(anchor=tk.W, pady=(5, 0))

        self.vram_canvas = tk.Canvas(left_col, width=240, height=180, bg="#050505", highlightthickness=1, highlightbackground="#333333")
        self.vram_canvas.pack(anchor=tk.W, pady=5)

        # RIGHT COLUMN: SYSTEM DASHBOARD & LOGS
        right_col = tk.Frame(main_frame, bg="#1E1E1E", width=440, highlightthickness=1, highlightbackground="#333333")
        right_col.pack(side=tk.RIGHT, fill=tk.BOTH, expand=True, padx=5)

        dash_lbl = tk.Label(right_col, text="SYSTEM STATE & DIRECTIVE LOG",
                            font=("Consolas", 11, "bold"), fg="#FFB74D", bg="#1E1E1E")
        dash_lbl.pack(anchor=tk.W, padx=10, pady=5)

        # Mode Selection Buttons
        mode_frame = tk.Frame(right_col, bg="#1E1E1E")
        mode_frame.pack(fill=tk.X, padx=10, pady=5)

        bound_btn = tk.Button(mode_frame, text="🌌 Bound System", font=("Consolas", 9, "bold"),
                              bg="#7C4DFF", fg="#FFFFFF", command=self.load_bound_system)
        bound_btn.pack(side=tk.LEFT, padx=3)

        cluster_btn = tk.Button(mode_frame, text="💥 Cluster Collapse", font=("Consolas", 9, "bold"),
                                bg="#FF5722", fg="#FFFFFF", command=self.load_cluster_system)
        cluster_btn.pack(side=tk.LEFT, padx=3)

        # Play / Step / Reset Buttons
        btn_frame = tk.Frame(right_col, bg="#1E1E1E")
        btn_frame.pack(fill=tk.X, padx=10, pady=5)

        self.play_btn = tk.Button(btn_frame, text="▶ Play", font=("Consolas", 10, "bold"),
                                  bg="#00C853", fg="#FFFFFF", width=8, command=self.toggle_play)
        self.play_btn.pack(side=tk.LEFT, padx=3)

        step_btn = tk.Button(btn_frame, text="⏭ Step", font=("Consolas", 10, "bold"),
                             bg="#29B6F6", fg="#FFFFFF", width=8, command=self.step_one_frame)
        step_btn.pack(side=tk.LEFT, padx=3)

        reset_btn = tk.Button(btn_frame, text="🔄 Reset", font=("Consolas", 10, "bold"),
                              bg="#E53935", fg="#FFFFFF", width=8, command=self.reset_simulation)
        reset_btn.pack(side=tk.LEFT, padx=3)

        # Speed Slider
        speed_frame = tk.Frame(right_col, bg="#1E1E1E")
        speed_frame.pack(fill=tk.X, padx=10, pady=5)
        tk.Label(speed_frame, text="Delay (ms):", font=("Consolas", 9), fg="#CCCCCC", bg="#1E1E1E").pack(side=tk.LEFT)
        self.speed_scale = tk.Scale(speed_frame, from_=20, to=400, orient=tk.HORIZONTAL,
                                    bg="#1E1E1E", fg="#FFFFFF", highlightthickness=0, command=self.on_speed_change)
        self.speed_scale.set(80)
        self.speed_scale.pack(side=tk.LEFT, fill=tk.X, expand=True, padx=5)

        # Status Info Panel
        self.status_lbl = tk.Label(right_col, text=f"Mode: {self.mode_name} | Frame: 0",
                                   font=("Consolas", 9), fg="#81D4FA", bg="#1E1E1E", anchor=tk.W)
        self.status_lbl.pack(fill=tk.X, padx=10, pady=5)

        # Log Output Box
        self.log_box = scrolledtext.ScrolledText(right_col, height=20, font=("Consolas", 9),
                                                 bg="#000000", fg="#00FF66", insertbackground="white")
        self.log_box.pack(fill=tk.BOTH, expand=True, padx=10, pady=10)

        self.log("==========================================================")
        self.log(f"[System] Initialized Bound System (Central Sun M=50.0).")
        self.log("[Physics Core] 7 planets set in circular Keplerian orbits v=sqrt(GM/r).")
        self.log("==========================================================")

    def log(self, msg):
        self.log_box.insert(tk.END, msg + "\n")
        self.log_box.see(tk.END)

    def load_bound_system(self):
        self.is_running = False
        self.play_btn.config(text="▶ Play", bg="#00C853")
        lib.free_scenario1_soc(self.soc_ptr)
        self.soc_ptr = lib.create_bound_system_soc()
        self.mode_name = "Bound Keplerian System"
        self.frame_count = 0
        self.log("\n[System] Loaded Bound Keplerian Solar System (Massive Central Sun).")
        self.update_displays()

    def load_cluster_system(self):
        self.is_running = False
        self.play_btn.config(text="▶ Play", bg="#00C853")
        lib.free_scenario1_soc(self.soc_ptr)
        self.soc_ptr = lib.create_scenario1_soc()
        self.mode_name = "Collapsing Cluster"
        self.frame_count = 0
        self.log("\n[System] Loaded Collapsing Star Cluster Mode.")
        self.update_displays()

    def toggle_play(self):
        self.is_running = not self.is_running
        if self.is_running:
            self.play_btn.config(text="⏸ Pause", bg="#FF9800")
            self.run_loop()
        else:
            self.play_btn.config(text="▶ Play", bg="#00C853")

    def on_speed_change(self, val):
        self.delay_ms = int(val)

    def reset_simulation(self):
        if "Bound" in self.mode_name:
            self.load_bound_system()
        else:
            self.load_cluster_system()

    def step_one_frame(self):
        self.frame_count += 1
        lib.step_simulation_frame(self.soc_ptr)

        self.log(f"\n--- FRAME {self.frame_count} ---")
        self.log("[Architect] Directives: OP_OCTREE -> OP_GRAVITY -> OP_RASTER")
        self.update_displays()

    def run_loop(self):
        if self.is_running:
            self.step_one_frame()
            self.after(self.delay_ms, self.run_loop)

    def update_displays(self):
        # 1. Render Orbital Canvas
        self.orb_canvas.delete("all")

        # Draw Keplerian orbit rings for bound system
        if "Bound" in self.mode_name:
            for i in range(1, 8):
                r = (2.0 + i * 1.1) * 22.0
                cx, cy = 220, 220
                self.orb_canvas.create_oval(cx - r, cy - r, cx + r, cy + r, outline="#1E2A38", dash=(2, 4))

        # Grid lines
        for i in range(0, 440, 44):
            self.orb_canvas.create_line(i, 0, i, 440, fill="#12161F")
            self.orb_canvas.create_line(0, i, 440, i, fill="#12161F")

        stars_ptr = lib.get_star_particles(self.soc_ptr)

        # Center of Mass crosshair
        total_m = 0
        cm_x, cm_y = 0, 0
        for i in range(8):
            st = stars_ptr[i]
            total_m += st.mass
            cm_x += st.x * st.mass
            cm_y += st.y * st.mass
        if total_m > 0:
            cm_x /= total_m
            cm_y /= total_m
            cx = (cm_x + 10.0) * 22.0
            cy = (cm_y + 10.0) * 22.0
            self.orb_canvas.create_line(cx - 8, cy, cx + 8, cy, fill="#FFD54F", width=2)
            self.orb_canvas.create_line(cx, cy - 8, cx, cy + 8, fill="#FFD54F", width=2)

        # Draw Stars / Planets
        for i in range(8):
            st = stars_ptr[i]
            px = (st.x + 10.0) * 22.0
            py = (st.y + 10.0) * 22.0
            rad = 7 + int(st.mass * 1.5)

            color = STAR_COLORS[i % len(STAR_COLORS)]
            spin_str = lib.get_spin_name(st.spin_state).decode('utf-8')

            # Draw Sun / Planet
            if i == 0 and "Bound" in self.mode_name:
                self.orb_canvas.create_oval(px - 14, py - 14, px + 14, py + 14,
                                            fill="#FFD700", outline="#FFEE58", width=2)
                self.orb_canvas.create_text(px, py, text="SUN", fill="#000000", font=("Consolas", 8, "bold"))
            else:
                self.orb_canvas.create_oval(px - rad, py - rad, px + rad, py + rad,
                                            fill=color, outline="#FFFFFF", width=1.5)
                # Velocity vector line
                self.orb_canvas.create_line(px, py, px + st.vx * 10, py + st.vy * 10,
                                            fill="#00E676", arrow=tk.LAST)
                self.orb_canvas.create_text(px, py - rad - 8, text=f"P{i}[{spin_str}]",
                                            fill="#FFFFFF", font=("Consolas", 8, "bold"))

        # 2. Render VRAM 16x16 Grid
        self.vram_canvas.delete("all")
        vram_ptr = lib.get_vram_buffer(self.soc_ptr)

        cell_w = 14
        cell_h = 10
        for y in range(16):
            for x in range(16):
                val = vram_ptr[y * 16 + x]
                rx = 10 + x * cell_w
                ry = 10 + y * cell_h

                if val > 0:
                    star_idx = val - 1
                    col = STAR_COLORS[star_idx % len(STAR_COLORS)]
                    self.vram_canvas.create_rectangle(rx, ry, rx + cell_w - 1, ry + cell_h - 1,
                                                      fill=col, outline="#FFFFFF")
                else:
                    self.vram_canvas.create_rectangle(rx, ry, rx + cell_w - 1, ry + cell_h - 1,
                                                      fill="#111111", outline="#222222")

        self.status_lbl.config(text=f"Mode: {self.mode_name} | Frame: {self.frame_count} | Status: RUNNING")

    def destroy(self):
        lib.free_scenario1_soc(self.soc_ptr)
        super().destroy()

if __name__ == "__main__":
    app = SoCVisualizerApp()
    app.mainloop()
