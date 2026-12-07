#!/usr/bin/env python3
"""
Tripod Force Control GUI for Teensy 4.1 Motor Controller
Supports both closed-loop (force-based) and open-loop (PWM) control modes
"""

import socket
import threading
import time
from dataclasses import dataclass, field
from collections import deque
import tkinter as tk
from tkinter import messagebox, ttk
import math

# Configuration
DEFAULT_HOST = "192.168.1.70"
DEFAULT_PORT = 5000
HEARTBEAT_INTERVAL_S = 0.5
HEARTBEAT_TIMEOUT_S = 2.0

# Tripod configuration
ACTUATORS = {
    "A1": {"tripod": "A", "leg": 1, "angle": 0},
    "A2": {"tripod": "A", "leg": 2, "angle": 120},
    "A3": {"tripod": "A", "leg": 3, "angle": 240},
    "B1": {"tripod": "B", "leg": 1, "angle": 0},
    "B2": {"tripod": "B", "leg": 2, "angle": 120},
    "B3": {"tripod": "B", "leg": 3, "angle": 240},
}

# Control limits
MAX_FORCE_LBS = 110.0  # 50 kg load cell
TARGET_FORCE_LBS = 10.0
FORCE_TOLERANCE_LBS = 0.5
PWM_MIN = 0
PWM_MAX = 255

# UI Constants
HISTORY_LENGTH = 100
DIAGRAM_SIZE = 220  # Reduced from 300
COLOR_GREEN = "#2ecc71"
COLOR_BLUE = "#3498db"
COLOR_AMBER = "#f39c12"
COLOR_RED = "#e74c3c"
COLOR_GREY = "#95a5a6"
COLOR_DARK_BG = "#2c3e50"
COLOR_LIGHT_BG = "#ecf0f1"


@dataclass
class ActuatorState:
    """Real-time state of a single actuator"""
    name: str
    current_force_lbs: float = 0.0
    target_force_lbs: float = 0.0
    state: str = "STOP"
    pwm_duty: int = 0
    force_history: deque = field(default_factory=lambda: deque(maxlen=HISTORY_LENGTH))
    last_update: float = 0.0
    
    def update_force(self, force_lbs: float):
        self.current_force_lbs = force_lbs
        self.force_history.append(force_lbs)
        self.last_update = time.time()


class TripodDiagram(tk.Canvas):
    """Visual representation of the tripod system"""
    
    def __init__(self, parent, states: dict, **kwargs):
        super().__init__(parent, **kwargs)
        self.states = states
        self.config(bg=COLOR_DARK_BG, highlightthickness=0)
        self.bind("<Configure>", self._on_resize)
        
    def _on_resize(self, event=None):
        self.draw_diagram()
    
    def draw_diagram(self):
        """Draw tripod configuration with force indicators"""
        self.delete("all")
        w, h = self.winfo_width(), self.winfo_height()
        if w <= 1 or h <= 1:
            return
        
        center_x = w / 2
        center_y = h / 2
        radius = min(w, h) * 0.35
        
        # Draw tripod A (top)
        self._draw_tripod(center_x, center_y - 150, radius, "A", 0)
        # Draw tripod B (bottom)
        self._draw_tripod(center_x, center_y + 150, radius, "B", 1)
    
    def _draw_tripod(self, cx, cy, radius, tripod_name, tripod_idx):
        """Draw a single tripod with 3 actuators"""
        for i in range(3):
            leg_num = i + 1
            angle_deg = i * 120  # 120° apart
            angle_rad = math.radians(angle_deg - 90)
            
            # Actuator position on circle
            x = cx + radius * math.cos(angle_rad)
            y = cy + radius * math.sin(angle_rad)
            
            actuator_name = f"{tripod_name}{leg_num}"
            state = self.states.get(actuator_name)
            
            if not state:
                continue
            
            # Color based on force
            force_ratio = state.current_force_lbs / MAX_FORCE_LBS
            if force_ratio > 0.95:  # Over-force
                color = COLOR_RED
            elif force_ratio > 0.8:  # High force
                color = COLOR_AMBER
            elif force_ratio > 0.1:  # Normal operation
                color = COLOR_GREEN
            else:  # No load
                color = COLOR_GREY
            
            # Draw actuator circle
            radius_circle = 20
            self.create_oval(x - radius_circle, y - radius_circle,
                           x + radius_circle, y + radius_circle,
                           fill=color, outline="white", width=2)
            
            # Draw actuator label
            self.create_text(x, y, text=actuator_name, font=("Arial", 10, "bold"),
                           fill="white", justify="center")
            
            # Draw state text below
            self.create_text(x, y + 35, text=f"{state.state}\n{state.current_force_lbs:.1f}lbs",
                           font=("Arial", 8), fill=COLOR_LIGHT_BG, justify="center")
        
        # Tripod label
        label_y = cy - radius - 50
        self.create_text(cx, label_y, text=f"Tripod {tripod_name}",
                        font=("Arial", 12, "bold"), fill=COLOR_LIGHT_BG)


