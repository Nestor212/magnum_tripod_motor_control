# Tripod Force Controller GUI

A modern, visually intuitive control interface for the Teensy 4.1-based tripod force control system.

## Features

### 🎮 Dual Control Modes

**Closed-Loop (Force-Based)**
- Set target force in Newtons
- Firmware automatically controls motor until target force is reached
- Real-time force feedback display with color-coded warnings
- Ideal for final assembly and operation

**Open-Loop (PWM)**
- Direct motor control via PWM duty cycle (0-255)
- Choose extend or retract direction
- Perfect for testing and troubleshooting without load cells
- Full manual control

### 🔍 Real-Time Monitoring

- **Visual Tripod Diagram**: Shows all 6 actuators (A1-A3, B1-B3) arranged 120° apart in 2 tripods
- **Force Indicators**: Color-coded display
  - 🟢 Green: Normal operation (< 80% max force)
  - 🟠 Amber: High force (80-95% max force)
  - 🔴 Red: Over-force condition (> 95% max force)
  - ⚪ Grey: No load
- **State Display**: Shows current motor state (EXTENDING, RETRACTING, HOLDING, STOP)

### ⚡ Quick Actions

- **Stop All**: Emergency stop for all motors
- **Retract All**: Safely retract all actuators to zero force
- **Per-Actuator Controls**: Individual tabs for each of 6 actuators

## Installation

```bash
# No additional dependencies beyond Python 3.7+
python3 tripod_force_controller_gui.py
```

The GUI uses only standard library (`tkinter`, `socket`, `threading`).

## Usage

### Connecting

1. Enter the Teensy's IP address (default: `192.168.1.100`)
2. Enter the UDP port (default: `4444`)
3. Click **Connect**

### Force-Based Control (Closed-Loop)

1. Select **"Closed-Loop (Force)"** mode
2. Use the slider to set target force (0-20 N)
3. Click **"Set Force"** to send command
4. Monitor the force display for convergence
5. Click **"Retract to Zero"** to safely zero the load

### PWM Control (Open-Loop)

1. Select **"Open-Loop (PWM)"** mode
2. Choose direction: **Extend** or **Retract**
3. Set PWM duty cycle (0-100%)
4. Click **"Start Motor"** to begin
5. Click **"STOP"** to stop at any time

### Keyboard Shortcuts (future)

- `S` - Stop all motors
- `R` - Retract all actuators

## Network Protocol

The GUI communicates via UDP with the Teensy:

**Closed-Loop Commands:**
```
F <actuator> <force_n>    # Set target force (e.g., F A1 44.5)
R <actuator>              # Retract to zero (e.g., R B2)
S                         # Stop all motors
```

**Open-Loop Commands:**
```
PWM_EXT <actuator> <pwm>  # Extend at PWM duty (0-255)
PWM_RET <actuator> <pwm>  # Retract at PWM duty (0-255)
S                         # Stop all motors
```

**Status/Info:**
```
?                         # Request status
H                         # Get help from firmware
```

## Safety Features

- **Force Limits**: GUI enforces 0-20N range
- **Visual Warnings**: Color-coded force indicators alert operator
- **Emergency Stop**: "STOP ALL" button stops all motors immediately
- **Timeout Detection**: Auto-disconnects if no response from Teensy for 2 seconds
- **Per-Actuator Control**: Isolate testing to single actuator if needed

## Tripod Configuration

The system manages 2 tripods, each with 3 linear actuators arranged 120° apart:

```
Tripod A:          Tripod B:
    A1 (0°)            B1 (0°)
   /  \                /  \
  A3   A2            B3   B2
(240°)(120°)      (240°)(120°)
```

Each actuator:
- Maximum force: 20 N
- Target force: 44.5 N (10 lbs) for typical operation
- Safety tolerance: ±2 N

## Troubleshooting

**"Cannot connect"**
- Verify Teensy IP address is correct (default: 192.168.1.100)
- Check firewall allows UDP on port 4444
- Verify Teensy is powered and running firmware

**"Force not reaching target"**
- Check physical load cell connection
- Verify motor is mechanically free to move
- Monitor current draw (may indicate stall)
- Try PWM mode to verify motor operation

**"GUI becomes unresponsive"**
- Usually indicates network disconnection
- Wait 2-3 seconds for auto-disconnect
- Or click "Disconnect" then "Connect" to retry

## Performance

- Telemetry update rate: ~50 ms
- Display refresh: 100 ms
- Network timeout: 2 seconds
- History length: 100 samples per actuator

## Future Enhancements

- [ ] Force vs. time graphs
- [ ] Data logging to CSV
- [ ] Preset force profiles
- [ ] Synchronized multi-actuator sequences
- [ ] Hardware alarm sounds
- [ ] Temperature monitoring (if added to firmware)
- [ ] Calibration wizard for load cells
