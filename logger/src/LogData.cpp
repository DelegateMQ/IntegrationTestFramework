#include "LogData.h"

//----------------------------------------------------------------------------
// Write
//----------------------------------------------------------------------------
void LogData::Write(const std::string& msg)
{
    m_msgData.push_back(msg);
}

//----------------------------------------------------------------------------
// Flush
//----------------------------------------------------------------------------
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
