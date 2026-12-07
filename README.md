# Tripod Force Control Firmware

Teensy 4.1-based motor controller for 2 tripods with 6 linear actuators (3 per tripod, 120° apart), using load cells for force feedback control via TCP network interface.

## System Overview

### Hardware
- **Microcontroller**: Teensy 4.1 (600 MHz ARM, 512 KB RAM, 7.75 MB Flash)
- **Actuators**: 6 independent linear motors (A1-A3, B1-B3)
- **Feedback**: Load cells with ADS124S08 24-bit ADC (up to 12 channels, 2 per actuator)
- **Motion Control**: H-bridge drivers with PWM + direction pins per motor
- **Network**: TCP interface (configurable IP/port)

### Naming Convention
```
Tripod A        Tripod B
   A1              B1
   A2              B2    (120° apart, independent control)
   A3              B3
```

Each actuator extends/retracts independently to reach force targets. No synchronization.

## Quick Start

### Build & Upload
```bash
platformio run                 # Build only
platformio run --target upload # Build + upload to Teensy
platformio device monitor      # Serial debug output
```

### Connect & Send Commands
```bash
# Connect via TCP (Linux/Mac)
nc 192.168.1.70 5000

# Send commands (each ends with newline)
F A1 10.0        # Set A1 target force to 10.0 lbs
R B2             # Retract B2 to zero force
S                # Stop all motors
STATUS           # Request status report
HOLD A1          # Hold A1 position with brake force
PWM_EXT A1 150   # Extend A1 at PWM 150 (open-loop, no force target)
PWM_RET B3 100   # Retract B3 at PWM 100
DEBUG            # Toggle debug telemetry
H                # Print help
```

## Network Configuration

### Default Settings
Edit [`src/network_config.h`](./src/network_config.h):
```cpp
static const IPAddress IP(192, 168, 1, 70);
static const uint16_t TCP_PORT = 5000;
static const IPAddress Gateway(192, 168, 1, 1);
static const IPAddress Subnet(255, 255, 255, 0);
```

### MAC Address Setup
Each Teensy needs a unique MAC address if running multiple units on the same network.

Edit [`src/mac_config.h`](./src/mac_config.h):
```cpp
#define TEENSY_UNIT_ID 0x01  // 0x01 for first unit, 0x02 for second, etc.
// Generates MAC: 02:54:42:4C:00:01 (last octet varies)
```

**Multiple units example:**
```
Unit 1: TEENSY_UNIT_ID = 0x01  → 192.168.1.70 (MAC: 02:54:42:4C:00:01)
Unit 2: TEENSY_UNIT_ID = 0x02  → 192.168.1.71 (MAC: 02:54:42:4C:00:02)
Unit 3: TEENSY_UNIT_ID = 0x03  → 192.168.1.72 (MAC: 02:54:42:4C:00:03)
```

## Command Reference

### Force Control (Closed-Loop)
Commands extend/retract until target force is reached, then hold with brake force.

| Command | Example | Description |
|---------|---------|-------------|
| `F <actuator> <force_lbs>` | `F A1 10.0` | Set A1 to 10.0 lbs (extends until reached, then holds) |
| `R <actuator>` | `R B2` | Retract B2 to zero force (retracts until at rest) |
| `HOLD <actuator>` | `HOLD A1` | Hold A1 position with brake force (both H-bridge pins HIGH) |

### Open-Loop PWM (Testing Mode)
Commands move at fixed PWM without force feedback.

| Command | Example | Description |
|---------|---------|-------------|
| `PWM_EXT <actuator> <pwm>` | `PWM_EXT A1 150` | Extend A1 at PWM 150 (0-255) until STOP or HOLD |
| `PWM_RET <actuator> <pwm>` | `PWM_RET B3 100` | Retract B3 at PWM 100 (0-255) until STOP or HOLD |

### Status & Diagnostics
| Command | Description |
|---------|-------------|
| `STATUS` | Report all 6 actuators' current force, target force, and state |
| `DEBUG` | Toggle high-frequency diagnostics (100ms interval, only when motor active) |
| `T <ms>` | Set telemetry streaming period (0 to disable) |
| `?` | Same as STATUS |
| `H` | Print command help |

