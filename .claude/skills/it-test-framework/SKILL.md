---
name: it-test-framework
description: Moving the integration tests from Google Test to another unit test framework (CppUTest, Unity, doctest, Catch2 or any other), or writing and reviewing integration tests for thread safety. Use when asked to port, convert or switch the test framework, add a framework for an MCU build, or write a test that checks results from other threads.
---

# Changing the integration test framework

The full guide is [docs/TEST-FRAMEWORKS.md](../../../docs/TEST-FRAMEWORKS.md): read it before editing. It lists the places the framework touches, the macro mapping for CppUTest, Unity and doctest, and the steps. For a framework it doesn't cover, use the same structure: find that framework's registration, checks, runner, output hook and leak detector, and apply the thread rules below.

## Threads come first

No common unit test framework is built for checks made from several threads, and every integration test here runs the code under test on other threads. Google Test is thread-safe only where `GTEST_IS_THREADSAFE` is defined, and it is not defined in this repository's board builds (arm-none-eabi, ESP32). CppUTest and Unity keep the current test in globals and end a failed test by throwing or `longjmp` to the test thread's stack. A mistake here doesn't fail a test: it crashes, corrupts results, or hangs the run.

Before converting any macro, check every test against these rules, and keep them when writing new tests under any framework:

1. Checks and every other framework call run only on the `IntegrationTest` thread. Callbacks, delegate targets and lambdas on the Logger thread (or any production thread) record values under a `dmq::Mutex` or in an atomic and signal with `SignalThread`; the test thread checks them.
2. No check while holding a lock another thread uses. Copy under the lock, release, check the copy. A failed fatal check `longjmp`s past the `LockGuard` destructor (CppUTest or Unity without exceptions, the STM32 build), the lock stays held, and the next callback blocks the Logger thread for good.
3. Registrations a test gives another thread (callbacks, delegates, `LogData::SetStorage()`, pointers to locals) are removed in the group's teardown, which runs after a failed test, not at the end of the test body, which a fatal check skips. In CppUTest and Unity every check is fatal.
4. Nothing a test started on another thread is still running when the test returns.
5. Tests run one at a time on one thread. No parallel or sharded modes.
6. Leak detectors that count allocations across threads are off (CppUTest: `MemoryLeakWarningPlugin::turnOffNewDeleteOverloads()` and `CPPUTEST_MEM_LEAK_DETECTION_DISABLED`).

## Don't

- Don't add wrapper macros over two frameworks: the tests stay plain code of one framework, and this guide is how they move.
- Don't change the production code (`logger/src/`), `app/` or DelegateMQ to suit a framework. The framework-specific code is in the test files, `integration-test/IT_Util.h`, `IntegrationTest::Run()`, each platform's output hook and the build files.
- Don't turn a skipped test into a passing one: a test the framework can't skip at run time is compiled as ignored (`IGNORE_TEST`, `doctest::skip()`) under the same condition, so it's still reported.
- Don't trust argument order across frameworks: Unity's comparisons take the threshold first (`TEST_ASSERT_LESS_OR_EQUAL_INT(limit, actual)`), CppUTest's equality takes the expected value first.

## Verify before calling it done

1. Desktop build and run (CMake, see the README's Getting Started): the same tests run as before, the same number pass, the same number are skipped or ignored, and the exit code is 0.
2. Make one check fail in each kind of test (a plain check, one after `AsyncInvoke()`, one in a test that registered a callback). Each failure is reported and the run continues and finishes. A hang points to rule 2 or 3, a crash to rule 1. Revert the change afterwards.
3. Each board in `platform/`: build, flash and run per its README; compare flash and RAM with the Google Test build. Some boards' serial adapters need the user's consent before a port is opened: ask before reading a board's console.
4. Update the README's code samples and results, and the guide's mapping table if the framework was new to it.

After editing this skill, copy it to `.agents/skills/it-test-framework/` so other agents read the same text.
