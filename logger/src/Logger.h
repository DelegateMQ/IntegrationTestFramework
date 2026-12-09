#ifndef _LOGGER_H
#define _LOGGER_H

#include "LogData.h"
#include "ILogStorage.h"
#include "IT_Client.h"
#include "delegate-mq/DelegateMQ.h"
#include <queue>
#include <memory>
#include <atomic>

class Msg;

/// @brief The Logger subsystem public interface class. Logger runs in its own
/// thread of control: its own message queue and loop.
///
/// Its OS layer is DelegateMQ's portable thread, mutex, condition variable and
/// timer, so the same Logger runs on the desktop (std::thread) and on an RTOS
/// (FreeRTOS tasks). Delegates are used only by the integration tests: under
/// IT_ENABLE the Logger is-a dmq::IThread, so a test can invoke any Logger
/// function on the Logger thread.
class Logger
#ifdef IT_ENABLE
    : public dmq::IThread
#endif
{
public:
    typedef void (*LoggerStatusCb)(const std::string& status);

    /// Get the singleton logger instance
    static Logger& GetInstance();

    /// Write a message to the log. Function call is thread-safe.
    /// @param[in] msg - the message string to write
    void Write(const std::string& msg);

    /// Register to receive a callback when the system mode changes. The callback
    /// will be invoked on the Logger::m_thread context.
    /// @param[in] callbackFunc - a pointer to a callback function
    void SetCallback(LoggerStatusCb callbackFunc)
    {
        m_pLoggerStatusCb = callbackFunc;
    }

    /// Set where the log is flushed to. Call once at startup. The storage must
    /// outlive the Logger.
    void SetStorage(ILogStorage* storage) { m_logData.SetStorage(storage); }

#ifdef IT_ENABLE
    bool DispatchDelegate(std::shared_ptr<dmq::DelegateMsg> msg) override;
    bool IsCurrentThread() override { return m_thread.IsCurrentThread(); }
#endif

private:
IT_PRIVATE_ACCESS :

    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;

    /// Constructor
    Logger();

    /// Destructor
    ~Logger();

    /// Called once to create the worker thread
    /// @return TRUE if thread is created. FALSE otherise.
    bool CreateThread();

    /// Called once at program exit to exit the worker thread
    void ExitThread();

    /// The worker thread's message loop
    void Process();

    /// Called by the flush timer: queues a flush on the worker thread
    void OnFlushTimer();

    /// Add a message to the queue and wake the worker thread
    void Post(std::shared_ptr<Msg> msg);

    /// Class to collect and save log data
    LogData m_logData;

    // Registered client callback function pointer
    LoggerStatusCb m_pLoggerStatusCb = nullptr;

    /// The OS thread (a std::thread or an RTOS task) the message loop runs on
    dmq::os::Thread m_thread;

    /// Flushes the log every second
    dmq::util::Timer m_flushTimer;
    dmq::ScopedConnection m_flushTimerConn;

    std::queue<std::shared_ptr<Msg>> m_queue;
    dmq::Mutex m_mutex;
    dmq::ConditionVariable m_cv;
    std::atomic<bool> m_running{ false };
};

#endif
