# Dual Syringe Pump Controller

A desktop application developed in **C++** using the **Qt6** framework, designed to monitor and control a dual-channel syringe pump system powered by an ESP32 microcontroller via Serial (UART) communication.

---

## 🌟 Key Features

1. **Asynchronous Multi-threaded Architecture:**
   * Separates the primary **GUI Thread** from the background **Serial Worker Thread**. This ensures the interface remains highly responsive at 33 FPS without freezing, even when the serial port experiences latency or sudden disconnection.
2. **Real-time Monitoring:**
   * Dynamic charting displays actual flow rates vs. setpoint flow rates and total infused volumes. Features automatic horizontal scrolling and auto-scaling vertical axes according to real-time measurements.
   * A custom-drawn syringe simulation widget visualizes the plunger progress percentage and dynamically displays a red warning indicator when capacity reaches above 80%.
3. **Flexible Control Modes:**
   * **INDEP (Independent):** Start or stop individual syringe channels with custom flow rates and target volumes.
   * **SIMUL (Simultaneous):** Control both syringe channels concurrently using the same parameters.
   * **SEQ (Sequential):** Sequentially run channel 0 followed by channel 1 with independent flow/volume profiles.
   * **HOME (Homing):** Send homing commands to return the pump mechanisms to their physical limit switches.
4. **On-the-fly Firmware Flashing:**
   * Select build directories and flash compiled binaries directly to the ESP32 through a managed system subprocess (`QProcess`), removing the need for external flashing tools.
5. **Real-time Data Logging:**
   * Automatically records operational parameters (timestamps, actual flow, setpoint, volume, step count, and active PID coefficients) to a `.csv` file for easy download, research, and analysis.

---

## 📁 Source Code Structure

* [main.cpp](file:///d:/QT/Code/Dual_syringe_pump/main.cpp): Entry point of the Qt application.
* [mainwindow.h](file:///d:/QT/Code/Dual_syringe_pump/mainwindow.h) / [mainwindow.cpp](file:///d:/QT/Code/Dual_syringe_pump/mainwindow.cpp): The main controller coordinating GUI widgets, charting, table updates, button events, and CSV logging.
* [serialworker.h](file:///d:/QT/Code/Dual_syringe_pump/serialworker.h) / [serialworker.cpp](file:///d:/QT/Code/Dual_syringe_pump/serialworker.cpp): Manages the asynchronous UART worker running inside a separate `QThread`, parsing raw JSON packets received from the ESP32.
* [syringewidget.h](file:///d:/QT/Code/Dual_syringe_pump/syringewidget.h) / [syringewidget.cpp](file:///d:/QT/Code/Dual_syringe_pump/syringewidget.cpp): A custom-drawn UI component (`QPainter`) rendering syringe capacities and intercepting quick stop commands.
* `flash_esp32.bat`: Helper batch script invoking `esptool` to flash firmware.

---

## 🔌 Communication Protocol (JSON over Serial)

Data packets are exchanged using newline-terminated (`\n`) JSON strings via serial:

### 1. Telemetry (ESP32 to PC)
Sent periodically by the microcontroller to update the GUI:
```json
{
  "ch": 0,
  "vol_infused": 1.2504,
  "vol_target": 10.0,
  "flow_measure": 5.0,
  "flow_setpoint": 5.0,
  "time_run": 15.0,
  "time_total": 120.0,
  "state": 1,
  "steps": 12000,
  "kp": 2.0, "ki": 0.5, "kd": 0.1
}
```

### 2. Commands (PC to ESP32)
* **Independent Run:**
  ```json
  {"cmd": "START", "mode": "INDEP", "ch": 0, "flow": 5.0, "vol": 10.0}
  ```
* **Simultaneous Run:**
  ```json
  {"cmd": "START", "mode": "SIMUL", "flow": 5.0, "vol": 10.0}
  ```
* **Stop Channel:**
  ```json
  {"cmd": "STOP", "ch": 0} // ch = 0 or 1. Omit "ch" to stop all channels.
  ```

---

## 🛠️ Requirements & Development Setup

1. **Software Stack:**
   * **Qt 6.x** or higher (with `QtWidgets`, `QtCharts`, and `QtSerialPort` modules).
   * **MinGW 64-bit** or **MSVC** compiler.
   * **CMake** (minimum version 3.16).
2. **Hardware:**
   * ESP32 microcontroller running the dual syringe pump firmware.
   * USB-to-UART bridge cable to interface the PC with the ESP32 board.

---

## 🚀 Building & Running the App

1. Open the project folder in **Qt Creator**.
2. Select your build kit (e.g., `Desktop Qt 6.x.x MinGW 64-bit`).
3. Press **Run** (shortcut: `Ctrl + R`) to compile and launch the application.
4. Select the matching ESP32 COM port and Baudrate (default: 115200), then click **Connect** to start monitoring.
