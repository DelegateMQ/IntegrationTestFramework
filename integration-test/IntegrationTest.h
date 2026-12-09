// @see https://github.com/endurodave/IntegrationTestFramework
// David Lafreniere, Oct 2024.

#ifndef _INTEGRATION_TEST_H
#define _INTEGRATION_TEST_H

#include "delegate-mq/DelegateMQ.h"
#include <atomic>

// The IntegrationTest class executes all integration tests created using the 
// Google Test framework on a private internal thread of control. 
class IntegrationTest
{
public:
    /// Get singleton instance of this class
    static IntegrationTest& GetInstance();

    // Return true if integration test is complete
    std::atomic<bool>& IsComplete() { return m_complete; }

    // RUN_ALL_TESTS() return value: 0 if every test passed. Valid once IsComplete().
    int GetResult() const { return m_result; }

private:
    IntegrationTest();
    ~IntegrationTest();

    // Called to run all integration tests
    void Run();

    // The integration test worker thread that executes Google Test
    dmq::os::Thread m_thread;

    // Timer to start integration tests
    dmq::util::Timer m_timer;

    // RAII connection handle for m_timer.OnExpired; auto-disconnects on destruction
    dmq::ScopedConnection m_timerConnection;

    std::atomic<bool> m_complete = false;
    std::atomic<int> m_result = -1;
};

#endif