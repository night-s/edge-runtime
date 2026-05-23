#include "reactor.hpp"
#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <sys/eventfd.h>
#include <unistd.h>
#include <cstring>
#include <stdexcept>

namespace edge {

Reactor::Reactor()
    : epoll_fd_(-1)
    , timer_fd_(-1)
    , event_fd_(-1)
    , stop_flag_(false)
{
    epoll_fd_ = epoll_create1(EPOLL_CLOEXEC);
    if (epoll_fd_ < 0) {
        throw std::runtime_error("epoll_create1 failed");
    }

    timer_fd_ = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (timer_fd_ < 0) {
        close(epoll_fd_);
        throw std::runtime_error("timerfd_create failed");
    }

    event_fd_ = eventfd(0, EFD_NONBLOCK | EFD_CLOEXEC);
    if (event_fd_ < 0) {
        close(timer_fd_);
        close(epoll_fd_);
        throw std::runtime_error("eventfd_create failed");
    }

    struct epoll_event ev;
    std::memset(&ev, 0, sizeof(ev));
    ev.events = EPOLLIN;
    ev.data.fd = timer_fd_;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, timer_fd_, &ev) < 0) {
        throw std::runtime_error("epoll_ctl add timerfd failed");
    }

    std::memset(&ev, 0, sizeof(ev));
    ev.events = EPOLLIN;
    ev.data.fd = event_fd_;
    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, event_fd_, &ev) < 0) {
        throw std::runtime_error("epoll_ctl add eventfd failed");
    }
}

Reactor::~Reactor() {
    if (event_fd_ >= 0) close(event_fd_);
    if (timer_fd_ >= 0) close(timer_fd_);
    if (epoll_fd_ >= 0) close(epoll_fd_);
}

bool Reactor::add_fd(int fd, uint32_t events, std::function<void(uint32_t)> callback) {
    struct epoll_event ev;
    std::memset(&ev, 0, sizeof(ev));
    ev.events = events;
    ev.data.fd = fd;

    if (epoll_ctl(epoll_fd_, EPOLL_CTL_ADD, fd, &ev) < 0) {
        return false;
    }

    std::lock_guard<std::mutex> lock(fd_mutex_);
    fd_contexts_[fd] = {fd, std::move(callback)};
    return true;
}

bool Reactor::remove_fd(int fd) {
    epoll_ctl(epoll_fd_, EPOLL_CTL_DEL, fd, nullptr);
    
    std::lock_guard<std::mutex> lock(fd_mutex_);
    fd_contexts_.erase(fd);
    return true;
}

uint64_t Reactor::schedule_once(std::chrono::milliseconds delay, std::function<void()> callback) {
    uint64_t id = scheduler_.schedule_once(delay, std::move(callback));
    update_timerfd();
    return id;
}

uint64_t Reactor::schedule_periodic(std::chrono::milliseconds interval, std::function<void()> callback) {
    uint64_t id = scheduler_.schedule_periodic(interval, std::move(callback));
    update_timerfd();
    return id;
}

bool Reactor::cancel_timer(uint64_t id) {
    bool ok = scheduler_.cancel(id);
    if (ok) {
        update_timerfd();
    }
    return ok;
}

void Reactor::run() {
    stop_flag_ = false;
    const int MAX_EVENTS = 64;
    struct epoll_event events[MAX_EVENTS];

    while (!stop_flag_) {
        auto next = scheduler_.next_expiry();
        int timeout_ms = -1;

        if (next != std::chrono::steady_clock::time_point::max()) {
            auto now = std::chrono::steady_clock::now();
            if (next <= now) {
                timeout_ms = 0;
            } else {
                timeout_ms = static_cast<int>(
                    std::chrono::duration_cast<std::chrono::milliseconds>(next - now).count());
                if (timeout_ms < 0) timeout_ms = 0;
            }
        }

        int nfds = epoll_wait(epoll_fd_, events, MAX_EVENTS, timeout_ms);
        if (nfds < 0) {
            if (errno == EINTR) continue;
            break;
        }

        for (int i = 0; i < nfds; ++i) {
            int fd = events[i].data.fd;
            uint32_t ev = events[i].events;

            if (fd == timer_fd_) {
                handle_timer_event();
            } else if (fd == event_fd_) {
                uint64_t u;
                ssize_t s = read(event_fd_, &u, sizeof(u));
                (void)s;
                // 唤醒事件：继续循环，若 stop_flag_ 为 true 则退出
            } else {
                std::function<void(uint32_t)> cb;
                {
                    std::lock_guard<std::mutex> lock(fd_mutex_);
                    auto it = fd_contexts_.find(fd);
                    if (it != fd_contexts_.end()) {
                        cb = it->second.callback;
                    }
                }
                if (cb) {
                    cb(ev);
                }
            }
        }

        // epoll_wait 超时返回时，也检查定时器
        if (nfds == 0) {
            handle_timer_event();
        }
    }
}

void Reactor::stop() {
    stop_flag_ = true;
    wakeup_epoll();
}

void Reactor::update_timerfd() {
    struct itimerspec its;
    std::memset(&its, 0, sizeof(its));

    auto next = scheduler_.next_expiry();
    if (next == std::chrono::steady_clock::time_point::max()) {
        timerfd_settime(timer_fd_, 0, &its, nullptr); // disarm
    } else {
        auto now = std::chrono::steady_clock::now();
        if (next <= now) {
            its.it_value.tv_sec = 0;
            its.it_value.tv_nsec = 1; // 立即到期
        } else {
            auto diff = next - now;
            auto sec = std::chrono::duration_cast<std::chrono::seconds>(diff);
            auto nsec = std::chrono::duration_cast<std::chrono::nanoseconds>(diff - sec);
            its.it_value.tv_sec = static_cast<time_t>(sec.count());
            its.it_value.tv_nsec = static_cast<long>(nsec.count());
        }
        timerfd_settime(timer_fd_, 0, &its, nullptr);
    }

    // 唤醒 epoll_wait，让它用新的超时时间重新进入阻塞
    wakeup_epoll();
}

void Reactor::handle_timer_event() {
    uint64_t expirations;
    ssize_t s = read(timer_fd_, &expirations, sizeof(expirations));
    (void)s; // timerfd 非阻塞，忽略返回值

    auto now = std::chrono::steady_clock::now();
    auto callbacks = scheduler_.poll(now);

    for (auto& cb : callbacks) {
        if (cb) cb();
    }

    update_timerfd();
}

void Reactor::wakeup_epoll() {
    uint64_t u = 1;
    ssize_t s = write(event_fd_, &u, sizeof(u));
    (void)s;
}

} // namespace edge