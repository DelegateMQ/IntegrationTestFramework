#include "FileLogStorage.h"
#include <fstream>

//----------------------------------------------------------------------------
// Write
//----------------------------------------------------------------------------
bool FileLogStorage::Write(const std::list<std::string>& lines)
{
    std::ofstream logFile(m_path, std::ios::app);
    if (!logFile.is_open())
        return false;

    for (const std::string& str : lines)
        logFile << str << '\n';

    logFile.close();
    return !logFile.fail();
}
