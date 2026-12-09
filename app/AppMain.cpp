// @see https://github.com/DelegateMQ/IntegrationTestFramework
//
// The integration test framework relies upon two external libraries.
//
// Google Test:
// https://github.com/google/googletest
//
// DelegateMQ (asynchronous delegates):
// https://github.com/DelegateMQ/DelegateMQ
//
// Logger is the hypothetical production subsystem under test. Code marked within
// IT_ENABLE conditional compile is the code necessary to support integration
// testing of the production code.

#include "AppMain.h"
#include "Logger.h"
#include "delegate-mq/DelegateMQ.h"
#include <chrono>

#ifdef IT_ENABLE
#include "IntegrationTest.h"

// Defined in each test module: referencing it keeps the module's tests in the
// image (the linker would drop a static library object nothing references)
extern void Logger_IT_ForceLink();
#endif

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
