// ESP32-S3-DevKitC-1 startup (Arduino-ESP32 on ESP-IDF's FreeRTOS): the
// integration tests on the board. Only the board's setup is here; the program
// is shared with every platform: see app/AppMain.cpp.
//
// Results print on the serial console (the "UART" port, 115200), ending with
// "RUN_ALL_TESTS() return value: 0" when every test passed.
//
// @see https://github.com/DelegateMQ/IntegrationTestFramework

#include <Arduino.h>
#include <LittleFS.h>
#include <cstdio>

#include "AppMain.h"
#include "FileLogStorage.h"

void setup()
{
    Serial.begin(115200);
    printf("\nIntegration Test Framework on %s, %d cores\n", ESP.getChipModel(), ESP.getChipCores());

    // The log goes to a file on LittleFS. Format it on the first boot; start
    // each run with an empty log.
    static FileLogStorage storage("/littlefs/LogData.txt");
    if (!LittleFS.begin(true))
        printf("LittleFS mount failed: Flush() tests will fail\n");
    std::remove(storage.GetPath().c_str());     // fails quietly when there's no file yet

    // Runs the tests on setup()'s task (Arduino's loopTask) until they finish
    const int result = RunApp(storage);
    printf("Integration tests complete: %s\n", result == 0 ? "PASSED" : "FAILED");
}

void loop()
{
    delay(1000);
}
