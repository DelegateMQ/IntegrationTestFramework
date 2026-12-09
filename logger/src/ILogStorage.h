#ifndef _I_LOG_STORAGE_H
#define _I_LOG_STORAGE_H

#include <list>
#include <string>

/// @brief Where LogData::Flush() writes the log. Each platform passes one to
/// RunApp(): FileLogStorage where there's a file system, RamLogStorage where
/// there isn't. Called on the Logger thread only.
class ILogStorage
{
public:
    virtual ~ILogStorage() = default;

    /// Append lines to the log.
    /// @param[in] lines - the lines to write, oldest first
    /// @return False if the write failed. The caller keeps the lines and retries
    /// on its next flush.
    virtual bool Write(const std::list<std::string>& lines) = 0;
};

#endif
