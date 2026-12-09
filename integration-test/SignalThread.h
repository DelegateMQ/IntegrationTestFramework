#ifndef _SIGNAL_THREAD_H
#define _SIGNAL_THREAD_H

#include "delegate-mq/DelegateMQ.h"
#include <chrono>

// The SignalThread class provides a mechanism for threads to wait for a signal with a timeout.
// It allows one thread to signal another thread, which can either wait for the signal or timeout
// if the signal is not set within a specified duration.
//
// Built on DelegateMQ's portable mutex and condition variable, so it works on
// every platform DelegateMQ supports (std::thread, FreeRTOS, ...). One thread
// waits at a time.
class SignalThread
{
public:
    // Constructor initializes the signal to false
    SignalThread() : m_signalSet(false) {}

    // This function waits for the signal for a maximum of milliseconds. It
    // returns true if the signal was set within the timeout, false otherwise.
    // @param[in] ms - milliseconds to wait for signal
    // @return Returns true if signalled, false otherwise.
    bool WaitForSignal(int ms)
    {
        dmq::UniqueLock<dmq::Mutex> lock(m_mutex);

        // Wait until the signal is set or the timeout expires
        if (m_cv.wait_for(lock, std::chrono::milliseconds(ms), [this] { return m_signalSet; }))
        {
            // Reset the signal
            m_signalSet = false;

            // Signal was set within the timeout
            return true;
        }
        else
        {
            // Timeout expired
            return false;
        }
    }

    // This function sets the signal and notifies the waiting thread.
    void SetSignal()
    {
        {
            dmq::LockGuard<dmq::Mutex> lock(m_mutex);
            m_signalSet = true;
        }
        m_cv.notify_one();
    }

private:
    dmq::Mutex m_mutex;
    dmq::ConditionVariable m_cv;
    bool m_signalSet; // Shared state to indicate if the signal was set
};

#endif