class ControlMode:
    """Base class for control modes"""
    CLOSED_LOOP = "FORCE"
    OPEN_LOOP = "PWM"


class ActuatorControlPanel(ttk.Frame):
    """Control panel for a single actuator"""
    
    def __init__(self, parent, name: str, state: ActuatorState, 
                 send_command_callback, **kwargs):
        super().__init__(parent, **kwargs)
        self.name = name
        self.state = state
        self.send_command = send_command_callback
        self.control_mode = tk.StringVar(value=ControlMode.CLOSED_LOOP)
        
        # Title
        title = ttk.Label(self, text=name, font=("Arial", 10, "bold"))
        title.pack(fill="x", padx=3, pady=(2, 2))
        
        # Mode selector
        mode_frame = ttk.LabelFrame(self, text="Control Mode", padding=3)
        mode_frame.pack(fill="x", padx=3, pady=2)
        
        ttk.Radiobutton(mode_frame, text="Closed-Loop (Force)",
                       variable=self.control_mode,
                       value=ControlMode.CLOSED_LOOP,
                       command=self._on_mode_change).pack(anchor="w", pady=1)
        ttk.Radiobutton(mode_frame, text="Open-Loop (PWM)",
                       variable=self.control_mode,
                       value=ControlMode.OPEN_LOOP,
                       command=self._on_mode_change).pack(anchor="w", pady=1)
        
        # Force control section
        self.force_frame = ttk.LabelFrame(self, text="Force Control", padding=5)
        self.force_frame.pack(fill="x", padx=3, pady=2)
        
        # Current force display
        force_disp_frame = ttk.Frame(self.force_frame)
        force_disp_frame.pack(fill="x", pady=2)
        ttk.Label(force_disp_frame, text="Current:", font=("Arial", 8)).pack(side="left")
        self.force_display = ttk.Label(force_disp_frame, text="0.0 lbs",
                                      font=("Arial", 9, "bold"), foreground=COLOR_GREEN)
        self.force_display.pack(side="left", padx=5)
        
        # Target force slider
        slider_frame = ttk.Frame(self.force_frame)
        slider_frame.pack(fill="x", pady=2)
        ttk.Label(slider_frame, text="Target (lbs):", font=("Arial", 8)).pack(side="left")
        
        self.force_slider = ttk.Scale(slider_frame, from_=0, to=MAX_FORCE_LBS,
                                      orient="horizontal", command=self._on_force_change)
        self.force_slider.pack(side="left", fill="x", expand=True, padx=5)
        
        self.force_value_label = ttk.Label(slider_frame, text="0.0 lbs", width=8, font=("Arial", 8))
        self.force_value_label.pack(side="left")
        
        # Send force button
        self.force_button = ttk.Button(self.force_frame, text="Set Force",
                                      command=self._send_force_command)
        self.force_button.pack(fill="x", pady=1)
        
        # Retract button
        self.retract_button = ttk.Button(self.force_frame, text="Retract",
                                        command=self._send_retract_command)
        self.retract_button.pack(fill="x", pady=1)
        
        # PWM control section (compact)
        self.pwm_frame = ttk.LabelFrame(self, text="PWM Control", padding=3)
        # Initially hidden
        
        # PWM direction and slider on same line
        pwm_line1 = ttk.Frame(self.pwm_frame)
        pwm_line1.pack(fill="x", pady=0)
        
        ttk.Label(pwm_line1, text="Dir:", font=("Arial", 7)).pack(side="left")
        self.pwm_direction = tk.StringVar(value="EXTEND")
        ttk.Radiobutton(pwm_line1, text="Ext", variable=self.pwm_direction, 
                       value="EXTEND").pack(side="left", padx=2)
        ttk.Radiobutton(pwm_line1, text="Ret", variable=self.pwm_direction, 
                       value="RETRACT").pack(side="left", padx=2)
        
        # PWM slider on second line
        pwm_slider_frame = ttk.Frame(self.pwm_frame)
        pwm_slider_frame.pack(fill="x", pady=0)
        ttk.Label(pwm_slider_frame, text="PWM:", font=("Arial", 7)).pack(side="left")
        
        self.pwm_slider = ttk.Scale(pwm_slider_frame, from_=0, to=100,
                                    orient="horizontal", command=self._on_pwm_change)
        self.pwm_slider.pack(side="left", fill="x", expand=True, padx=2)
        
        self.pwm_value_label = ttk.Label(pwm_slider_frame, text="0%", width=3, font=("Arial", 7))
        self.pwm_value_label.pack(side="left", padx=1)
        
        # Start and Hold buttons on same line
        pwm_buttons = ttk.Frame(self.pwm_frame)
        pwm_buttons.pack(fill="x", pady=0)
        self.pwm_button = ttk.Button(pwm_buttons, text="Start",
                                    command=self._send_pwm_command)
        self.pwm_button.pack(side="left", fill="x", expand=True, padx=(0, 1))
        
        self.hold_button = ttk.Button(pwm_buttons, text="Hold",
                                     command=self._send_hold_command)
        self.hold_button.pack(side="left", fill="x", expand=True)
        
        # Stop button (common to both modes)
        self.stop_button = ttk.Button(self, text="STOP", command=self._send_stop_command)
        self.stop_button.pack(fill="x", padx=3, pady=0)
        
        # State display
        self.state_label = ttk.Label(self, text="State: STOP",
                                    font=("Arial", 7), foreground=COLOR_GREY)
        self.state_label.pack(fill="x", padx=3, pady=0)
        
        self._on_mode_change()
    
    def _on_mode_change(self):
        """Switch between control modes"""
        if self.control_mode.get() == ControlMode.CLOSED_LOOP:
            self.force_frame.pack(fill="x", padx=3, pady=1)
            self.pwm_frame.pack_forget()
        else:
            self.force_frame.pack_forget()
            self.pwm_frame.pack(fill="x", padx=3, pady=1)
    
    def _on_force_change(self, value):
        """Update force value label"""
        force = float(value)
        self.force_value_label.config(text=f"{force:.1f} lbs")
    
    def _on_pwm_change(self, value):
        """Update PWM value label"""
        pwm_percent = float(value)
        self.pwm_value_label.config(text=f"{pwm_percent:.0f}%")
    
    def _send_force_command(self):
        """Send force command to firmware"""
        force = float(self.force_slider.get())
        cmd = f"F {self.name} {force:.1f}"
        self.send_command(cmd)
    
    def _send_retract_command(self):
        """Send retract command"""
        cmd = f"R {self.name}"
        self.send_command(cmd)
    
    def _send_pwm_command(self):
        """Send PWM command to firmware"""
        pwm_percent = float(self.pwm_slider.get())
        pwm_duty = int(pwm_percent * 255 / 100)
        direction = self.pwm_direction.get()
        
        if direction == "EXTEND":
            cmd = f"PWM_EXT {self.name} {pwm_duty}"
        else:
            cmd = f"PWM_RET {self.name} {pwm_duty}"
        
        self.send_command(cmd)
    
    def _send_hold_command(self):
        """Send hold command to maintain current position"""
        # HOLD command sets both INA and INB high with hold PWM for brake force
        cmd = f"HOLD {self.name}"
        self.send_command(cmd)
    
    def _send_stop_command(self):
        """Send stop command"""
        self.send_command("S")
    
    def update_display(self, state: ActuatorState):
        """Update display with latest state"""
        self.state = state
        
        # Update force display with color coding
        force = state.current_force_lbs
        if force > MAX_FORCE_LBS * 0.95:
            color = COLOR_RED
        elif force > MAX_FORCE_LBS * 0.8:
            color = COLOR_AMBER
        elif force > 0.5:
            color = COLOR_GREEN
        else:
            color = COLOR_GREY
        
        self.force_display.config(text=f"{force:.1f} lbs", foreground=color)
        self.state_label.config(text=f"State: {state.state}")


