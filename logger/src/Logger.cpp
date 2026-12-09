#include "Logger.h"
#include "Fault.h"

using namespace std;

// Worker thread message ID's
#define LOGGER_MSG_WRITE				1
#define LOGGER_MSG_EXIT_THREAD			2
#define LOGGER_MSG_TIMER				3
#define LOGGER_MSG_DISPATCH_DELEGATE	4

// Base class for all thread queue messages
class Msg
{
public:
    Msg(int id) : m_id(id) {}
    virtual ~Msg() = default;
    int GetId() const { return m_id; }

private:
    const int m_id;
};

// Log message sent through worker thread message queue
class LogMsg : public Msg
{
public:
    LogMsg(int id, const std::string& data) : Msg(id), m_data(data) {}
    const std::string& GetMsg() { return m_data; }

private:
    const std::string m_data;
};

#ifdef IT_ENABLE
// Delegate message sent through worker thread message queue
class DelegateMsg : public Msg
{
public:
    DelegateMsg(int id, std::shared_ptr<dmq::DelegateMsg> data) : Msg(id), m_data(data) {}
    std::shared_ptr<dmq::DelegateMsg> GetMsg() { return m_data; }

private:
    std::shared_ptr<dmq::DelegateMsg> m_data;
};
#endif

//----------------------------------------------------------------------------
// GetInstance
//----------------------------------------------------------------------------
Logger& Logger::GetInstance()
{
    static Logger instance;
    return instance;
}

//----------------------------------------------------------------------------
// Logger
//----------------------------------------------------------------------------
Logger::Logger() : m_thread("LoggerThread")
{
    CreateThread();
}

//----------------------------------------------------------------------------
// ~Logger
//----------------------------------------------------------------------------
Logger::~Logger()
{
    ExitThread();
}

//----------------------------------------------------------------------------
// Post
//----------------------------------------------------------------------------
void Logger::Post(std::shared_ptr<Msg> msg)
{
    {
        dmq::LockGuard<dmq::Mutex> lock(m_mutex);
        m_queue.push(msg);
    }
    m_cv.notify_one();
}

//----------------------------------------------------------------------------
// Write
//----------------------------------------------------------------------------
void Logger::Write(const std::string& msg)
{
    ASSERT_TRUE(m_running);

    // Create a write log message and queue it to the worker thread
    Post(std::make_shared<LogMsg>(LOGGER_MSG_WRITE, msg));
}

//----------------------------------------------------------------------------
// CreateThread
//----------------------------------------------------------------------------
bool Logger::CreateThread()
{
    if (m_running)
        return true;

    // The worker thread runs the message loop, Process(), until ExitThread()
    if (!m_thread.CreateThread())
        return false;
    m_running = true;
    dmq::MakeDelegate(this, &Logger::Process, m_thread)();

    // Flush the log every second. A synchronous delegate: OnFlushTimer() runs on
    // the thread that calls Timer::ProcessTimers() and only queues a message,
    // because the worker thread is busy in Process() and can't take delegates.
    m_flushTimerConn = m_flushTimer.OnExpired.Connect(dmq::MakeDelegate(this, &Logger::OnFlushTimer));
    m_flushTimer.Start(std::chrono::milliseconds(1000));
    return true;
}

//----------------------------------------------------------------------------
// ExitThread
//----------------------------------------------------------------------------
void Logger::ExitThread()
{
    if (!m_running)
        return;

    m_flushTimer.Stop();
    m_flushTimerConn.Disconnect();

    // Process() returns on the exit message, then the thread exits
    Post(std::make_shared<Msg>(LOGGER_MSG_EXIT_THREAD));
    m_thread.ExitThread();
    m_running = false;
}

//----------------------------------------------------------------------------
// DispatchDelegate
//----------------------------------------------------------------------------
#ifdef IT_ENABLE
bool Logger::DispatchDelegate(std::shared_ptr<dmq::DelegateMsg> msg)
{
    if (!m_running)
        return false;

    // Queue the delegate message to the worker thread
    Post(std::make_shared<DelegateMsg>(LOGGER_MSG_DISPATCH_DELEGATE, msg));
    return true;
}
#endif

//----------------------------------------------------------------------------
// OnFlushTimer
//----------------------------------------------------------------------------
void Logger::OnFlushTimer()
{
    Post(std::make_shared<Msg>(LOGGER_MSG_TIMER));
}

//----------------------------------------------------------------------------
// Process
//----------------------------------------------------------------------------
void Logger::Process()
{
#ifdef IT_ENABLE
    // dmq::ThisThread::GetCurrent() is the Logger while its loop runs
    dmq::CurrentThreadScope currentThread(this);

    {
        // Tests might check for memory leaks. std::queue on first push allocates memory.
        // If the first push is done during a test, it could trigger a memory leak failure.
        // Put a dummy message in queue before tests starts to resolve.
        dmq::LockGuard<dmq::Mutex> lock(m_mutex);
        auto m = std::make_shared<Msg>(0);
        m_queue.push(m);
        m_queue.pop();
    }
#endif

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
            if (success)
            {
                // Notify client of success
                if (m_pLoggerStatusCb)
                    m_pLoggerStatusCb("Flush success!");
            }
            else
            {
                // Notify client of failure
                if (m_pLoggerStatusCb)
                    m_pLoggerStatusCb("Flush failure!");
            }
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
