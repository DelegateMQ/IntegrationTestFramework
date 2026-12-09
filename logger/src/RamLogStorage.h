#ifndef _RAM_LOG_STORAGE_H
#define _RAM_LOG_STORAGE_H

#include "ILogStorage.h"
#include <cstddef>
#include <string>

/// @brief Keeps the most recent log text in RAM. For platforms without a file
/// system. When the text would exceed the capacity, the oldest characters are
/// discarded (counted in GetDiscarded()).
class RamLogStorage : public ILogStorage
{
public:
    /// @param[in] capacity - the most text kept, in bytes
    explicit RamLogStorage(size_t capacity) : m_capacity(capacity) { m_text.reserve(capacity); }

    bool Write(const std::list<std::string>& lines) override
    {
        for (const std::string& str : lines)
        {
            m_text += str;
            m_text += '\n';
        }
        if (m_text.size() > m_capacity)
        {
            const size_t excess = m_text.size() - m_capacity;
            m_text.erase(0, excess);
            m_discarded += excess;
        }
        return true;
    }

    /// The log text kept, oldest first
    const std::string& GetText() const { return m_text; }

    /// Characters discarded to stay within the capacity
    size_t GetDiscarded() const { return m_discarded; }

private:
    const size_t m_capacity;
    std::string m_text;
    size_t m_discarded = 0;
};

#endif
