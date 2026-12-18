// SPDX-FileCopyrightText: 2026 eightscrow
// SPDX-License-Identifier: Apache-2.0
#pragma once

#include <cerrno>
#include <chrono>
#include <climits>
#include <poll.h>
#include <unistd.h>

namespace chagall {

// Owns a sync fence descriptor transferred from a capture request.
class Fence {
public:
    explicit Fence(int ownedFd) : fd_(ownedFd) {}
    Fence(const Fence&) = delete;
    Fence& operator=(const Fence&) = delete;

    Fence(Fence&& other) noexcept : fd_(other.fd_) { other.fd_ = -1; }
    Fence& operator=(Fence&& other) noexcept {
        if (this != &other) {
            reset(-1);
            fd_ = other.fd_;
            other.fd_ = -1;
        }
        return *this;
    }

    ~Fence() { reset(-1); }

    int release() {
        const int out = fd_;
        fd_ = -1;
        return out;
    }

    void reset(int newFd = -1) {
        if (fd_ >= 0) {
            close(fd_);
        }
        fd_ = newFd;
    }

    int get() const { return fd_; }

    // Waits until the fence signals, deadline expires, or cancelFd becomes readable.
    // Closes fd_ on signal; a failed wait leaves ownership with the caller.
    bool wait(std::chrono::steady_clock::time_point deadline, int cancelFd) {
        if (fd_ == -1) return true;
        if (fd_ < 0 || fd_ == cancelFd) return false;
        for (;;) {
            const auto now = std::chrono::steady_clock::now();
            if (now >= deadline) return false;
            const auto leftMs = std::chrono::duration_cast<std::chrono::milliseconds>(
                                    deadline - now)
                                    .count();
            const int timeoutMs =
                leftMs <= 0 ? 1 : (leftMs > INT_MAX ? INT_MAX : static_cast<int>(leftMs));

            pollfd fds[2] = {
                {fd_, POLLIN, 0},
                {cancelFd, POLLIN, 0},
            };
            const nfds_t count = cancelFd >= 0 ? 2 : 1;
            const int rc = poll(fds, count, timeoutMs);
            if (rc < 0 && errno == EINTR) continue;
            if (rc <= 0) return false;
            if (cancelFd >= 0 && fds[1].revents != 0) return false;
            if (fds[0].revents == POLLIN) {
                reset(-1);
                return true;
            }
            return false;
        }
    }

private:
    int fd_;
};

}  // namespace chagall
