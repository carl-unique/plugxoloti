// The parts of the board's operating system that modules use: SD-card files (FatFS) and worker threads (ChibiOS).
#pragma once
#include <juce_core/juce_core.h>
#include <atomic>
#include <memory>
#include <semaphore>
#include <thread>
#include "Runtime.h"

struct HostThread
{
    std::atomic<bool> stop { false }, done { false }; std::counting_semaphore<1 << 20> event { 0 }; std::thread th;
    int32_t (*fn) (void*) = nullptr; void* arg = nullptr; HostContext ctx;
    bool finish (int ms);      // asks the thread to end; false if it did not end in time
};

namespace HostOS
{
    // The folder that stands in for the SD card. Modules can only reach files inside it. Unset = "no card inserted".
    void setSdCard (const juce::File& folder);
    juce::File resolve (const char* path);        // invalid File if the path would leave the card
    void addSymbols (std::unordered_map<std::string, void*>&);
}