### Control
| Command | Description |
|---------|-------------|
| `S` | Stop all motors immediately |

## Telemetry Output

### Response Format
All responses are CSV key=value pairs, one per line.

```
# Force report (sent when force changes or periodically)
FORCE,actuator=A1,force_lbs=5.2,target_lbs=10.0,state=EXTENDING

# Status response (from STATUS command)
STATUS,actuator=A1,state=STOP,force_lbs=0.00,target_lbs=0.00,pwm=0,sel0=0,motor_id=1

# Diagnostic output (from DEBUG command, only when motor active)
DIAG,heartbeat,actuator=A1,state=EXTENDING,pwm=112,sel0=0,force_lbs=2.50,target_lbs=10.00,cs_raw=1024,cs_v=1.3242,current_a=0.0150,motor_id=1

# Acknowledgments
OK,FORCE_SET,actuator=A1,target_lbs=10.00
OK,RETRACT,actuator=B2
OK,STOP_ALL
OK,HOLD,actuator=A1

# Errors
ERR,Invalid actuator (use A1-A3, B1-B3)
ERR,Actuator not configured: A1
ERR,Force out of range 0-110.0lbs
ERR,PWM duty must be 0-255
```

## C Client Example

Connect to the Teensy and send force control commands:

```c
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

int main() {
    // Create TCP socket
    int sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0) {
        perror("socket");
        return 1;
    }

    // Connect to Teensy
    struct sockaddr_in addr;
    addr.sin_family = AF_INET;
    addr.sin_port = htons(5000);
    inet_pton(AF_INET, "192.168.1.70", &addr.sin_addr);

    if (connect(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
        perror("connect");
        close(sock);
        return 1;
    }

    printf("Connected to Teensy at 192.168.1.70:5000\n");

    // Request status
    const char* cmd_status = "STATUS\n";
    send(sock, cmd_status, strlen(cmd_status), 0);

    // Read response
    char buffer[1024];
    int bytes = recv(sock, buffer, sizeof(buffer) - 1, 0);
    buffer[bytes] = '\0';
    printf("Status:\n%s\n", buffer);

    // Set force on A1 to 10.0 lbs
    const char* cmd_force = "F A1 10.0\n";
    send(sock, cmd_force, strlen(cmd_force), 0);

    // Read confirmation
    bytes = recv(sock, buffer, sizeof(buffer) - 1, 0);
    buffer[bytes] = '\0';
    printf("Response:\n%s\n", buffer);

    // Wait for force to settle
    sleep(5);

    // Check updated status
    send(sock, cmd_status, strlen(cmd_status), 0);
    bytes = recv(sock, buffer, sizeof(buffer) - 1, 0);
    buffer[bytes] = '\0';
    printf("After force command:\n%s\n", buffer);

    // Hold position
    const char* cmd_hold = "HOLD A1\n";
    send(sock, cmd_hold, strlen(cmd_hold), 0);
    bytes = recv(sock, buffer, sizeof(buffer) - 1, 0);
    buffer[bytes] = '\0';
    printf("Hold response:\n%s\n", buffer);

    // Stop all
    const char* cmd_stop = "S\n";
    send(sock, cmd_stop, strlen(cmd_stop), 0);

    close(sock);
    printf("Disconnected.\n");
    return 0;
}
```

Compile and run:
```bash
gcc -o tripod_client tripod_client.c
./tripod_client
```

## Configuration

Edit [`src/config.h`](./src/config.h) to customize behavior:

