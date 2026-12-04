

<div align="center">
  
# ⚡ Embedded RTOS Simulator in C  
**A Project for Real-Time OS Concepts, Task Scheduling, and Embedded Systems**  

</div>

---

> A cooperative C RTOS simulator with POSIX/Windows task contexts, priority-inheritance mutexes, fixed-block zero-copy IPC, simulated peripherals, and sanitizer-tested modules.

---

## Table of Contents

- [Why this project](#why-this-project)  
- [Features](#features)  
- [Architecture & design](#architecture--design)  
- [Build & run](#build--run)  
- [ESP32 demo port](#esp32-demo-port)
- [Shell / Command Line Interface](#shell--command-line-interface)  
- [Example session](#example-session)  
- [Tests & Continuous Integration](#tests--continuous-integration)  
- [Limitations & future work](#limitations--future-work)  
- [License](#license)  


---


## Why this project

This repository is built to teach the core concepts of operating systems and real-time embedded software through a hands-on, incremental approach:

- Learn how kernels schedule tasks and handle concurrency
- Understand interrupts, ISRs and how they wake tasks
- Practice writing firmware-style C (no OS abstractions)
  
---

## Features

- **Kernel fundamentals**
  - Task Control Block (TCB) style `Task` structure
  - Task states: `READY`, `RUNNING`, `BLOCKED`, `SLEEPING`, `TERMINATED`
  - Priority-based scheduler with round-robin tie-break
  - Cooperative task contexts with per-task stacks; tasks resume after `yield()` or `taskSleep()`
  - Peak stack-usage watermark reporting on POSIX `ucontext` builds
  - Idle task + CPU usage monitoring

- **IPC & sync**
  - Message queue (string messages)
  - Zero-copy message transfer using a fixed pool of 32 blocks, 64 bytes each
  - Counting semaphores with per-semaphore wait queues
  - Mutexes with priority inheritance to reduce priority inversion

- **Peripherals (simulated)**
  - UART simulation (TX/RX circular buffers)
  - Timer simulation with `timer_isr()` callback
  - Interrupt vector table with priorities and higher-priority nested dispatch

- **User Interface**
  - CLI shell running as a task with commands: `help`, `list`, `send`, `uart`, `log show`, `log export`, `status`, `trigger <taskId>`, `trigger interrupt <id>`, and `clear`

- **Diagnostics**
  - Circular log buffer retains the latest 50 messages and exports them to CSV
  - `status` reports task, queue, log, message-pool, and per-task resource usage
  - Peak stack usage is available with POSIX `ucontext`
  - POSIX task stack guards are checked when tasks return to the scheduler
  - Simulated per-task memory quotas track current and peak reservations, including owned memory-pool blocks
  - Tick count and estimated CPU usage are printed by the main loop

---

## Architecture & design

High-level components:

- **main loop**: `tick()` → `runScheduler()` → platform delay (`Sleep` or `nanosleep`)
- **scheduler**: selects the highest-priority READY task; Windows uses Fibers and Unix-like systems use POSIX `ucontext`
- **tick()**: advances sleep counters and triggers the timer ISR
- **interrupt module**: simple vector table and API to register/trigger ISRs
- **IPC**: circular queue for string messages
- **Shell**: user-facing CLI to control runtime


```plaintext
+--------------------------------------------------+
|                    Shell Task                   |
| (User Commands: list, send, status, etc.)         |
+--------------------------------------------------+
               |              |  
               v              v  
+---------------------+   +---------------------+
|   Network Listener  |   |    LED Blinker      |
| (Simulated events)  |   | (Status LED toggle) |
+---------------------+   +---------------------+
               |              ^
               v              |
+---------------------+   +---------------------+
|    Data Logger      |<--| Message Queue       |
| (Logs temperature)  |   | (IPC mechanism)     |
+---------------------+   +---------------------+
               ^
               |
+---------------------+
| Interrupt Handlers  |
| (Timer, Button ISR) |
+---------------------+
```
---

## Build & Run

### Prerequisites

- **Linux / macOS**: `gcc`, `make`
- Windows: MSYS2 with `base-devel`, `gcc`, `make`

### Build

```bash
git clone https://github.com/Nikhil9783/RTOS-Simulator-Embedded-C-Project.git
cd RTOS-Simulator-Embedded-C-Project
make clean
make
./rtos
```

## ESP32 demo port

An ESP-IDF 5.x demo using the ESP32's native FreeRTOS is available in [ports/esp32/README.md](ports/esp32/README.md). It demonstrates tasks, a queue, a mutex, a timer, a GPIO LED, a button interrupt, and raw ADC sensor reads. It is a separate hardware demo and does not compile or run the host simulator's custom context-switch backend on the MCU.

Build and flash it from an ESP-IDF terminal:

```bash
cd ports/esp32
idf.py set-target esp32
idf.py menuconfig
idf.py build
idf.py -p PORT flash monitor
```

## Shell / Command Line Interface

```text
help                    Show available commands
list                    List tasks and their state/priority
send <message>          Queue a message for the logger
uart <message>          Loopback text through the simulated UART
log show                Display retained log entries
log export              Export retained entries to rtos_log.csv
status                  Show queue, log, pool, and task-resource usage
trigger <taskId>        Set a task to READY
trigger interrupt <id>  Trigger a registered interrupt
clear                   Clear the terminal screen
```

### Example session
``` bash
[SHELL] >>> help
[SHELL] >>> send Hello from RTOS
[SHELL] >>> log show
[SHELL] >>> trigger interrupt 0
[SHELL] >>> status
```

### Example output

Sample POSIX status output (measurements vary by run):

``` bash
==== RTOS Boot ====
[KERNEL] Task Created: ID=0 | Name=NetListener | Priority=1
[KERNEL] Task Created: ID=1 | Name=Logger | Priority=1
[KERNEL] Task Created: ID=2 | Name=LED_Blinker | Priority=1
[KERNEL] Task Created: ID=3 | Name=ShellTask | Priority=0
[KERNEL] Task Created: ID=4 | Name=IdleTask | Priority=0

[TICK 0]
[SCHEDULER] Running: NetListener (Priority: 1)
[NET] Sent: Net Event #1
[SHELL] >>> status
│      5 │     2 │      1 │
[SYSTEM] Message pool: 30 / 32 blocks free
[SYSTEM] Task resource usage:
  NetListener: stack 512 / 65408 bytes, guard OK, simulated memory 64 / 4096 bytes (peak 64)
  Logger: stack 384 / 65408 bytes, guard OK, simulated memory 0 / 4096 bytes (peak 0)
  LED_Blinker: stack 320 / 65408 bytes, guard OK, simulated memory 0 / 4096 bytes (peak 0)
  ShellTask: stack 768 / 65408 bytes, guard OK, simulated memory 0 / 4096 bytes (peak 0)
  IdleTask: stack 256 / 65408 bytes, guard OK, simulated memory 0 / 4096 bytes (peak 0)

[MUTEX] Task HighPriority blocked on LowPriority; owner priority is now 5

```
---

## Tests & Continuous Integration

This project uses **GitHub Actions** for automated Continuous Integration (CI).  
Every time code is pushed or a pull request is opened, GitHub automatically:

- **Builds** the RTOS Simulator on a fresh environment  
- **Runs** the unit-test suite on Ubuntu and Windows
- **Runs** a short simulator smoke test on Linux
- **Runs** ASan/UBSan builds and memory-module tests on Ubuntu
- **Builds** the separate ESP32 demo with ESP-IDF 5.3

The tests cover task creation and scheduling, context interleaving, tick timing, IPC FIFO and wrap-around, shell commands, semaphore and mutex behavior, UART ring-buffer wrap-around, memory-pool exhaustion, interrupts, timers, and CSV export.

---

### 📌 CI Status  
![CI Status](https://github.com/Nikhil9783/RTOS-Simulator-Embedded-C-Project/actions/workflows/ci.yml/badge.svg)

---

### 📂 How It Works  
- The workflow file is located in `.github/workflows/ci.yml`  
- It runs the build using GCC inside a Linux runner  
- Any compilation failure will **break the build** and mark the commit as ❌  

---

### ▶️ Running Locally  
If you want to check the build on your own system:  

```bash
make clean
make
make test

# Run the simulator
./rtos
```

---

## Limitations & future work

### Limitations

- The main simulator is host-based; the separate ESP32 port is a FreeRTOS demonstration, not a port of the host scheduler. Host timing and power states are approximated.

- Switching is cooperative, not preemptive: tasks must yield, sleep, or otherwise return control to the scheduler.
- Context implementation is platform-specific: Windows Fibers and POSIX `ucontext` are used; other platforms need a backend.

- Each task has a fixed 64 KiB stack. Windows Fiber stacks are managed by Windows, so the simulator reports their watermark as unavailable.
- POSIX stack guards are best-effort checks at cooperative switch points; they are not hardware protection and cannot recover from every overflow. Windows Fiber stack guard/watermark details are unavailable to this simulator.
- Each task starts with a 4 KiB simulated memory quota. Reservations are accounting only; they do not isolate or cap the host process heap.
- The in-memory log retains at most 50 entries; older entries are overwritten as new messages arrive.
- Queued messages are limited to 63 characters plus a null terminator, with 32 blocks available at once.

## License
This project is licensed under the MIT License. See [LICENSE](LICENSE) for the original copyright notice and full terms.

This repository is published under the original MIT license with repository-specific documentation and configuration updates.

### Planned improvements

- Add sensor-specific conversion and filtering to the ESP32 ADC demo