class TripodForceControlGUI:
    """Main GUI application"""
    
    def __init__(self, root: tk.Tk):
        self.root = root
        self.root.title("Tripod Force Controller")
        self.root.geometry("1200x900")
        self.root.minsize(1000, 700)
        
        # Network
        self.socket: socket.socket | None = None
        self.read_thread: threading.Thread | None = None
        self.stop_event = threading.Event()
        self.send_lock = threading.Lock()
        self.last_rx_time = 0.0
        self.heartbeat_job: str | None = None
        
        # State
        self.states = {name: ActuatorState(name) for name in ACTUATORS.keys()}
        self.connected = False
        
        # Build UI
        self._build_ui()
        self._setup_network()
    
    def _build_ui(self):
        """Build the user interface"""
        # Menu bar
        menubar = tk.Menu(self.root)
        self.root.config(menu=menubar)
        
        file_menu = tk.Menu(menubar, tearoff=0)
        menubar.add_cascade(label="File", menu=file_menu)
        file_menu.add_command(label="Connect", command=self._connect)
        file_menu.add_command(label="Disconnect", command=self._disconnect)
        file_menu.add_separator()
        file_menu.add_command(label="Exit", command=self.root.quit)
        
        help_menu = tk.Menu(menubar, tearoff=0)
        menubar.add_cascade(label="Help", menu=help_menu)
        help_menu.add_command(label="About", command=self._show_about)
        
        # Top control bar
        top_frame = ttk.Frame(self.root)
        top_frame.pack(fill="x", padx=5, pady=3)
        
        ttk.Label(top_frame, text="Server:").pack(side="left")
        self.host_entry = ttk.Entry(top_frame, width=15)
        self.host_entry.insert(0, DEFAULT_HOST)
        self.host_entry.pack(side="left", padx=3)
        
        ttk.Label(top_frame, text="Port:").pack(side="left")
        self.port_entry = ttk.Entry(top_frame, width=6)
        self.port_entry.insert(0, str(DEFAULT_PORT))
        self.port_entry.pack(side="left", padx=3)
        
        self.connect_button = ttk.Button(top_frame, text="Connect", command=self._connect)
        self.connect_button.pack(side="left", padx=3)
        
        self.status_label = ttk.Label(top_frame, text="Disconnected",
                                     font=("Arial", 9, "bold"), foreground=COLOR_RED)
        self.status_label.pack(side="left", padx=10)
        
        # Main content
        main_frame = ttk.Frame(self.root)
        main_frame.pack(fill="both", expand=True, padx=5, pady=3)
        
        # Left: Tripod diagram
        left_frame = ttk.LabelFrame(main_frame, text="System Overview", padding=5)
        left_frame.pack(side="left", fill="both", expand=False, padx=(0, 5))
        
        self.diagram = TripodDiagram(left_frame, self.states,
                                     width=DIAGRAM_SIZE, height=DIAGRAM_SIZE * 1.5)
        self.diagram.pack(fill="both", expand=True)
        
        # Right: Control panels
        right_frame = ttk.Frame(main_frame)
        right_frame.pack(side="right", fill="both", expand=True)
        
        # Quick controls
        quick_frame = ttk.LabelFrame(right_frame, text="Quick Controls", padding=5)
        quick_frame.pack(fill="x", pady=(0, 3))
        
        # Big red STOP ALL button
        self.stop_all_button = tk.Button(quick_frame, text="STOP ALL", 
                                        command=self._stop_all,
                                        bg=COLOR_RED, fg="white",
                                        font=("Arial", 12, "bold"),
                                        padx=15, pady=10, relief="raised", bd=2)
        self.stop_all_button.pack(fill="x", pady=2)
        
        # Tripod A controls
        tripod_a_frame = ttk.LabelFrame(right_frame, text="Tripod A", padding=5)
        tripod_a_frame.pack(fill="x", pady=(0, 3))
        
        tripod_a_motors = ttk.Frame(tripod_a_frame)
        tripod_a_motors.pack(fill="x")
        
        self.actuator_panels = {}
        for name in ["A1", "A2", "A3"]:
            frame = ttk.Frame(tripod_a_motors)
            frame.pack(side="left", fill="both", expand=True, padx=(0, 2))
            
            panel = ActuatorControlPanel(frame, name, self.states[name],
                                        self._send_command)
            panel.pack(fill="both", expand=True)
            self.actuator_panels[name] = panel
        
        # Tripod B controls
        tripod_b_frame = ttk.LabelFrame(right_frame, text="Tripod B", padding=5)
        tripod_b_frame.pack(fill="x")
        
        tripod_b_motors = ttk.Frame(tripod_b_frame)
        tripod_b_motors.pack(fill="x")
        
        for name in ["B1", "B2", "B3"]:
            frame = ttk.Frame(tripod_b_motors)
            frame.pack(side="left", fill="both", expand=True, padx=(0, 2))
            
            panel = ActuatorControlPanel(frame, name, self.states[name],
                                        self._send_command)
            panel.pack(fill="both", expand=True)
            self.actuator_panels[name] = panel
        
        # Update loop
        self._update_ui()
    
    def _setup_network(self):
        """Setup network connection"""
        pass
    
    def _connect(self):
        """Connect to Teensy"""
        try:
            host = self.host_entry.get()
            port = int(self.port_entry.get())
            
            self._log_status(f"Connecting to {host}:{port}...")
            
            self.socket = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
            self.socket.settimeout(5.0)
            
            self.socket.connect((host, port))
            self._log_status(f"✓ Connected to {host}:{port}")
            
            self.connected = True
            self.status_label.config(text="Connected", foreground=COLOR_GREEN)
            self.connect_button.config(text="Disconnect", command=self._disconnect)
            
            # Start read thread
            self.stop_event.clear()
            self.read_thread = threading.Thread(target=self._read_loop, daemon=True)
            self.read_thread.start()
            
            self.last_rx_time = time.time()
            
            # Request telemetry and enable debug
            self._log_status("Requesting telemetry (100ms)...")
            self._send_command("T 100")
            self._log_status("Enabling debug output...")
            self._send_command("DEBUG")
            
            self._heartbeat()
            
            messagebox.showinfo("Connected", f"Connected to {host}:{port}")
        
        except Exception as e:
            self._log_status(f"✗ Connection failed: {e}")
            self.socket = None
            self.connected = False
            messagebox.showerror("Connection Error", f"{type(e).__name__}: {e}")
    
    def _disconnect(self):
        """Disconnect from Teensy"""
        self.connected = False
        self.stop_event.set()
        
        # Give the read thread a moment to exit
        time.sleep(0.1)
        
        if self.socket:
            try:
                self.socket.close()
            except Exception as e:
                print(f"Error closing socket: {e}")
            self.socket = None
        
        self.status_label.config(text="Disconnected", foreground=COLOR_RED)
        self.connect_button.config(text="Connect", command=self._connect)
        
        if self.heartbeat_job:
            self.root.after_cancel(self.heartbeat_job)
            self.heartbeat_job = None
    
    def _read_loop(self):
        """Background thread: read from socket"""
        try:
            self.socket.settimeout(10.0)
            self._log_status("Read thread started, waiting for data...")
            
            while not self.stop_event.is_set() and self.socket:
                try:
                    data = self.socket.recv(1024)
                    if not data:
                        self._log_status("Server closed connection")
                        self.connected = False
                        break
                    self.last_rx_time = time.time()
                    decoded = data.decode('utf-8', errors='ignore')
                    self._log_status(f"RX: {decoded.strip()[:60]}")
                    self._parse_response(decoded)
                except socket.timeout:
                    pass
                except (socket.error, OSError) as e:
                    if self.connected:
                        self._log_status(f"Socket error: {e}")
                        self.connected = False
                    break
        except Exception as e:
            self._log_status(f"Read loop error: {e}")
        finally:
            self._log_status("Read thread stopped")
            self.connected = False
    
    def _parse_response(self, response: str):
        """Parse responses from firmware"""
        lines = response.strip().split('\n')
        for line in lines:
            line = line.strip()
            if not line:
                continue
            
            # Parse telemetry lines
            # FORCE: "FORCE,actuator=A1,force_n=0.00,target_n=0.00,state=EXTENDING"
            # STATUS: "STATUS,actuator=A1,state=EXTENDING,force_n=0.00,target_n=0.00,pwm=..."
            # DBG: "DBG,tag,actuator=A1,state=EXTENDING,..."
            
            if line.startswith("FORCE,") or line.startswith("STATUS,") or line.startswith("DBG,"):
                try:
                    parts = line.split(',')
                    msg_type = parts[0]
                    
                    # Extract key-value pairs
                    data = {}
                    for part in parts[1:]:
                        if '=' in part:
                            key, val = part.split('=', 1)
                            data[key] = val
                    
                    # Get actuator name and state
                    name = data.get('actuator', '')
                    state = data.get('state', 'STOP')
                    force_n = float(data.get('force_n', '0.0')) if data.get('force_n') else 0.0
                    target_n = float(data.get('target_n', '0.0')) if data.get('target_n') else 0.0
                    
                    if name and name in self.states:
                        self.states[name].update_force(force_n)
                        self.states[name].target_force_n = target_n
                        self.states[name].state = state
                except (ValueError, IndexError):
                    pass  # Ignore malformed lines

    
    def _log_status(self, message: str):
        """Log a status message (removed status panel, just print to console)"""
        print(f"{time.strftime('%H:%M:%S')} | {message}")

    def _send_command(self, cmd: str):
        """Send command to Teensy"""
        if not self.connected or not self.socket:
            self._log_status(f"✗ Not connected - cannot send: {cmd}")
            return
        
        try:
            with self.send_lock:
                if self.socket:
                    self._log_status(f"TX: {cmd}")
                    self.socket.send((cmd + "\n").encode())
        except (socket.error, OSError, BrokenPipeError) as e:
            self._log_status(f"✗ Send failed: {e}")
            self.connected = False
        except Exception as e:
            self._log_status(f"✗ Error: {e}")
    
    def _stop_all(self):
        """Stop all motors"""
        self._send_command("S")
    
    def _heartbeat(self):
        """Send periodic heartbeat"""
        if self.connected:
            self._send_command("STATUS")
        
        if self.connected:
            self.heartbeat_job = self.root.after(int(HEARTBEAT_INTERVAL_S * 1000), self._heartbeat)
    
    def _update_ui(self):
        """Update UI with latest state"""
        if self.connected:
            # Update diagram
            self.diagram.draw_diagram()
            
            # Update panels
            for name, panel in self.actuator_panels.items():
                panel.update_display(self.states[name])
        
        self.root.after(100, self._update_ui)
    
    def _show_about(self):
        """Show about dialog"""
        messagebox.showinfo("About",
            "Tripod Force Controller v1.0\n"
            "Controls 2 tripods with 3 linear actuators each\n"
            "Supports force-based and PWM open-loop control")


if __name__ == "__main__":
    root = tk.Tk()
    app = TripodForceControlGUI(root)
    root.mainloop()