```cpp
// Force Control (in lbs)
constexpr float TARGET_FORCE_LBS = 10.0f;      // Default target
constexpr float FORCE_TOLERANCE_LBS = 0.5f;    // Acceptable error
constexpr float MAX_FORCE_LBS = 110.0f;        // Emergency stop limit

// Motor PWM (0-255)
constexpr uint8_t EXTEND_PWM = 112;      // Speed when extending
constexpr uint8_t RETRACT_PWM = 112;     // Speed when retracting
constexpr uint8_t HOLD_PWM = 100;        // Brake force maintenance

// Stall Detection (milliseconds)
constexpr uint32_t EXTEND_TIMEOUT_MS = 10000;  // Max time to reach force
constexpr uint32_t RETRACT_TIMEOUT_MS = 5000;  // Max time to retract

// Load Cell (50 kg = 110.23 lbs)
constexpr float LOAD_CELL_RATED_CAPACITY_LBS = 110.23f;
constexpr float LOAD_CELL_MV_TO_LBS_SCALE = 0.00661f;  // Calibration factor

// Telemetry
constexpr uint32_t DEBUG_EVERY_MS = 1000;        // Heartbeat interval
constexpr uint32_t FORCE_REPORT_INTERVAL_MS = 50; // Min time between reports
constexpr bool DEBUG_ENABLED = true;              // Serial debug on/off
```

### Motor Pin Assignment
Edit [`src/config.h`](./src/config.h) - `MOTOR_PINS` array:

```cpp
constexpr MotorPins MOTOR_PINS[MOTOR_COUNT] = {
  {sel0_pin, ina_pin, inb_pin, pwm_pin, current_sense_pin},  // A1
  {sel0_pin, ina_pin, inb_pin, pwm_pin, current_sense_pin},  // A2
  {sel0_pin, ina_pin, inb_pin, pwm_pin, current_sense_pin},  // A3
  {sel0_pin, ina_pin, inb_pin, pwm_pin, current_sense_pin},  // B1
  {sel0_pin, ina_pin, inb_pin, pwm_pin, current_sense_pin},  // B2
  {sel0_pin, ina_pin, inb_pin, pwm_pin, current_sense_pin},  // B3
};
```

Use `PIN_NOT_ASSIGNED` to disable an actuator.

## Motion States

```
           ┌─── Extending ───┐
           │                 ↓
   Idle ←──┤               Holding ──→ Idle
           │                 ↑
           └─── Retracting ──┘

Stop (alias for Idle)
Extending: Motor moving forward (dir=HIGH, PWM=EXTEND_PWM)
Retracting: Motor moving backward (dir=LOW, PWM=RETRACT_PWM)
Holding: Maintaining current force (sel0=LOW, INA=HIGH, INB=HIGH, PWM=HOLD_PWM)
```

## ADC Integration

The ADS124S08 ADC reads load cell voltages. Currently, `updateForceReading()` maintains stale values.

To integrate real ADC data:
1. Configure ADC in `src/ads124s08.cpp` - SPI pins, channels, gain
2. Read all 12 channels in main loop
3. Call `updateForceReading(motor, adc_voltage_to_lbs(raw_value))`
4. Force readings will auto-update and control loop will respond

**Current Status**: ADC driver skeleton exists; populate with actual SPI reads.

## Safety Limits

| Limit | Value | Action |
|-------|-------|--------|
| Max Force | 110.0 lbs | Emergency stop (all motors) |
| Target Range | 0.0 - 110.0 lbs | Commands rejected outside range |
| Extend Timeout | 10 sec | Stall detected, motor stopped |
| Retract Timeout | 5 sec | Stall detected, motor stopped |
| Force Tolerance | ±0.5 lbs | Target considered reached |

## Architecture

### Core Files

| File | Purpose |
|------|---------|
| `main.cpp` | Main loop: network polling, force reading, motor control |
| `motor.h/cpp` | Force tracking, motion control, safety checks |
| `config.h` | All tunable parameters (pins, force limits, timeouts) |
| `commands.h/cpp` | TCP command parsing and dispatch |
| `telemetry.h/cpp` | Status reporting via TCP |
| `network_*.h/cpp` | Ethernet interface (TCP, DHCP/static IP) |
| `ads124s08.h/cpp` | ADC driver skeleton (SPI interface) |
| `motor_pins.h` | Pin definitions |

