# Integration Tests on an STM32F4 Discovery

The integration test framework running on an **STM32F4 Discovery** (STM32F407VG, Cortex-M4, 168 MHz, 192 KB RAM): the same program (`app/`), Logger subsystem, Google Test integration tests and `IntegrationTest` framework as the desktop build, compiled with arm-none-eabi and run on FreeRTOS. Only the startup file, [main.cpp](main.cpp), is specific to the board: it sets up the console, keeps the log in RAM, and starts FreeRTOS with `RunApp()` on a task.

The board has no file system and its toolchain has no `std::thread`. Neither matters to the shared code: its OS layer is DelegateMQ's portable thread, mutex, condition variable and clock, and the Logger writes through a storage interface each platform picks.

## What Runs on the Board

| Code | From | Runs on |
| :--- | :--- | :--- |
| `IntegrationTest` (Google Test runner) | `integration-test/` | `IntegrationTestThread`, a `dmq::os::Thread` (a FreeRTOS task) |
| Logger subsystem under test | `logger/src/` | `LoggerThread`, a `dmq::os::Thread` (a FreeRTOS task) |
| Logger integration tests | `logger/it/` | `IntegrationTestThread` |
| Google Test 1.15.2 | `google-test/` | `IntegrationTestThread` |
| The program: creates the Logger, runs the tests, drives `Timer::ProcessTimers()` | `app/` | the `App` task |
| DelegateMQ 4.0.0, STM32duino FreeRTOS | PlatformIO registry | |
| Startup: console, log storage, FreeRTOS | `platform/stm32f4-discovery/main.cpp` | `setup()`, then the `App` task |

The tests call into the Logger's thread with DelegateMQ async delegates, as on the desktop. `LogData::Flush()` writes to a `RamLogStorage`, which keeps the most recent 4 KB of log text.

## Build, Flash and Run

Needs [PlatformIO](https://platformio.org/). The first build downloads the STM32 platform and toolchain.

```bash
cd platform/stm32f4-discovery
pio run                                   # build
pio run -t upload                         # flash through the on-board ST-LINK
pio device monitor --port <UART port>     # 115200; press RESET to run the tests again
```

The board's ST-LINK V2 has no USB serial port. The console is **USART6**: connect a 3.3 V USB-UART adapter's RX to **PC6** (TX), its TX to **PC7** (RX), and GND to GND. With more than one ST-LINK on the PC, uncomment `upload_flags` in `platformio.ini` and put in this board's probe serial number. The tests start 500 ms after reset and take about a second.

## Results

```
Integration Test Framework on STM32F407VG, 168 MHz
[==========] Running 8 tests from 1 test suite.
[----------] 8 tests from Logger_IT
[ RUN      ] Logger_IT.Write
[       OK ] Logger_IT.Write (489 ms)
[ RUN      ] Logger_IT.Flush
[       OK ] Logger_IT.Flush (0 ms)
[ RUN      ] Logger_IT.FlushTime
[       OK ] Logger_IT.FlushTime (1 ms)
[ RUN      ] Logger_IT.FlushTimeSimplified
[       OK ] Logger_IT.FlushTimeSimplified (1 ms)
[ RUN      ] Logger_IT.FlushTimeSimplifiedWithLambda
[       OK ] Logger_IT.FlushTimeSimplifiedWithLambda (1 ms)
[ RUN      ] Logger_IT.WriteSequence
[       OK ] Logger_IT.WriteSequence (0 ms)
[ RUN      ] Logger_IT.FlushFaultInjection
[       OK ] Logger_IT.FlushFaultInjection (0 ms)
[ RUN      ] Logger_IT.ConcurrentWrites
[       OK ] Logger_IT.ConcurrentWrites (1 ms)
[----------] 8 tests from Logger_IT (547 ms total)
[==========] 8 tests from 1 test suite ran. (560 ms total)
[  PASSED  ] 8 tests.
RUN_ALL_TESTS() return value: 0
Log: 588 bytes kept, 0 discarded
Integration tests complete: PASSED
```

## Differences from the Desktop Build

The tests and the production code are the same files. What the board needs is set in `platformio.ini`:

| Setting | Why |
| :--- | :--- |
| `src_dir = ../..` and `build_src_filter` | Builds the shared sources from the repository root (`app/`, the framework, Logger and Google Test), plus this board's `main.cpp` instead of `platform/desktop/main.cpp`. `FileLogStorage.cpp` is left out: there's no file system. |
| `stm32duino/STM32duino FreeRTOS` | FreeRTOS for the STM32duino core, which runs without an RTOS otherwise. |
| `DMQ_THREAD_FREERTOS` | DelegateMQ's FreeRTOS port: `dmq::os::Thread` is a FreeRTOS task. |
| `DMQ_FREERTOS_STACK_WORDS=4096` | Google Test runs on the `IntegrationTest` thread and needs more than the default stack: 4096 words, 16 KB. |
| `GTEST_HAS_POSIX_RE=0`, `GTEST_HAS_FILE_SYSTEM=0` | Google Test without POSIX regular expressions or file output (XML reports, death tests). |
| `SERIAL_UART_INSTANCE=6`, `PIN_SERIAL_TX=PC6`, `PIN_SERIAL_RX=PC7` | `Serial` is USART6 on PC6/PC7. |

`main.cpp` also provides two C library hooks the core lacks: `_write()` sends `printf()` and Google Test's output to `Serial`, and `_gettimeofday()` gives `std::chrono::system_clock`, which Google Test times its tests with, the time since reset. STM32duino doesn't start FreeRTOS, so `setup()` creates the `App` task, which calls `RunApp()`, and starts the scheduler.

## Memory

About 280 KB of flash (27% of 1 MB) and 10 KB of static RAM, Google Test included. The FreeRTOS task stacks (16 KB for each DelegateMQ thread, 8 KB for the `App` task) come from the heap.
