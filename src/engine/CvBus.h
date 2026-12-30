// Virtual CV cables between instances (plugins, FX, standalone apps) through shared memory.
#pragma once
#include <atomic>
#include <cstdint>
class CvBus
{
public:
    static constexpr int channels = 64, ringSize = 16384, blockSize = 16;
    static CvBus& get();
    void send (int channel, const int32_t* block);
    // state[4]: read position, idle blocks, last value, synced. Holds the last value for 0.25 s after the sender stops, then returns to 0.
    void receive (int64_t* state, int channel, int32_t* block);
    bool isShared() const { return shared; }
private:
    CvBus();
    struct Channel { std::atomic<uint64_t> written; std::atomic<int32_t> ring[ringSize]; };
    static_assert (std::atomic<uint64_t>::is_always_lock_free && std::atomic<int32_t>::is_always_lock_free);
    Channel* data = nullptr; bool shared = false;
};