### Control Loop (main.cpp)
```
1. Poll network for new TCP commands
2. For each motor:
   a. Read ADC → Force in lbs
   b. updateForceReading() 
   c. If force < target: state = Extending
   d. If force > target: state = Retracting (if hasTarget)
   e. applyMotionOutputs() → PWM + direction pins
3. Detect stalls (no force change for timeout)
4. Check safety limits (force > MAX_FORCE_LBS)
5. Send telemetry to TCP clients
6. Loop back (runs ~2000 Hz)
```

## Troubleshooting

### "Cannot connect to Teensy"
1. Check ethernet cable connected to Teensy and network switch
2. Verify IP address in `src/network_config.h` matches your network
3. Test: `ping 192.168.1.70` (or your configured IP)
4. Enable DEBUG in config.h and check Serial output for IP assignment

### "Command accepted but motor won't move"
1. Verify motor pins in `src/config.h` are correct
2. Send `DEBUG` command and check `pwm=0` (pins not configured) or `pwm=NNN` (pins working)
3. Check 3.3V supply to motor driver
4. Verify H-bridge direction pins (INA/INB) work: send PWM_EXT/PWM_RET

### "Force reading is zero or stuck"
1. ADC not yet integrated - force readings currently stale
2. Check ADS124S08 initialization in `src/ads124s08.cpp`
3. Verify load cell excitation voltage (should be 3.3V)
4. Test load cell manually with multimeter (should read mV when force applied)

### "Motors stall immediately"
1. Increase `EXTEND_TIMEOUT_MS` in config.h (default 10000ms)
2. Increase `EXTEND_PWM` to move faster
3. Check target force is achievable (not > load cell capacity)
4. Verify load cell is outputting signal

### "Serial shows garbage"
1. Check baud rate in `main.cpp` - should be 115200
2. Restart serial monitor (USB connection may need reset)
3. Use `platformio device monitor` for consistent interface

## Project Structure

```
magnum_motor_controller_firmware/
├── src/
│   ├── main.cpp              # Main control loop
│   ├── config.h              # Pin definitions, constants
│   ├── mac_config.h          # MAC address per unit
│   ├── network_config.h      # IP, port, subnet
│   ├── motor.h/cpp           # Motor state machine
│   ├── motor_pins.h          # Pin helper functions
│   ├── commands.h/cpp        # TCP command parsing
│   ├── telemetry.h/cpp       # Status reporting
│   ├── network_interface.h/cpp # TCP server
│   ├── ads124s08.h/cpp       # ADC driver (skeleton)
│   ├── current_sense.h/cpp   # Motor current monitoring
│   ├── sequencer.h/cpp       # Sequence management
│   └── settings.h/cpp        # Runtime settings (EEPROM)
├── tools/
│   ├── tripod_force_controller_gui.py  # Python GUI client
├── platformio.ini             # PlatformIO config
└── README.md                  # This file
```

## Next Steps

### For Testing
1. Build & upload firmware to Teensy 4.1
2. Connect TCP client (Python GUI or C program above)
3. Send `STATUS` command to verify all 6 actuators are detected
4. Send `F A1 5.0` to test one motor
5. Send `S` to stop

### For Production
1. Implement actual ADS124S08 ADC reads in `src/ads124s08.cpp`
2. Calibrate load cell voltage-to-force conversion
3. Tune `EXTEND_PWM`, `EXTEND_TIMEOUT_MS` based on real motor behavior
4. Test all 6 actuators simultaneously
5. Set `DEBUG_ENABLED = false` in config.h to reduce Serial output

## Support

**Command Issues?**
- Send `H` command to see help
- Send `DEBUG` to see detailed motor states
- Check Serial output (115200 baud) for error messages

**Hardware Issues?**
- Verify pin assignments in `src/config.h`
- Check Teensy 4.1 pinout matches your board
- Ensure motor drivers have adequate power (5V/GND)
- Verify load cell wiring to ADS124S08 (SPI: CLK, MOSI, MISO, CS)

**Network Issues?**
- Multiple units? Ensure each has unique `TEENSY_UNIT_ID` in mac_config.h
- Ping Teensy IP from your computer
- Check router DHCP pool doesn't overlap with static IP

