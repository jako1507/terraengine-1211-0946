#pragma once
#include <atomic>
#include <condition_variable>
#include <deque>
#include <functional>
#include <mutex>
#include <thread>
#include <vector>

namespace terra {
class JobSystem {
public:
    using Job = std::function<void()>;
    static JobSystem& get() { static JobSystem s; return s; }
    JobSystem() = default;
    ~JobSystem() { shutdown(); }
    JobSystem(const JobSystem&) = delete;
    JobSystem& operator=(const JobSystem&) = delete;

    void init(unsigned threads = 0);
    void shutdown();
    unsigned workerCount() const { return static_cast<unsigned>(workers_.size()); }
    unsigned coreCount() const { return cores_; }
    void submit(Job j);
    void wait();
    void parallelFor(int count, int grain, const std::function<void(int, int)>& fn);
private:
    void loop();
    std::vector<std::thread> workers_;
    std::deque<Job> q_;
    std::mutex m_;
    std::condition_variable cv_, done_;
    int pending_ = 0;
    bool stop_ = false;
    unsigned cores_ = 1;
};
}
