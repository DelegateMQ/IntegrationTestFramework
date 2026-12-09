// @see https://github.com/DelegateMQ/IntegrationTestFramework

#ifndef _APP_MAIN_H
#define _APP_MAIN_H

#include "ILogStorage.h"

/// The program, the same on every platform. A platform's startup code
/// (platform/<name>/main.cpp) only sets up its hardware (console, file system,
/// RTOS), picks where the log is stored, and calls RunApp() from a thread or task.
///
/// Creates the subsystems and, in an integration test build (IT_ENABLE), the
/// IntegrationTest framework, which runs every linked test on its own thread.
/// The calling thread drives dmq::util::Timer::ProcessTimers() until the tests
/// finish.
///
/// @param[in] storage - where the Logger flushes the log: a FileLogStorage on a
/// platform with a file system, a RamLogStorage without one. Must outlive the
/// program.
/// @return RUN_ALL_TESTS()'s result, 0 if every test passed (0 in a build
/// without IT_ENABLE).
int RunApp(ILogStorage& storage);

#endif
