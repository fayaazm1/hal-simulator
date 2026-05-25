# HAL Simulator

A hardware abstraction layer for embedded peripherals — simulated entirely on the host. Designed to let you develop and test driver logic without touching real hardware.

![C](https://img.shields.io/badge/C-11-blue?logo=c) ![C++](https://img.shields.io/badge/C%2B%2B-17-blue?logo=c%2B%2B) ![CMake](https://img.shields.io/badge/CMake-3.21%2B-064F8C?logo=cmake) ![GoogleTest](https://img.shields.io/badge/GoogleTest-1.14-green) ![Tests](https://img.shields.io/badge/tests-52%20passing-brightgreen)

---

## Overview

Embedded drivers are hard to test because the hardware isn't always available. This project provides a clean C HAL interface (modeled on STM32 HAL conventions) with a C++ simulation backend that mimics real peripheral behavior: ring buffers, register maps, CS timing, CAN ID filtering, and GPIO edge detection.

The result: 52 unit tests that run in under 100ms on any machine, no oscilloscope required.

---

## Architecture

```
┌──────────────────────────────────────────────────────┐
│                   Application Code                   │
│          (uses only the public HAL interface)        │
└───────────────────┬──────────────────────────────────┘
                    │  #include "hal_uart.h"  etc.
┌───────────────────▼──────────────────────────────────┐
│                  HAL Interface Layer                  │
│   include/hal_uart.h  hal_i2c.h  hal_spi.h           │
│           hal_can.h   hal_gpio.h  hal_common.h        │
└────────────┬────────────────────────┬────────────────┘
             │                        │
  ┌──────────▼─────────┐   ┌──────────▼──────────────┐
  │   mock/ (C++)       │   │   src/ (C)              │
  │                     │   │                         │
  │  Simulation backend │   │  Reference skeleton     │
  │  + test helpers:    │   │  shows how you'd fill   │
  │  MockInjectRx()     │   │  in STM32 HAL calls     │
  │  MockSetMISO()      │   │  on a real target       │
  │  MockInjectFrame()  │   │                         │
  └──────────┬──────────┘   └─────────────────────────┘
             │
  ┌──────────▼──────────┐
  │   tests/            │
  │   52 Google Tests   │
  └─────────────────────┘
```

**Two backends, one interface.** Link `hal_mock` for host testing. On a real MCU, fill in `src/` with hardware register writes and link that instead.

---

## Drivers

| Driver | Simulation features |
|--------|---------------------|
| UART   | Ring buffer (256B), configurable baud, RX/TX callbacks, flush |
| I2C    | Multi-slave register map (256 regs), 7/10-bit address, device-ready probe |
| SPI    | Full-duplex MOSI/MISO capture, explicit CS control, mode 0–3 |
| CAN    | Frame FIFO (32 deep), ID filter bank, loopback mode, extended IDs |
| GPIO   | Output write/toggle, input read, EXTI edge detection (rising/falling/both) |

---

## Build

Requires: CMake 3.21+, a C++17 compiler, and internet access (CMake fetches GoogleTest).

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
```

---

## Run Tests

```bash
cd build && ctest --output-on-failure
```

Expected output:

```
100% tests passed, 0 tests failed out of 52
Total Test time (real) =   0.09 sec
```

---

## Run the Demo

```bash
./build/hal_example
```

```
HAL Simulator — host demo

=== UART  115200-8N1 ===
[UART] TX: AT+RST
[UART] RX byte via callback: 0x4F
[UART] RX (4 bytes): OK

=== I2C   BME280 @ 0x76  400kHz ===
[I2C]  BME280 found at 0x76
[I2C]  Chip ID: 0x60  (expected 0x60)

=== SPI   W25Q32 flash  4MHz MODE0 ===
[SPI]  JEDEC ID: EF 40 16  (W25Q32 = EF 40 16)

=== CAN   500kbps loopback ===
[CAN]  callback: ID=0x1A2  DLC=4  data=DE AD BE EF

=== GPIO  LED output + button IRQ ===
[GPIO] LED  PA5 = HIGH
[GPIO] EXTI pin 13 fired  (press #1)
```

---

## Project Structure

```
hal-simulator/
├── include/           HAL interface headers (pure C, no impl)
│   ├── hal_common.h   Return codes: HAL_OK / HAL_ERROR / HAL_BUSY / HAL_TIMEOUT
│   ├── hal_uart.h
│   ├── hal_i2c.h
│   ├── hal_spi.h
│   ├── hal_can.h
│   └── hal_gpio.h
├── src/               Pure-C reference implementations (porting guide)
│   └── hal_*.c
├── mock/              C++ simulation backend + test helper functions
│   └── mock_*.cpp
├── tests/             Google Test suites (52 tests across 5 drivers)
│   └── test_*.cpp
├── examples/
│   └── main.cpp       End-to-end demo exercising all five drivers
└── CMakeLists.txt
```

---

## Porting to Real Hardware

1. Implement the functions in `src/hal_*.c` using your vendor's peripheral API (STM32 CubeHAL, NXP SDK, etc.).
2. Link your executable against `hal_sim` instead of `hal_mock`.
3. The `mock/` test helpers remain available for host-side unit tests alongside your target build.

The interface is intentionally narrow — no OS dependencies, no dynamic allocation, no global state visible to the application.

---

## Tech Stack

- **C11** — HAL interface and reference implementations
- **C++17** — simulation backend and unit tests  
- **CMake FetchContent** — pulls GoogleTest v1.14 at configure time  
- **Google Test** — test fixtures, `ASSERT_EQ`, `EXPECT_EQ` throughout  
- **Compiler flags** — `-Wall -Wextra -Werror` on all targets
