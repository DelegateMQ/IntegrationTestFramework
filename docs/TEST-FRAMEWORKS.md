# Using Another Test Framework

The integration tests use [Google Test](https://github.com/google/googletest). The framework itself doesn't depend on it: DelegateMQ, `AsyncInvoke()`, `SignalThread`, the `IntegrationTest` thread and the code under test work with any unit test framework. This guide is for moving the tests to another one, such as [CppUTest](https://github.com/cpputest/cpputest) or [Unity](https://github.com/ThrowTheSwitch/Unity) for a small MCU, or [doctest](https://github.com/doctest/doctest).

The change is a one-time edit of a few files. Most of it is renaming macros. What takes care is the section on [threads](#threads-the-rules-that-keep-tests-safe): no common unit test framework is designed for checks made from several threads, and an integration test always has several threads running.

An AI coding assistant can make the change with this guide: the repository's skill `it-test-framework` (`.claude/skills/`, copied to `.agents/skills/`) points it here and lists the checks to run afterwards.

## Choosing a Framework

| | Google Test | CppUTest | Unity | doctest |
| :--- | :--- | :--- | :--- | :--- |
| Made for | Desktop C++ | Embedded C and C++ | Embedded C | Desktop C++ |
| Language of the tests | C++ | C++ | C (callable from C++) | C++ |
| Flash on a Cortex-M | ~230 KB with what it pulls in (measured on the STM32F4 build) | Tens of KB | A few KB | Large: built on C++ streams |
| Without exceptions, threads, the C++ library | Builds, but its streams stay | Each can be turned off | Doesn't use them | Exceptions and threads can be turned off |
| Non-fatal checks (test continues) | `EXPECT_*` | None | None | `CHECK*` |
| Mocks | Google Mock | CppUMock | CMock | None |

For a desktop build, any of them works. For an MCU with less than about 512 KB of flash, CppUTest or Unity.

## Where the Framework Touches the Code

Only these places change. The production code (`logger/src/`), `app/`, `SignalThread.h` and DelegateMQ don't.

| Place | What it does with the framework |
| :--- | :--- |
| `logger/it/*_IT.cpp` | The tests: registration macros and checks. |
| `integration-test/IT_Util.h` | Includes `gtest/gtest.h`; `AsyncInvoke()` checks that the call completed with `EXPECT_TRUE`. |
| `integration-test/IntegrationTest.cpp` | `IntegrationTest::Run()` starts the framework (`InitGoogleTest()`, `RUN_ALL_TESTS()`) and stores its result. |
| `app/AppMain.cpp` | `Logger_IT_ForceLink()` keeps the test module in the image. A framework with its own mechanism (CppUTest's `IMPORT_TEST_GROUP`) can use that instead. |
| `platform/*/main.cpp` | Where test output goes on a board (`_write()` to `Serial` on the STM32). Unity and CppUTest have their own output hooks. |
| `CMakeLists.txt`, `platform/*/platformio.ini` | The framework's sources, include paths and options (`GTEST_HAS_*` today). |
| `google-test/` | Google Test's source. Replace it with the new framework's, or fetch it in CMake. |

`IT_Util.h` and `IntegrationTest.cpp` undefine `ASSERT_TRUE` because `port/src/Fault.h` and Google Test both define it. Keep the `#undef` only if the new framework also defines `ASSERT_TRUE`.

## Threads: the Rules That Keep Tests Safe

Each test runs on the `IntegrationTest` thread while the code under test runs on its own threads (the `Logger` thread). Unit test frameworks assume one thread: they keep the current test and its result in global state, and most end a test on a failed check by jumping back to the test thread's stack. A check made on the wrong thread, or at the wrong moment, corrupts results, crashes, or hangs the suite instead of reporting a failure.

What each framework guarantees:

| Framework | Checks from another thread |
| :--- | :--- |
| Google Test | Safe only where `GTEST_IS_THREADSAFE` is defined (pthreads or Windows). **It is off in both board builds of this repository** (arm-none-eabi and the ESP32's toolchain). Where it is on, a fatal `ASSERT_*` on another thread only returns from the function it's in; it doesn't end the test. |
| CppUTest | Not safe. The current test and the result are plain globals (`UtestShell::currentTest_`, `testResult_`). A failed check ends the test by throwing (`CPPUTEST_HAVE_EXCEPTIONS`) or, without exceptions, by `longjmp` to the test thread's stack: from another thread, a crash. The memory leak detector is global too. |
| Unity | Not safe. All state is one global, `Unity`. A failed check `longjmp`s to `Unity.AbortFrame`, which belongs to the test thread. |
| doctest | Checks and logging are safe from threads a test case starts (its FAQ). `REQUIRE` ends the test by throwing on the thread that failed. With `DOCTEST_CONFIG_NO_MULTITHREADING` (needed where the toolchain has no `std::mutex`, like arm-none-eabi) that safety is gone. |

The rules, which hold for every framework:

1. **Check only on the `IntegrationTest` thread.** Callbacks, delegates and functions run on another thread (`LoggerStatusCb()`, a lambda registered on `FlushTimeDelegate`, a target of `AsyncInvoke()`) only record what happened, under a `dmq::Mutex` or in an atomic, and signal with `SignalThread`. The test thread then checks the recorded values. No framework call on another thread: no checks, no `SUCCEED()`, no `ADD_FAILURE()`, no output through the framework.
2. **Never check while holding a lock another thread uses.** Copy the shared values under the lock, release it, then check the copy:

   ```cpp
   vector<string> status;
   {
       LockGuard<Mutex> lock(mtx);
       status = callbackStatus;
   }
   EXPECT_EQ(status.size(), 2);
   ```

   A fatal check that fails ends the test by `longjmp` in CppUTest and Unity without exceptions, the usual MCU setting. `longjmp` skips destructors, so a `LockGuard` in scope never unlocks: the Logger thread blocks on its next callback and the whole run hangs instead of reporting one failure.
3. **Undo a test's registrations in teardown, not at the end of the test body.** A fatal check skips the rest of the body. Anything the test gave another thread must be removed even then: a callback (`Logger::SetCallback()`), a delegate on `FlushTimeDelegate`, a storage passed to `LogData::SetStorage()`, a pointer to a local. Otherwise the other thread keeps calling into a test that has ended, or into its destroyed locals. CppUTest (`TEST_GROUP` `teardown()`), Unity (`tearDown()`) and Google Test (`TEST_F` `TearDown()`) run teardown after a failed test. The current tests clean up at the end of the body, which is enough while their checks are non-fatal; with CppUTest or Unity, every check is fatal, so move the cleanup.
4. **Leave nothing running across tests.** Before a test returns, wait for (or cancel) everything it started on other threads, so a late callback can't land in the next test and be counted there.
5. **Run tests one at a time on one thread.** Don't use a framework's parallel or sharded modes inside the image.
6. **Turn off leak detectors that count allocations across threads.** CppUTest's leak detector sees the Logger thread's and DelegateMQ's allocations during a test and reports them as leaks: call `MemoryLeakWarningPlugin::turnOffNewDeleteOverloads()` before running, and build with `CPPUTEST_MEM_LEAK_DETECTION_DISABLED`.

## Macro Mapping

What the tests use today, with the equivalents. Check the argument order: it differs between frameworks.

| Google Test | CppUTest | Unity (with the fixture add-on) | doctest |
| :--- | :--- | :--- | :--- |
| *(nothing)* | `TEST_GROUP(Logger_IT) {};` once per file, with `setup()`/`teardown()` | `TEST_GROUP(Logger_IT);` `TEST_SETUP(Logger_IT) {}` `TEST_TEAR_DOWN(Logger_IT) {}` | `TEST_SUITE("Logger_IT") { ... }` around the tests |
| `TEST(Logger_IT, Write)` | `TEST(Logger_IT, Write)` | `TEST(Logger_IT, Write)` plus a `RUN_TEST_CASE(Logger_IT, Write);` line in `TEST_GROUP_RUNNER(Logger_IT)` | `TEST_CASE("Write")` |
| `EXPECT_TRUE(c)` | `CHECK_TRUE(c)` (fatal) | `TEST_ASSERT_TRUE(c)` (fatal) | `CHECK(c)` |
| `EXPECT_FALSE(c)` | `CHECK_FALSE(c)` | `TEST_ASSERT_FALSE(c)` | `CHECK_FALSE(c)` |
| `ASSERT_TRUE(c)` | `CHECK_TRUE(c)` | `TEST_ASSERT_TRUE(c)` | `REQUIRE(c)` |
| `EXPECT_EQ(a, b)` on integers | `LONGS_EQUAL(expected, actual)` or `CHECK_EQUAL(expected, actual)` | `TEST_ASSERT_EQUAL_INT(expected, actual)` | `CHECK_EQ(a, b)` |
| `EXPECT_EQ(str, "text")` on `std::string` | `STRCMP_EQUAL("text", str.c_str())` | `TEST_ASSERT_EQUAL_STRING("text", str.c_str())` | `CHECK_EQ(str, "text")` |
| `ASSERT_EQ(a, b)` | as `EXPECT_EQ` | as `EXPECT_EQ` | `REQUIRE_EQ(a, b)` |
| `EXPECT_NE(a, b)` | `CHECK_COMPARE(a, !=, b)` | `TEST_ASSERT_NOT_EQUAL_INT(a, b)` | `CHECK_NE(a, b)` |
| `EXPECT_LE(a, limit)` | `CHECK_COMPARE(a, <=, limit)` | `TEST_ASSERT_LESS_OR_EQUAL_INT(limit, a)`: **threshold first** | `CHECK_LE(a, limit)` |
| `EXPECT_GE(a, low)` | `CHECK_COMPARE(a, >=, low)` | `TEST_ASSERT_GREATER_OR_EQUAL_INT(low, a)`: **threshold first** | `CHECK_GE(a, low)` |
| `EXPECT_TRUE(c) << "text"` | `CHECK_TRUE_TEXT(c, "text")` | `TEST_ASSERT_TRUE_MESSAGE(c, "text")` | `CHECK_MESSAGE(c, "text")` |
| `GTEST_SKIP() << "why"` | No skip at run time: compile the test as `IGNORE_TEST(Logger_IT, Name)` under the same `#if` (reported as ignored) | `TEST_IGNORE_MESSAGE("why")` | No skip at run time: `TEST_CASE("Name" * doctest::skip())` under the same `#if` |
| `FAIL() << "why"` | `FAIL("why")` | `TEST_FAIL_MESSAGE("why")` | `FAIL("why")` |
| `::testing::InitGoogleTest(); RUN_ALL_TESTS()` | `RUN_ALL_TESTS(ac, av)` from `CppUTest/CommandLineTestRunner.h` | `UnityMain(argc, argv, RunAllTests)` with `RUN_TEST_GROUP(Logger_IT)` in `RunAllTests()` | `#define DOCTEST_CONFIG_IMPLEMENT` in one file; `doctest::Context ctx; ctx.run()` |
| Output: `printf`, sent by the platform's `_write()` | `PlatformSpecificPutchar()`, usually `putchar` | `UNITY_OUTPUT_CHAR(c)`, set in `unity_config.h` | `ctx.setCout(&stream)` |
| `Logger_IT_ForceLink()` | `IMPORT_TEST_GROUP(Logger_IT)` in the runner's file, or keep the function | Keep the function: the group runner references the tests | Keep the function (doctest FAQ: tests in a static library) |

All three alternatives return the number of failures from their runner, as `RUN_ALL_TESTS()` does: store it in `m_result` before `m_complete`, as `IntegrationTest::Run()` does now.

Notes per framework:

- **CppUTest**: `CHECK_EQUAL` prints values through `StringFrom()`; with mixed types (`size_t` against an `int` literal) use `LONGS_EQUAL` or `UNSIGNED_LONGS_EQUAL`. `CPPUTEST_HAVE_EXCEPTIONS` decides whether a failure throws or `longjmp`s; STM32duino (the STM32F4 build) compiles with `-fno-exceptions`, so expect `longjmp` there. For an MCU, build its sources with a platform file that fits the target (no `fork()`), and check the choice by building.
- **Unity**: plain C. Test bodies in a `.cpp` file may use C++, but rules 2 and 3 above matter more: every failure `longjmp`s past C++ destructors. The fixture add-on (`extras/fixture`) gives the `TEST_GROUP`/`TEST` form above; plain Unity needs one `setUp()`/`tearDown()` per executable and a generated or hand-written runner.
- **doctest**: `REQUIRE` needs exceptions. Under `-fno-exceptions` (`DOCTEST_CONFIG_NO_EXCEPTIONS`) the `REQUIRE` macros don't exist and `FAIL()` no longer ends the test.

## Steps

1. Read the rules in [Threads](#threads-the-rules-that-keep-tests-safe), then check each test against them before renaming anything: every check on the test thread, none under a lock, cleanup in teardown.
2. Add the framework's sources: CMake (`FetchContent` or a source folder like `google-test/`) and each `platformio.ini` (`build_src_filter`, `-I` paths, the framework's options). Remove the `GTEST_*` flags.
3. Change `IT_Util.h`: the include, and `AsyncInvoke()`'s check.
4. Change `IntegrationTest::Run()`: the runner call, leak detection off where it applies, and the result stored in `m_result`.
5. Convert each `*_IT.cpp` with the table, moving the per-test cleanup into the group's teardown.
6. Route output: the framework's output hook on each board.
7. Update the README's code samples and test results to the new framework.

## Verifying the Change

1. Desktop: build and run. The same tests run, with the same number passing (8 today) and the same number skipped or ignored, and the program's exit code is 0.
2. A deliberate failure: make one check in each kind of test fail (a plain check, one after an `AsyncInvoke()`, one in a test that registers a callback). The run must report each failure, carry on to the next test, and finish. A hang means a check is under a lock or a registration outlived its test; a crash means a check ran on another thread. Revert the change afterwards.
3. Each board: build, flash and run per its README in `platform/`. Compare flash and RAM with the Google Test build (`pio run` prints both).
