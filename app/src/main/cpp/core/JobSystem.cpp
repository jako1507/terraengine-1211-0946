#include "core/JobSystem.h"
#include "core/Logger.h"
#include <algorithm>

namespace terra {
void JobSystem::init(unsigned threads) {
    if (!workers_.empty()) return;
    cores_ = std::thread::hardware_concurrency();
    if (cores_ == 0) cores_ = 4;
    unsigned n = threads ? threads : (cores_ > 1 ? cores_ - 1 : 1);
    stop_ = false;
    workers_.reserve(n);
    for (unsigned i = 0; i < n; ++i) workers_.emplace_back([this] { loop(); });
    LOGI("JobSystem: %u apparat yadrosi -> %u worker + 1 main = %u oqim", cores_, n, n + 1);
}

void JobSystem::shutdown() {
    {
        std::unique_lock<std::mutex> lk(m_);
        if (workers_.empty()) return;
        stop_ = true;
    }
    cv_.notify_all();
    for (auto& t : workers_) if (t.joinable()) t.join();
    workers_.clear();
    std::unique_lock<std::mutex> lk(m_);
    q_.clear(); pending_ = 0;
}

void JobSystem::submit(Job j) {
    {
        std::unique_lock<std::mutex> lk(m_);
        q_.push_back(std::move(j));
        ++pending_;
    }
    cv_.notify_one();
}

void JobSystem::wait() {
    std::unique_lock<std::mutex> lk(m_);
    done_.wait(lk, [this] { return pending_ == 0; });
}

void JobSystem::loop() {
    for (;;) {
        Job j;
        {
            std::unique_lock<std::mutex> lk(m_);
            cv_.wait(lk, [this] { return stop_ || !q_.empty(); });
            if (stop_ && q_.empty()) return;
            j = std::move(q_.front());
            q_.pop_front();
        }
        j();
        {
            std::unique_lock<std::mutex> lk(m_);
            if (--pending_ == 0) done_.notify_all();
        }
    }
}

void JobSystem::parallelFor(int count, int grain, const std::function<void(int, int)>& fn) {
    if (count <= 0) return;
    if (grain < 1) grain = 1;
    int tasks = (count + grain - 1) / grain;
    if (tasks <= 1 || workers_.empty()) { fn(0, count); return; }
    std::atomic<int> next{0};
    auto runner = [&] {
        for (;;) {
            int i = next.fetch_add(1, std::memory_order_relaxed);
            if (i >= tasks) break;
            int b = i * grain;
            int e = std::min(count, b + grain);
            fn(b, e);
        }
    };
    unsigned helpers = std::min<unsigned>(static_cast<unsigned>(tasks - 1), static_cast<unsigned>(workers_.size()));
    for (unsigned i = 0; i < helpers; ++i) submit(runner);
    runner();
    wait();
}
}
