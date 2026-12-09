// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/loopback_bus.hpp"

#include "aerotest/fault_injector.hpp"

#include <utility>

namespace aerotest {

Status LoopbackBus::open() {
    open_ = true;
    return Status::success();
}

Status LoopbackBus::close() {
    queue_.clear();
    open_ = false;
    return Status::success();
}

Status LoopbackBus::send(const Message& message) {
    if (!open_) {
        return Status::failure(Error::NotOpen, "loopback bus is not open");
    }
    Message copy = message;
    if (const Status valid = copy.validate(); !valid.ok()) {
        return valid;
    }

    const auto now = std::chrono::steady_clock::now();
    if (FaultInjector* injector = fault_injector(); injector != nullptr) {
        const FaultEffect effect = injector->apply_tx(copy);
        if (!effect.ok()) {
            return Status::failure(effect.code, "fault injector rejected frame");
        }
        if (!effect.deliver) {
            return Status::success();
        }
        queue_.push_back(Queued{std::move(copy), now + effect.extra_delay});
        return Status::success();
    }

    queue_.push_back(Queued{std::move(copy), now});
    return Status::success();
}

Status LoopbackBus::receive(Message& out, std::chrono::milliseconds timeout) {
    if (!open_) {
        return Status::failure(Error::NotOpen, "loopback bus is not open");
    }
    if (timeout.count() < 0) {
        return Status::failure(Error::InvalidArgument, "receive timeout must be non-negative");
    }

    const auto now = std::chrono::steady_clock::now();
    if (queue_.empty() || now < queue_.front().ready_at) {
        return Status::failure(Error::Timeout, "no ready frame on loopback bus");
    }

    Message frame = std::move(queue_.front().message);
    queue_.pop_front();
    frame.timestamp = std::chrono::duration_cast<std::chrono::nanoseconds>(now.time_since_epoch());
    out = std::move(frame);
    return Status::success();
}

} // namespace aerotest
