#pragma once
#include <atomic>

// Cooperative cancellation flag shared by every stage of the pipeline
// (Module 4's pattern). std::atomic<bool> guarantees that the write made by
// the GUI thread when the user presses "Stop" is visible without data races
// to whoever reads it from another thread -- but by itself it does not
// protect against a thread stuck inside a QWaitCondition: that's a
// different problem, solved by FrameBuffer::close() (see this module's
// second article).
class CancellationFlag {
public:
    void requestStop() { m_stop.store(true, std::memory_order_release); }
    bool requested() const { return m_stop.load(std::memory_order_acquire); }
    void reset() { m_stop.store(false, std::memory_order_release); }

private:
    std::atomic<bool> m_stop{false};
};
