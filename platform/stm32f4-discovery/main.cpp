// STM32F4 Discovery startup: the integration tests on FreeRTOS (STM32duino
// FreeRTOS), the log in RAM (the board has no file system), output on Serial
// (USART6). Everything else is shared with the other platforms: see
// app/AppMain.cpp.
//
// @see https://github.com/DelegateMQ/IntegrationTestFramework

#include <Arduino.h>
#include <STM32FreeRTOS.h>
#include <cstdio>
#include <sys/time.h>

#include "AppMain.h"
#include "RamLogStorage.h"

// printf() and Google Test's output go to Serial. Replaces the core's weak
// _write(), which doesn't use Serial.
extern "C" int _write(int file, char* ptr, int len)
{
    (void)file;
    return static_cast<int>(Serial.write(reinterpret_cast<const uint8_t*>(ptr), len));
}

// Time since reset for std::chrono::system_clock, which Google Test uses to
// time each test. The core has no _gettimeofday(); there's no real-time clock
// setting here, so the "date" is the uptime.
extern "C" int _gettimeofday(struct timeval* tv, void* tz)
{
    (void)tz;
    if (tv != nullptr)
    {
        const uint32_t ms = millis();
        tv->tv_sec = ms / 1000;
        tv->tv_usec = (ms % 1000) * 1000;
    }
    return 0;
}

// The log, kept in RAM. Flush() appends to it; the oldest text is discarded
// past 4 KB.
static RamLogStorage storage(4096);

// Runs the program on a FreeRTOS task: STM32duino doesn't start the scheduler,
// and DelegateMQ's threads are tasks.
static void AppTask(void*)
{
    const int result = RunApp(storage);
    printf("Log: %u bytes kept, %u discarded\n",
        static_cast<unsigned>(storage.GetText().size()), static_cast<unsigned>(storage.GetDiscarded()));
    printf("Integration tests complete: %s\n", result == 0 ? "PASSED" : "FAILED");

    for (;;)
        vTaskDelay(pdMS_TO_TICKS(1000));
}

void setup()
{
    Serial.begin(115200);
    setvbuf(stdout, nullptr, _IONBF, 0);    // each printf() goes out at once
    printf("\nIntegration Test Framework on STM32F407VG, %lu MHz\n",
        static_cast<unsigned long>(SystemCoreClock / 1000000));

    // Below DelegateMQ's threads (configMAX_PRIORITIES - 2): this task only
    // drives the timers. Stack in words.
    xTaskCreate(AppTask, "App", 2048, nullptr, tskIDLE_PRIORITY + 1, nullptr);
    vTaskStartScheduler();  // doesn't return
}

void loop()
{
}
