// Desktop startup (Windows, Linux): the integration tests on std::thread, the
// log in a file in the working directory. Everything else is shared with the
// embedded platforms: see app/AppMain.cpp.
//
// @see https://github.com/DelegateMQ/IntegrationTestFramework

#include "AppMain.h"
#include "FileLogStorage.h"

int main()
{
    static FileLogStorage storage("LogData.txt");
    return RunApp(storage);
}
