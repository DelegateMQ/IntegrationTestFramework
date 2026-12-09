# Integration Tests on an ESP32-S3

The integration test framework running on an **ESP32-S3-DevKitC-1**: the same program (`app/`), Logger subsystem, Google Test integration tests and `IntegrationTest` framework as the desktop build, compiled for the board and run on FreeRTOS. Only the startup file, [main.cpp](main.cpp), is specific to the board: it sets up the console and the file system, then calls `RunApp()` with a `FileLogStorage` on that file system.

It shows that the tests in `logger/it` don't need a desktop: they run on the target, beside the production code they test, on its real threads and its real file system, and print their results on the serial console.

## What Runs on the Board

| Code | From | Runs on |
| :--- | :--- | :--- |
| `IntegrationTest` (Google Test runner) | `integration-test/` | `IntegrationTestThread`, a `dmq::os::Thread` (a FreeRTOS task) |
| Logger subsystem under test | `logger/src/` | `LoggerThread`, a `dmq::os::Thread` (a FreeRTOS task) |
| Logger integration tests | `logger/it/` | `IntegrationTestThread` |
| Google Test 1.15.2 | `google-test/` | `IntegrationTestThread` |
| The program: creates the Logger, runs the tests, drives `Timer::ProcessTimers()` | `app/` | `setup()` (Arduino's `loopTask`) |
| DelegateMQ 4.0.0 | PlatformIO registry | |
| Startup: console, file system, log storage | `platform/esp32s3-devkitc/main.cpp` | `setup()` |

The tests call into the Logger's thread with DelegateMQ async delegates, as on the desktop. `LogData::Flush()` writes through a `FileLogStorage` to a LittleFS file system on the board's flash.

## Build, Flash and Run

Needs [PlatformIO](https://platformio.org/). The first build downloads the ESP32 platform and toolchain.

```bash
cd platform/esp32s3-devkitc
pio run                                   # build
pio run -t upload --upload-port <USB port>
pio device monitor --port <UART port>     # 115200; press RST to run the tests again
```

The board has two USB-C ports: flash through the one labelled **USB** (the chip's own USB, reliable at 921600 baud) and read the console on the one labelled **UART**. The tests start 500 ms after boot and take about a second.

## Results

```
Integration Test Framework on ESP32-S3, 2 cores
[==========] Running 8 tests from 1 test suite.
[----------] 8 tests from Logger_IT
[ RUN      ] Logger_IT.Write
[       OK ] Logger_IT.Write (599 ms)
[ RUN      ] Logger_IT.Flush
[       OK ] Logger_IT.Flush (3 ms)
[ RUN      ] Logger_IT.FlushTime
[       OK ] Logger_IT.FlushTime (8 ms)
[ RUN      ] Logger_IT.FlushTimeSimplified
[       OK ] Logger_IT.FlushTimeSimplified (11 ms)
[ RUN      ] Logger_IT.FlushTimeSimplifiedWithLambda
[       OK ] Logger_IT.FlushTimeSimplifiedWithLambda (16 ms)
[ RUN      ] Logger_IT.WriteSequence
[       OK ] Logger_IT.WriteSequence (0 ms)
[ RUN      ] Logger_IT.FlushFaultInjection
[       OK ] Logger_IT.FlushFaultInjection (1 ms)
[ RUN      ] Logger_IT.ConcurrentWrites
[       OK ] Logger_IT.ConcurrentWrites (1 ms)
[----------] 8 tests from Logger_IT (659 ms total)
[==========] 8 tests from 1 test suite ran. (719 ms total)
[  PASSED  ] 8 tests.
RUN_ALL_TESTS() return value: 0
Integration tests complete: PASSED
```

## Differences from the Desktop Build

The tests and the production code are the same files. What the board needs is set in `platformio.ini`:

| Setting | Why |
| :--- | :--- |
| `src_dir = ../..` and `build_src_filter` | Builds the shared sources from the repository root (`app/`, the framework, Logger and Google Test), plus this board's `main.cpp` instead of `platform/desktop/main.cpp`. |
| `DMQ_THREAD_FREERTOS` | DelegateMQ's FreeRTOS port: `dmq::os::Thread` is a FreeRTOS task. |
| `DMQ_FREERTOS_STACK_WORDS=16384` | Google Test runs on the `IntegrationTest` thread and the Logger thread writes files: both need more than the default 4 KB stack (bytes on ESP-IDF). |
| `IT_FLUSH_TIME_LIMIT_MS=100` | A flush to flash took 6 to 87 ms (LittleFS sometimes erases a block first), not the desktop's 10 ms limit. |
| `GTEST_HAS_POSIX_RE=0`, `GTEST_HAS_FILE_SYSTEM=0` | Google Test without POSIX regular expressions or file output (XML reports, death tests). |

`main.cpp` mounts LittleFS (formatting it on the first boot) and passes `RunApp()` a `FileLogStorage` with a full path on the mount, `/littlefs/LogData.txt`: there's no current directory on the board. `RunApp()` drives `dmq::util::Timer::ProcessTimers()` on `setup()`'s task until the tests finish, as it does on the desktop: the framework starts the tests from a DelegateMQ timer.

## Memory

About 690 KB of flash (21% of the 3.3 MB app partition) and 29 KB of static RAM, Google Test included.
