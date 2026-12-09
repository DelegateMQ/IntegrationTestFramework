#ifndef _LOG_DATA_H
#define _LOG_DATA_H

#include <string>
#include <list>
#include <atomic>
#include <chrono>
#include "ILogStorage.h"
#include "IT_Client.h"

/// @brief LogData stores log data strings. LogData is not thread-safe. Must only
/// be called on the Logger thread of control.
class LogData
{
public:
#ifdef IT_ENABLE
    dmq::MulticastDelegateSafe<void(std::chrono::milliseconds)> FlushTimeDelegate;
#endif

    LogData() {}
    ~LogData() { m_msgData.clear(); }

    /// Write log data
    /// @param[in] msg - data to log
    void Write(const std::string& msg);

    /// Flush log data to storage. On failure the data is kept for the next flush.
    /// @return True if success. False if the write failed or no storage is set.
    bool Flush();

    /// Set where Flush() writes. The storage must outlive this object.
    void SetStorage(ILogStorage* storage) { m_storage = storage; }
    ILogStorage* GetStorage() const { return m_storage; }

private:
    IT_PRIVATE_ACCESS :

    /// List to hold log data messages
    std::list<std::string> m_msgData;

    /// Where Flush() writes (set once at startup, before the Logger thread flushes)
    std::atomic<ILogStorage*> m_storage{ nullptr };
};

#endif
