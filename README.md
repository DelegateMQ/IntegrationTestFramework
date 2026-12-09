![License MIT](https://img.shields.io/github/license/BehaviorTree/BehaviorTree.CPP?color=blue)
[![conan Ubuntu](https://github.com/DelegateMQ/IntegrationTestFramework/actions/workflows/cmake_ubuntu.yml/badge.svg)](https://github.com/DelegateMQ/IntegrationTestFramework/actions/workflows/cmake_ubuntu.yml)
[![conan Ubuntu](https://github.com/DelegateMQ/IntegrationTestFramework/actions/workflows/cmake_clang.yml/badge.svg)](https://github.com/DelegateMQ/IntegrationTestFramework/actions/workflows/cmake_clang.yml)
[![conan Windows](https://github.com/DelegateMQ/IntegrationTestFramework/actions/workflows/cmake_windows.yml/badge.svg)](https://github.com/DelegateMQ/IntegrationTestFramework/actions/workflows/cmake_windows.yml)

# Integration Test Framework using Google Test and Delegates

An integration test framework used for testing multi-threaded C++ based projects using [Google Test](https://github.com/google/googletest) and [DelegateMQ](https://github.com/DelegateMQ/DelegateMQ) C++ asynchronous delegate libraries. All target devices are supported including Windows, Linux, and embedded systems.

The tests use Google Test, but the framework works with any unit test framework. [Using Another Test Framework](docs/TEST-FRAMEWORKS.md) covers moving the tests to [CppUTest](https://github.com/cpputest/cpputest) or [Unity](https://github.com/ThrowTheSwitch/Unity), which suit small microcontrollers, to [doctest](https://github.com/doctest/doctest), or to any other framework.

# Table of Contents

- [Integration Test Framework using Google Test and Delegates](#integration-test-framework-using-google-test-and-delegates)
- [Table of Contents](#table-of-contents)
- [Overview](#overview)
  - [References](#references)
- [Getting Started](#getting-started)
- [Source Code](#source-code)
- [Logger Subsystem](#logger-subsystem)
- [Testing Strategy](#testing-strategy)
  - [Thread Safety of the Test Framework](#thread-safety-of-the-test-framework)
  - [Using Another Test Framework](#using-another-test-framework)
- [Delegates](#delegates)
- [Integration Tests](#integration-tests)
  - [Write Test](#write-test)
  - [Flush Test](#flush-test)
  - [FlushTime Test](#flushtime-test)
  - [FlushTestSimplified Test](#flushtestsimplified-test)
  - [FlushTestSimplifiedWithLambda Test](#flushtestsimplifiedwithlambda-test)
  - [WriteSequence Test](#writesequence-test)
  - [FlushFaultInjection Test](#flushfaultinjection-test)
  - [ConcurrentWrites Test](#concurrentwrites-test)
  - [Integration Test Results](#integration-test-results)
- [Threads](#threads)
  - [Logger Thread](#logger-thread)
  - [IntegrationTest Thread](#integrationtest-thread)
- [Integration Test Runtime](#integration-test-runtime)
- [Conclusion](#conclusion)
- [Portable C/C++ Libraries](#portable-cc-libraries)


# Overview
Testing mission critical software is crucial. For medical devices, the IEC 62304 provides guidance on the required software development process. Three levels of software testing are defined:

1. **Unit Testing** - Verifies individual units of code in isolation.
2. **Integration Testing** - Tests multiple units of code integrated and working together.
3. **System Testing** - Evaluates system as a whole to ensure it meets specified requirements.

Unit testing is well understood, with numerous frameworks (including Google Test) readily available and easily incorporated into a CI/CD toolchain pipeline. System testing is also well-documented, with various techniques and tools available. However, in my experience, integration testing is more challenging to create.

This project implements an integration testing framework for multi-threaded C++ applications, compatible with any system supporting C++, including Windows and Linux. It has no OS dependencies of its own: threads, mutexes and timers come from DelegateMQ, which uses the C++ thread support library on Windows and Linux and an RTOS (FreeRTOS, ThreadX, Zephyr and others) on embedded systems. The same tests run on the desktop and on the ESP32-S3 and STM32F4 boards in `platform/`.

## References
* [Google Test](https://github.com/google/googletest) - Google Test is a C++ unit testing framework that provides an API for writing and running unit tests.
* [DelegateMQ](https://github.com/DelegateMQ/DelegateMQ) - The DelegateMQ C++ library can invoke any callable function synchronously, asynchronously, or on a remote endpoint.

# Getting Started
[CMake](https://cmake.org/) 3.16 or newer is used to create the project build files. See `CMakeLists.txt` for more information.

1. Clone the repository.
2. From the repository root, run the following CMake command:   
   `cmake -B build . -DENABLE_IT=ON`
3. Build and run the project within the `build` directory. 

[DelegateMQ](https://github.com/DelegateMQ/DelegateMQ) is fetched from GitHub by CMake's `FetchContent` when CMake configures, at the release tag set by `DMQ_GIT_TAG` in `CMakeLists.txt` (currently `v4.0.0`), and the code links the `DelegateMQ::DelegateMQ` target. Options:

* Another release: `cmake -B build . -DENABLE_IT=ON -DDMQ_GIT_TAG=<tag>`
* A local DelegateMQ checkout instead of GitHub: `-DFETCHCONTENT_SOURCE_DIR_DELEGATEMQ=<path>`
* No network after the first configure: `-DFETCHCONTENT_FULLY_DISCONNECTED=ON`

# Source Code
The project contains the following directories:

* **app** - the program, shared by every platform: `RunApp()` creates the subsystems, runs the integration tests and returns the result
* **platform** - each platform's startup code, the only code that differs between platforms:
  * **desktop** - Windows and Linux (CMake, `std::thread`, the log in a file)
  * **esp32s3-devkitc** - the same tests on an [ESP32-S3-DevKitC-1](platform/esp32s3-devkitc/README.md) (FreeRTOS, PlatformIO, the log on LittleFS)
  * **stm32f4-discovery** - the same tests on an [STM32F4 Discovery](platform/stm32f4-discovery/README.md) (FreeRTOS, PlatformIO, the log in RAM)
* **google-test** - the Google Test library source code directory
* **integration-test** - the integration test framework source code
* **logger/it** - the Logger subsystem integration test source code
* **logger/src** - the Logger subsystem production source code
* **port** - supporting utilities source code files

The tests and the code under test are the same files on every platform. A platform's `main.cpp` sets up what its hardware needs (a console, a file system, the RTOS), picks where the log is stored, and calls `RunApp()`. What differs in configuration, such as the flush time limit, is a compile definition in that platform's build file.

The shared code runs on any platform DelegateMQ supports because its OS layer is DelegateMQ's portable types: `dmq::os::Thread`, `dmq::Mutex`, `dmq::LockGuard`, `dmq::ConditionVariable`, `dmq::Clock` and `dmq::util::Timer`. They are `std::thread` and friends on the desktop and FreeRTOS tasks, mutexes and ticks on the boards. A toolchain without `std::thread`, such as arm-none-eabi for the STM32, builds the same code.

# Logger Subsystem
A simple string logging subsystem is used to illustrated the integration test concepts. The `Logger` class is the subsystem public interface. `Logger` executes in its own thread of control. The `Write()` API is thread-safe. 

* `void Write(const std::string& msg)`

`Logger` has an internal instance of `LogData` that performs the underlying logging. `LogData` is not thread safe and must only execute within the `Logger` thread context.

* `void Write(const std::string& msg);`
* `bool Flush();`

`Flush()` writes through an `ILogStorage` the platform chooses at startup (`Logger::SetStorage()`): `FileLogStorage` appends to a file where there's a file system, `RamLogStorage` keeps the most recent text in RAM where there isn't. A failed write leaves the data in `LogData` for the next flush.

The `Logger` was designed without reliance on the features of the DelegateMQ library. Therefore, the `Logger` and `LogData` modules include the `IT_ENABLE` conditional compile flag. These locations indicate the touch points added to the production code to facilitate integration testing.

```cpp
class Logger 
#ifdef IT_ENABLE
    : public dmq::IThread
#endif
{
public:

// etc...
```

The goal of the project is to provide an integration test framework with a simple example of testing the `Logger` subsystem in a multi-threaded environment.

# Testing Strategy  
Software systems are complex, with numerous library and file dependencies, making integration testing challenging. It can be difficult to isolate and test a subsystem that consists of dozens or even hundreds of source files. This complexity is further compounded when the source code is intended to run only on an embedded target. While unit tests can isolate individual modules, integration testing increases complexity exponentially.

In my experience with medical device design, integration testing was typically performed by a software developer using a custom, one-off test setup that was manually executed and documented. These tests were not automated and were rarely, if ever, repeated. By applying the ideas and techniques outlined here, integration tests can be written and executed similarly to unit tests, providing a more robust and repeatable testing infrastructure.

While unit tests are typically executed off-target, the integration test framework presented here runs on-target, in parallel with normal device operation. The target device may be Windows, Linux or an embedded system. The tests can be executed in a special maintenance mode, when the system is idle, or alongside normal operations. Regardless of the mode, the tests run directly on the device, with results captured accordingly. In some cases, the test results are sent to an external logging machine via Ethernet or serial ports. In this project, the results are output to the screen.

As more integration tests are created, the product's executable image size increases. To manage this, the tests are distributed across multiple images, each with a specific purpose. For example, one image might test a logging subsystem, while another tests the alarm subsystem. Distributing the integration tests across multiple builds helps keep the image size manageable on memory constrained devices.

## Thread Safety of the Test Framework

Unit test frameworks keep the current test and its result in global state and assume one thread runs the tests. Google Test's checks are thread-safe only where `GTEST_IS_THREADSAFE` is defined (pthreads or Windows); it is not defined in this repository's board builds. CppUTest and Unity aren't thread-safe at all. Google Test state that is never safe to touch from another thread:

- `UnitTest` singleton (holds all registered tests, test cases, and current test info)
- Current test result and `TestInfo` tracking
- Environment objects (`::testing::Environment`)
- Test listeners and output reporters
- Command-line/test selection state

The tests here follow rules that make them safe under any framework:

1. Checks and every other framework call run only on the `IntegrationTest` thread. Callbacks on the `Logger` thread only record values under a lock and signal the test thread with `SignalThread`; the test thread checks them.
2. No check while holding a lock another thread uses: copy the values under the lock, release it, then check. A failed check in a framework that ends tests with `longjmp` (CppUTest or Unity without exceptions) skips the lock's destructor, and the next callback would block the `Logger` thread for good.
3. What a test registers with another thread (a callback, a delegate) is removed before the test ends, and nothing it started is still running.

Worker threads in your production code may run freely, but must not call the test framework.

## Using Another Test Framework

The tests use Google Test, but nothing else in the framework depends on it. [docs/TEST-FRAMEWORKS.md](docs/TEST-FRAMEWORKS.md) describes moving the tests to CppUTest, Unity, doctest or another framework: the few places the framework touches, a macro mapping, the thread rules in full, and how to verify the result. CppUTest or Unity fit an MCU too small for Google Test, which takes about 230 KB of flash on the STM32F4 with what it pulls in. The repository's AI skill `it-test-framework` (`.claude/skills/`, `.agents/skills/`) points an AI coding assistant to the guide.

# Delegates
The DelegateMQ library offers both synchronous and asynchronous function invocation, typically utilized in two design patterns:

* **Publish/Subscribe** - publisher exposes a delegate container to allow subscriber callbacks via anonymous runtime registration.
* **Asynchronous Call** - asynchronously invoke any function on a specified thread using either a blocking or non-blocking call.

See [DelegateMQ](https://github.com/DelegateMQ/DelegateMQ) for more information.

# Integration Tests
The integration tests are contained within `Logger_IT.cc`. All tests follow a similar pattern:

1. **Setup** - perform setup actions such as register for a callback or clear result data.
2. **Test** - invoke the function(s) under test to initiate testing.
3. **Wait** - wait for the subsystem to respond with test results, either synchronously or asynchronously during a callback.
4. **Check** - check the test results for success or failure.
5. **Cleanup** - cleanup the test such as unregister from callbacks.

## Write Test
The `Write` test is shown below. Notice the `Write` function is called, then the test waits for 500mS and 2000mS for callbacks before checking test results. If the `WaitForSignal()` returns `false`, the `LoggerSystemCb()` failed to arrive within the allotted time.

```cpp
// Logger callback handler function invoked from Logger thread context
void LoggerStatusCb(const string& status)
{
    // Protect callbackStatus against multiple thread access by IntegrationTest 
    // thread and Logger thread
    LockGuard<Mutex> lock(mtx);

    // Save logger callback status
    callbackStatus.push_back(status);

    // Signal the waiting thread to continue
    signalThread.SetSignal();
}

// Test the Logger::Write() subsystem public API. 
TEST(Logger_IT, Write) 
{
    // Register to receive a Logger status callback
    Logger::GetInstance().SetCallback(&LoggerStatusCb);

    // Write a Logger string value using public API
    Logger::GetInstance().Write("LoggerTest, Write");

    // Wait for LoggerStatusCb callback up to 500mS
    bool success = signalThread.WaitForSignal(500);

    // Wait for 2nd LoggerStatusCb callback up to 2 seconds
    bool success2 = signalThread.WaitForSignal(2000);

    // Check test results
    EXPECT_TRUE(success);
    EXPECT_TRUE(success2);

    // Copy callbackStatus under the lock, then check it with the lock released:
    // a failed check must never leave mtx held (see docs/TEST-FRAMEWORKS.md)
    vector<string> status;
    {
        LockGuard<Mutex> lock(mtx);
        status = callbackStatus;
    }

    EXPECT_EQ(status.size(), 2);
    if (status.size() >= 2)
    {
        EXPECT_EQ(status[0], "Write success!");
        EXPECT_EQ(status[1], "Flush success!");
    }

    // Test cleanup
    Logger::GetInstance().SetCallback(nullptr);
}
```

Note that all `Logger_IT` tests execute within the `IntegrationTest` thread, while the callback occurs on the `Logger` thread. Locks protect the `callbackStatus` test results to ensure thread safety. The `Logger::Write()` API is thread-safe and therefore can be called directly from within the test code.

Additionally, observe how easily the integration test is constructed. It resembles a standard unit test, but utilizes two threads, with the DelegateMQ library providing support for cross-thread function invocation.

## Flush Test
The `Flush` integration test is an example of targeting a non-thread safe subsystem internal module using the DelegateMQ library. `MakeDelegate` creates an asynchronous blocking delegate targeted at `LogData::Flush()`. The `Logger` task invokes the function and the return value is stored in `retVal`. If `retVal.has_value()` is `true` the asynchronous function call succeed within 100mS. If `false`, the call failed to invoke within the allotted time frame. The `retVal.value()` contains the `LogData::Flush()` return value. The DelegateMQ library makes invoking any function on a different thread very easy.

```cpp
// Test LogData::Flush() subsystem internal class. The internal LogData class is 
// not normally called directly by client code because it is not thread-safe. 
// However, the DelegateMQ library easily calls functions on the Logger thread context.
TEST(Logger_IT, Flush)
{
    // Create an asynchronous blocking delegate targeted at the LogData::Flush function
    auto flushAsyncBlockingDelegate = MakeDelegate(
        &Logger::GetInstance().m_logData,   // LogData object within Logger class
        &LogData::Flush,                    // LogData function to invoke
        Logger::GetInstance(),              // Thread to invoke Flush (Logger is-a Thread)
        milliseconds(100));                 // Wait up to 100mS for Flush function to be called

    // Invoke LogData::Flush on the Logger thread and obtain the return value
    std::optional<bool> retVal = flushAsyncBlockingDelegate.AsyncInvoke();

    // Check test results
    EXPECT_TRUE(retVal.has_value()); // Did async LogData::Flush function call succeed?
    if (retVal.has_value())
        EXPECT_TRUE(retVal.value()); // Did LogData::Flush return true?
}
```

## FlushTime Test
The `FlushTime` tests how long the system takes to execute `Flush()` enforcing a runtime timing constraint.

The production code within `LogData` was modified to add the `FlushTimeDelegate` member. All production code modifications to support integration testing are wrapped in the conditional compile flag `IT_ENABLE`.

```cpp
class LogData
{
public:
#ifdef IT_ENABLE
    dmq::MulticastDelegateSafe<void(std::chrono::milliseconds)> FlushTimeDelegate;
#endif

// etc...
```

At runtime, the `FlushTimeDelegate(elapsedTime)` is invoked to callback the registered test.

```cpp
bool LogData::Flush()
{
#ifdef IT_ENABLE
    // dmq::Clock: the platform's clock (std::chrono::steady_clock on the
    // desktop, the RTOS tick on an MCU)
    auto startTime = dmq::Clock::now();
#endif

    // Write log data to storage; keep it if the write fails
    ILogStorage* storage = m_storage;
    if (storage == nullptr || !storage->Write(m_msgData))
        return false;

    m_msgData.clear();

#ifdef IT_ENABLE
    auto endTime = dmq::Clock::now();
    auto elapsedTime = std::chrono::duration_cast<std::chrono::milliseconds>(endTime - startTime);

    // Callback integration test with elapsed time
    FlushTimeDelegate(elapsedTime);
#endif
    return true;
}
```

The `FlushTimeCb()` is called and the test results stored within `flushDuration` for later test checks. The `FlushTimeCb()` is called by the `Logger` thread, therefore notice locks to protect `flushDuration` from cross thread access.

```cpp
// Logger callback handler function invoked from Logger thread context
void FlushTimeCb(milliseconds duration)
{
    // Protect flushTime against multiple thread access by IntegrationTest 
    // thread and Logger thread
    LockGuard<Mutex> lock(mtx);

    // Save the flush time
    flushDuration = duration;
}

// Test LogData::Flush executes within IT_FLUSH_TIME_LIMIT_MS (10 mS by default)
TEST(Logger_IT, FlushTime)
{
    {
        // Protect access to flushDuration
        LockGuard<Mutex> lock(mtx);
        flushDuration = milliseconds(-1);
    }

    // Register for a callback from Logger thread
    Logger::GetInstance().m_logData.FlushTimeDelegate += MakeDelegate(&FlushTimeCb);

    // Clear the m_msgData list on Logger thread
    auto retVal1 = MakeDelegate(
        &Logger::GetInstance().m_logData.m_msgData, // Object instance
        &std::list<std::string>::clear,             // Object function
        Logger::GetInstance(),                      // Thread to invoke object function
        milliseconds(50)).AsyncInvoke();

    // Check asynchronous function call succeeded
    EXPECT_TRUE(retVal1.has_value());

    // Write 10 lines of log data
    for (int i = 0; i < 10; i++)
    {
        //  Call LogData::Write on Logger thread
        auto retVal = MakeDelegate(
            &Logger::GetInstance().m_logData,
            &LogData::Write,
            Logger::GetInstance(),
            milliseconds(50)).AsyncInvoke("Flush Timer String");

        // Check asynchronous function call succeeded
        EXPECT_TRUE(retVal.has_value());

        // Check that LogData::Write returned true
        if (retVal.has_value())
            EXPECT_TRUE(retVal.value());
    }

    // Call LogData::Flush on Logger thread
    auto retVal2 = MakeDelegate(
        &Logger::GetInstance().m_logData,
        &LogData::Flush,
        Logger::GetInstance(),
        milliseconds(100)).AsyncInvoke();

    // Check asynchronous function call succeeded
    EXPECT_TRUE(retVal2.has_value());
    if (retVal2.has_value())
        EXPECT_TRUE(retVal2.value());

    // Copy flushDuration under the lock, then check it with the lock released:
    // a failed check must never leave mtx held (see docs/TEST-FRAMEWORKS.md)
    milliseconds measured;
    {
        LockGuard<Mutex> lock(mtx);
        measured = flushDuration;
    }

    // Check that flush executed within the time limit
    EXPECT_GE(measured.count(), 0);
    EXPECT_LE(measured.count(), IT_FLUSH_TIME_LIMIT_MS);

    // Unregister from callback
    Logger::GetInstance().m_logData.FlushTimeDelegate -= MakeDelegate(&FlushTimeCb);
}
```

## FlushTestSimplified Test
The `FlushTestSimplified` example is identical to the previous test but uses the simplified syntax provided by the `AsyncInvoke<>` helper class. This class automatically handles asynchronous call timeouts and reports test failures if necessary.

```cpp
// Exact same test as FlushTime above, but uses the AsyncInvoke helper function
// to simplify syntax and automatically check for async invoke errors.
TEST(Logger_IT, FlushTimeSimplified)
{
    {
        // Protect access to flushDuration
        LockGuard<Mutex> lock(mtx);
        flushDuration = milliseconds(-1);
    }

    // Register for a callback from Logger thread
    Logger::GetInstance().m_logData.FlushTimeDelegate += MakeDelegate(&FlushTimeCb);

    // Clear the m_msgData list on Logger thread
    auto retVal1 = AsyncInvoke(
        &Logger::GetInstance().m_logData.m_msgData, // Object instance
        &std::list<std::string>::clear,             // Object function
        Logger::GetInstance(),                      // Thread to invoke object function
        milliseconds(50));                          // Wait up to 50mS for async invoke

    // Write 10 lines of log data
    for (int i = 0; i < 10; i++)
    {
        //  Call LogData::Write on Logger thread
        auto retVal = AsyncInvoke(
            &Logger::GetInstance().m_logData,
            &LogData::Write,
            Logger::GetInstance(),
            milliseconds(50), 
            "Flush Timer String");

        // Check that LogData::Write returned true
        if (retVal.has_value())
            EXPECT_TRUE(retVal.value());  
    }

    // Call LogData::Flush on Logger thread
    auto retVal2 = AsyncInvoke(
        &Logger::GetInstance().m_logData,
        &LogData::Flush,	
        Logger::GetInstance(),
        milliseconds(100));

    // Copy flushDuration under the lock, then check it with the lock released:
    // a failed check must never leave mtx held (see docs/TEST-FRAMEWORKS.md)
    milliseconds measured;
    {
        LockGuard<Mutex> lock(mtx);
        measured = flushDuration;
    }

    // Check that flush executed within the time limit
    EXPECT_GE(measured.count(), 0);
    EXPECT_LE(measured.count(), IT_FLUSH_TIME_LIMIT_MS);

    // Unregister from callback
    Logger::GetInstance().m_logData.FlushTimeDelegate -= MakeDelegate(&FlushTimeCb);
}
```

## FlushTestSimplifiedWithLambda Test
The `FlushTestSimplifiedWithLambda` example is identical to the previous test but uses a local lambda callback function. Sometimes a callback is only needed within a single test, and using a lambda function helps keep all the test code centralized in one place.

```cpp
// Exact same test as FlushTimeSimplified above, but use a private lambda callback 
// function to centralize the callback inside the test case. 
TEST(Logger_IT, FlushTimeSimplifiedWithLambda)
{
    // Logger callback handler lambda function invoked from Logger thread context
    auto FlushTimeLambdaCb = [](milliseconds duration) -> void
    {
        // Protect flushTime against multiple thread access by IntegrationTest 
        // thread and Logger thread
        LockGuard<Mutex> lock(mtx);

        // Save the flush time
        flushDuration = duration;
    };

    {
        // Protect access to flushDuration
        LockGuard<Mutex> lock(mtx);
        flushDuration = milliseconds(-1);
    }

    // Register for a callback from Logger thread
    Logger::GetInstance().m_logData.FlushTimeDelegate += MakeDelegate(FlushTimeLambdaCb);

    // etc...
```

## WriteSequence Test
The `WriteSequence` test verifies that callbacks from multiple `Write` operations arrive in the correct order. All three writes are queued without waiting between them, stressing the Logger's message queue. `WriteSeqCb` ignores timer-triggered flush callbacks so they cannot interfere with the sequence count or the signal. A single `WaitForSignal` call blocks until all three write callbacks have been delivered, at which point `callbackStatus` is inspected.

```cpp
// State for WriteSequence test
static atomic<int> writeSeqCount{ 0 };
static int writeSeqTarget = 0;
static SignalThread writeSeqSignal;

// Logger callback for WriteSequence test. Records Write success! callbacks into
// callbackStatus and signals once writeSeqTarget writes have been confirmed.
// Flush callbacks from the Logger timer are ignored to avoid signal interference.
void WriteSeqCb(const string& status)
{
    if (status != "Write success!")
        return;

    {
        LockGuard<Mutex> lock(mtx);
        callbackStatus.push_back(status);
    }

    if (++writeSeqCount == writeSeqTarget)
        writeSeqSignal.SetSignal();
}

// Verify that callbacks from multiple Write operations arrive in the correct sequence.
// Fires 3 writes without waiting between them, then confirms the Logger thread
// delivered all 3 callbacks in FIFO order — the same order the writes were issued.
TEST(Logger_IT, WriteSequence)
{
    writeSeqCount = 0;
    writeSeqTarget = 3;
    {
        LockGuard<Mutex> lock(mtx);
        callbackStatus.clear();
    }

    Logger::GetInstance().SetCallback(&WriteSeqCb);

    // Queue all 3 writes without waiting between them
    Logger::GetInstance().Write("First");
    Logger::GetInstance().Write("Second");
    Logger::GetInstance().Write("Third");

    // Wait until all 3 write callbacks have arrived from the Logger thread
    EXPECT_TRUE(writeSeqSignal.WaitForSignal(1000));

    // Copy callbackStatus under the lock, then check it with the lock released
    vector<string> status;
    {
        LockGuard<Mutex> lock(mtx);
        status = callbackStatus;
    }

    // Verify all 3 write callbacks arrived in sequence.
    // The Logger's FIFO message queue guarantees the callbacks are
    // delivered in the same order the Write calls were submitted.
    ASSERT_EQ(status.size(), 3u);
    EXPECT_EQ(status[0], "Write success!");
    EXPECT_EQ(status[1], "Write success!");
    EXPECT_EQ(status[2], "Write success!");

    Logger::GetInstance().SetCallback(nullptr);
}
```

The `WriteSeqCb` callback uses an `atomic<int>` counter rather than signaling on every callback. This avoids the binary-signal limitation of `SignalThread`: if all three callbacks arrive before the first `WaitForSignal` call, a plain binary signal would capture only one of them. The counter-based approach fires the signal exactly once, after the last expected callback, regardless of how quickly the Logger thread processes the queue.

## FlushFaultInjection Test
The `FlushFaultInjection` test drives `LogData::Flush()` into its error path, a code path that is unreachable under normal operation. The fault is injected through the storage interface: the test gives `LogData` a `FaultyStorage` whose writes fail on demand. After confirming the failure, it clears the fault and verifies that the buffered data was preserved: `LogData::Flush()` only clears `m_msgData` on success, so a failed flush leaves the data intact for a retry, and the retry writes it. Injecting the fault in code, not in a file system, lets the test run on every platform, a board without a file system included.

```cpp
class FaultyStorage : public ILogStorage
{
public:
    atomic<bool> fail{ true };
    list<string> written;

    bool Write(const list<string>& lines) override
    {
        if (fail)
            return false;
        written.insert(written.end(), lines.begin(), lines.end());
        return true;
    }
};

TEST(Logger_IT, FlushFaultInjection)
{
    LogData* logData = &Logger::GetInstance().m_logData;
    FaultyStorage faulty;

    // Inject fault: swap in the failing storage on the Logger thread
    ILogStorage* realStorage = logData->GetStorage();
    auto swapRet = AsyncInvoke(logData, &LogData::SetStorage, Logger::GetInstance(),
        milliseconds(50), static_cast<ILogStorage*>(&faulty));
    ASSERT_TRUE(swapRet.has_value());

    // Write a data entry that will be held in the buffer during the fault
    AsyncInvoke(logData, &LogData::Write, Logger::GetInstance(),
        milliseconds(50), string("Fault injection test data"));

    // Flush must fail because the storage write fails
    auto failRet = AsyncInvoke(logData, &LogData::Flush, Logger::GetInstance(), milliseconds(100));
    if (failRet.has_value())
        EXPECT_FALSE(failRet.value());    // Flush should return false on fault

    // Recover from the fault
    faulty.fail = false;

    // Buffered data must have survived the failed flush - retry must succeed.
    // LogData::Flush does not clear m_msgData on failure, preserving the entry.
    auto retryRet = AsyncInvoke(logData, &LogData::Flush, Logger::GetInstance(), milliseconds(100));
    if (retryRet.has_value())
        EXPECT_TRUE(retryRet.value());    // Flush should succeed after recovery

    // Restore the real storage. Once this returns, the Logger thread no longer
    // uses faulty, so its record is safe to read here.
    auto restoreRet = AsyncInvoke(logData, &LogData::SetStorage, Logger::GetInstance(),
        milliseconds(50), realStorage);
    ASSERT_TRUE(restoreRet.has_value());

    EXPECT_NE(find(faulty.written.begin(), faulty.written.end(), "Fault injection test data"),
        faulty.written.end()) << "Data held through the failed flush was not written";
}
```

The test invokes `LogData::Flush()` directly via `AsyncInvoke`, which marshals the call onto the Logger thread. `AsyncInvoke` returns `optional<bool>`: `has_value()` indicates the call completed within the timeout, and `value()` contains the actual return value of `Flush()`. Fault injection tests like this are only practical with the async delegate approach — they require precise control over the production thread's execution context while the test thread manipulates external state.

## ConcurrentWrites Test
The `ConcurrentWrites` test fires 20 `Write` calls in rapid succession without waiting between them and verifies that the Logger thread processes every one without dropping a callback. Each write is a thread-safe public API call that pushes a message into the Logger's queue; the test validates the queue handles burst load correctly.

```cpp
// State for ConcurrentWrites test
static atomic<int> concurrentWriteCount{ 0 };
static int concurrentWriteTarget = 0;
static SignalThread concurrentDoneSignal;

// Logger callback for ConcurrentWrites test. Counts Write success! callbacks
// and signals once all concurrentWriteTarget writes have been confirmed.
void ConcurrentWriteCb(const string& status)
{
    if (status == "Write success!")
        if (++concurrentWriteCount == concurrentWriteTarget)
            concurrentDoneSignal.SetSignal();
}

// Stress test that fires many Write calls without waiting between them and
// verifies the Logger thread processes every one without dropping a callback.
TEST(Logger_IT, ConcurrentWrites)
{
    const int NUM_WRITES = 20;
    concurrentWriteCount = 0;
    concurrentWriteTarget = NUM_WRITES;

    Logger::GetInstance().SetCallback(&ConcurrentWriteCb);

    // Fire all writes without waiting — stress the Logger's message queue
    for (int i = 0; i < NUM_WRITES; i++)
        Logger::GetInstance().Write("ConcurrentWrite " + to_string(i));

    // Wait until all NUM_WRITES callbacks have been received
    EXPECT_TRUE(concurrentDoneSignal.WaitForSignal(2000))
        << "Timed out: only " << concurrentWriteCount.load()
        << " of " << NUM_WRITES << " write callbacks received";

    // Every write must have produced exactly one callback
    EXPECT_EQ(concurrentWriteCount.load(), NUM_WRITES);

    Logger::GetInstance().SetCallback(nullptr);
}
```

`ConcurrentWriteCb` uses `atomic<int>` for `concurrentWriteCount` because the callback executes on the Logger thread while the test thread reads the count in the `EXPECT_EQ` assertion. The signal fires exactly once — when the counter reaches the target — so `WaitForSignal` is guaranteed to return as soon as the last callback arrives, with no missed signals and no spurious wake-ups. The descriptive failure message reports how many callbacks were received before the timeout, which is useful for diagnosing load-related issues.

## Integration Test Results
The integration test results are output to the console.

![Integration Test Results](Figure1.jpg)

# Threads
The system has two threads:

1. `Logger`
2. `IntegrationTest`

## Logger Thread
`Logger` runs its own message loop on a `dmq::os::Thread`: a `std::thread` on the desktop, a FreeRTOS task on the boards. Its queue is guarded by a `dmq::Mutex` and a `dmq::ConditionVariable`, and a `dmq::util::Timer` queues a flush every second. Every message goes through `Post()`.

```cpp
void Logger::Post(std::shared_ptr<Msg> msg)
{
    {
        dmq::LockGuard<dmq::Mutex> lock(m_mutex);
        m_queue.push(msg);
    }
    m_cv.notify_one();
}
```

`Logger::DispatchDelegate()` posts the delegate message into `Logger.m_queue`. The delegate library calls this function to invoke a function asynchronously.

```cpp
bool Logger::DispatchDelegate(std::shared_ptr<dmq::DelegateMsg> msg)
{
    if (!m_running)
        return false;

    // Queue the delegate message to the worker thread
    Post(std::make_shared<DelegateMsg>(LOGGER_MSG_DISPATCH_DELEGATE, msg));
    return true;
}
```

The `Logger` thread main loop is shown below. The `LOGGER_MSG_DISPATCH_DELEGATE` case dispatches *all* delegate function invocations onto the `Logger` thread.

```cpp
void Logger::Process()
{
    while (1)
    {
        std::shared_ptr<Msg> msg;
        {
            // Wait for a message to be added to the queue
            dmq::UniqueLock<dmq::Mutex> lk(m_mutex);
            m_cv.wait(lk, [this] { return !m_queue.empty(); });

            msg = m_queue.front();
            m_queue.pop();
        }

        switch (msg->GetId())
        {
        case LOGGER_MSG_WRITE:
        {
            // Cast base pointer to LogMsg
            std::shared_ptr<LogMsg> logMsg = std::static_pointer_cast<LogMsg>(msg);

            // Write log data
            m_logData.Write(logMsg->GetMsg());

            // Notify client of success
            if (m_pLoggerStatusCb)
                m_pLoggerStatusCb("Write success!");
            break;
        }

        case LOGGER_MSG_TIMER:
        {
            // Flush data to storage when timer expires
            bool success = m_logData.Flush();
            if (m_pLoggerStatusCb)
                m_pLoggerStatusCb(success ? "Flush success!" : "Flush failure!");
            break;
        }

#ifdef IT_ENABLE
        case LOGGER_MSG_DISPATCH_DELEGATE:
        {
            // Cast pointer to a DelegateMsg
            std::shared_ptr<DelegateMsg> delegateMsg = std::static_pointer_cast<DelegateMsg>(msg);

            // Get the delegate message base
            auto delegateMsgBase = delegateMsg->GetMsg();

            // Invoke the delegate target function on the target thread context
            delegateMsgBase->GetInvoker()->Invoke(delegateMsgBase);
            break;
        }
#endif

        case LOGGER_MSG_EXIT_THREAD:
            return;

        default:
            ASSERT();
        }
    }
}
```

The production code can utilize any thread implementation. The only requirement is the thread implements `DispatchDelegate()` and calls `Invoke()` on the destination thread, and `IsCurrentThread()`.

```cpp
class IThread
{
public:
    virtual ~IThread() = default;

    /// Enqueues a delegate message for execution on this thread. The target
    /// thread's loop calls `IInvoker::Invoke(msg)` to execute the function.
    /// @return true if the message was successfully enqueued, false otherwise.
    virtual bool DispatchDelegate(std::shared_ptr<DelegateMsg> msg) = 0;

    /// Returns true if the calling thread is this thread.
    virtual bool IsCurrentThread() = 0;
};
```

## IntegrationTest Thread
The `IntegrationTest` thread has-a `Thread` instance which, unlike `Logger`, is designed specifically for delegate-based usage.

```cpp
class Thread : public dmq::IThread
{
public:
    /// Constructor
    Thread(const std::string& threadName);

    /// etc...
```

# Integration Test Runtime
Every platform runs the same program, `RunApp()` in `app/AppMain.cpp`. It includes the integration test code if `IT_ENABLE` is defined.

```cpp
int RunApp(ILogStorage& storage)
{
#ifdef IT_ENABLE
    Logger_IT_ForceLink();

    // Starts the IntegrationTest thread; the tests run 500 ms later
    IntegrationTest::GetInstance();
#endif

    // Instantiate subsystems
    Logger::GetInstance().SetStorage(&storage);

#ifdef IT_ENABLE
    // Drive every dmq::util::Timer, including the one that starts the tests,
    // until they finish. dmq::ThisThread sleeps through the platform's own
    // thread port (std::thread, FreeRTOS, ...).
    while (!IntegrationTest::GetInstance().IsComplete())
    {
        dmq::util::Timer::ProcessTimers();
        dmq::ThisThread::sleep_for(std::chrono::milliseconds(1));
    }
    return IntegrationTest::GetInstance().GetResult();
#else
    return 0;
#endif
}
```

A platform's startup chooses the log storage and calls it. On the desktop that is all `main()` does, and the program's exit code is the test result:

```cpp
int main()
{
    static FileLogStorage storage("LogData.txt");
    return RunApp(storage);
}
```

The integration tests are executed on the `IntegrationTest` thread.

```cpp
void IntegrationTest::Run()
{
    m_timer.Stop();

    // Initialize Google Test
    ::testing::InitGoogleTest();

    // Run all tests and return the result
    int retVal = RUN_ALL_TESTS();

    printf("RUN_ALL_TESTS() return value: %d\n", retVal);

    m_result = retVal;
    m_complete = true;
}
```

Include `IT_Client.h` in any production module that requires integration test support.

# Conclusion
Developing a user-friendly integration testing framework that mirrors the simplicity of unit testing can be challenging. This document outlines a solution that leverages Google Test and DelegateMQ libraries to achieve this goal.

# Portable C/C++ Libraries

Explore [portable-c-cpp-libs](https://github.com/endurodave/portable-c-cpp-libs) for reusable C/C++ components, including state machines, callbacks, threading, memory management, communication, fault handling, testing, and more.
