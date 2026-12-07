/* MSCC stand-in for freedv-backend's audio_spin_mutex.h: a plain spin lock. */
#ifndef MSCC_AUDIO_SPIN_MUTEX_STUB_H
#define MSCC_AUDIO_SPIN_MUTEX_STUB_H
#include <atomic>
#include <thread>
class audio_spin_mutex
{
public:
    void lock() { while (flag_.test_and_set(std::memory_order_acquire)) std::this_thread::yield(); }
    void unlock() { flag_.clear(std::memory_order_release); }
private:
    std::atomic_flag flag_ = ATOMIC_FLAG_INIT;
};
#endif
