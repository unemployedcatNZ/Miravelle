#pragma once

#include "miravelle/shared/Log.h"

#include <chrono>
#include <condition_variable>
#include <deque>
#include <functional>
#include <future>
#include <mutex>
#include <thread>

namespace mv {

// Single producer. Only the worker executes file operations. The world thread
// owns acknowledgements, including completed work that has not yet been polled.
class JournalWriter {
public:
    using Clock = std::chrono::steady_clock;
    using Reply = std::function<void(bool)>;
    static constexpr std::size_t kCapacity = 128;

    JournalWriter() : m_thread([this] { Run(); }) {}
    ~JournalWriter()
    {
        {
            std::lock_guard lock(m_mutex);
            m_stopping = true;
        }
        m_ready.notify_one();
        m_thread.join(); // finish writes even if the owner abandons its callbacks
    }

    // Replies must not enqueue work or invalidate the caller's iterators.
    void Post(std::function<bool()> work, Reply reply = {})
    {
        if (Pending() == kCapacity) {
            ++m_pressure;
            Receive();
        }
        std::packaged_task<bool()> job(std::move(work));
        m_pending.push_back({Clock::now(), job.get_future(), std::move(reply)});
        {
            std::lock_guard lock(m_mutex);
            m_jobs.push_back(std::move(job));
        }
        m_ready.notify_one();
    }

    void Poll()
    {
        while (!m_pending.empty() && m_pending.front().result.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            Receive();
    }

    void Drain()
    {
        while (!m_pending.empty()) Receive();
    }

    std::size_t Pending() const { return m_pending.size(); }
    std::size_t Pressure() const { return m_pressure; }
    double OldestSeconds() const
    {
        return m_pending.empty() ? 0 : std::chrono::duration<double>(Clock::now() - m_pending.front().since).count();
    }

private:
    struct PendingJob {
        Clock::time_point since;
        std::future<bool> result;
        Reply reply;
    };

    void Receive()
    {
        auto& front = m_pending.front();
        bool ok = false;
        try {
            ok = front.result.get();
        } catch (const std::exception& e) {
            MV_ERROR("Journal operation failed: {}", e.what());
        }
        if (front.reply) front.reply(ok);
        m_pending.pop_front();
    }

    void Run()
    {
        for (;;) {
            std::unique_lock lock(m_mutex);
            m_ready.wait(lock, [this] { return m_stopping || !m_jobs.empty(); });
            if (m_jobs.empty()) return;
            auto job = std::move(m_jobs.front());
            m_jobs.pop_front();
            lock.unlock();
            job();
        }
    }

    std::deque<PendingJob> m_pending;
    std::size_t m_pressure = 0;
    std::mutex m_mutex;
    std::condition_variable m_ready;
    std::deque<std::packaged_task<bool()>> m_jobs;
    bool m_stopping = false;
    std::thread m_thread;
};

} // namespace mv
