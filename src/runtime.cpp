#include "runtime.hpp"

namespace edge {

EdgeRuntime::EdgeRuntime()
    : thread_pool_(nullptr)
    , reactor_(nullptr)
    , task_pool_(nullptr)
    , initialized_(false)
{}

EdgeRuntime::~EdgeRuntime() {
    stop();
}

bool EdgeRuntime::init(const Config& config) {
    if (initialized_) {
        return false;
    }

    task_pool_.reset(new TaskPool(config.task_pool_size));
    thread_pool_.reset(new ThreadPool(config.thread_pool_size));
    reactor_.reset(new Reactor());

    initialized_ = true;
    return true;
}

void EdgeRuntime::start() {
    if (!initialized_) return;
    if (reactor_thread_.joinable()) return;

    reactor_thread_ = std::thread([this]() {
        reactor_->run();
    });
}

void EdgeRuntime::stop() {
    if (!initialized_) return;

    if (reactor_) {
        reactor_->stop();
    }

    if (reactor_thread_.joinable()) {
        reactor_thread_.join();
    }

    if (thread_pool_) {
        thread_pool_->shutdown();
    }

    initialized_ = false;
}

bool EdgeRuntime::post(std::function<void()> task) {
    if (!initialized_ || !task) {
        return false;
    }

    // 从 TaskPool 分配任务对象，避免 new/delete
    Task* t = task_pool_->allocate(0, std::move(task));
    if (!t) {
        return false; // 池耗尽
    }

    // 包装执行逻辑：执行用户回调后，自动归还 Task 到内存池
    bool ok = thread_pool_->submit([this, t]() {
        if (t->callback) {
            t->callback();
        }
        task_pool_->deallocate(t);
    });

    if (!ok) {
        task_pool_->deallocate(t);
        return false;
    }
    return true;
}

uint64_t EdgeRuntime::schedule_once(std::chrono::milliseconds delay, std::function<void()> callback) {
    if (!initialized_) return 0;
    return reactor_->schedule_once(delay, std::move(callback));
}

uint64_t EdgeRuntime::schedule_periodic(std::chrono::milliseconds interval, std::function<void()> callback) {
    if (!initialized_) return 0;
    return reactor_->schedule_periodic(interval, std::move(callback));
}

bool EdgeRuntime::cancel_timer(uint64_t id) {
    if (!initialized_) return false;
    return reactor_->cancel_timer(id);
}

bool EdgeRuntime::register_socket(int fd, uint32_t events, std::function<void(uint32_t)> callback) {
    if (!initialized_) return false;
    return reactor_->add_fd(fd, events, std::move(callback));
}

bool EdgeRuntime::unregister_socket(int fd) {
    if (!initialized_) return false;
    return reactor_->remove_fd(fd);
}

} // namespace edge