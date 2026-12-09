#ifndef _FILE_LOG_STORAGE_H
#define _FILE_LOG_STORAGE_H

#include "ILogStorage.h"
#include <string>

/// @brief Appends the log to a file. For platforms with a file system: the
/// desktop, or an MCU with one mounted (LittleFS, FAT).
class FileLogStorage : public ILogStorage
{
public:
    /// @param[in] path - the log file, e.g. "LogData.txt", or a full path such
    /// as "/littlefs/LogData.txt" where there's no current directory
    explicit FileLogStorage(const std::string& path) : m_path(path) {}

    bool Write(const std::list<std::string>& lines) override;

    const std::string& GetPath() const { return m_path; }

private:
    const std::string m_path;
};

#endif
