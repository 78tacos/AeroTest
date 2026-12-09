// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/socketcan_bus.hpp"

#include "aerotest/bus_monitor.hpp"

#include <cerrno>
#include <chrono>
#include <cstring>
#include <limits>
#include <linux/can.h>
#include <linux/can/raw.h>
#include <net/if.h>
#include <poll.h>
#include <string>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <unistd.h>
#include <utility>

namespace aerotest {

namespace {

Status io_error(const char* context, int err) {
    return Status::failure(Error::Io, std::string(context) + ": " + std::strerror(err));
}

} // namespace

SocketCanBus::SocketCanBus(std::string interface_name)
    : interface_name_(std::move(interface_name)) {}

SocketCanBus::~SocketCanBus() {
    if (socket_fd_ >= 0) {
        ::close(socket_fd_);
        socket_fd_ = -1;
    }
}

Status SocketCanBus::open() {
    if (interface_name_.empty()) {
        return Status::failure(Error::InvalidArgument,
                               "SocketCAN interface name must not be empty");
    }
    if (is_open()) {
        return Status::success();
    }
    if (interface_name_.size() >= IFNAMSIZ) {
        return Status::failure(Error::InvalidArgument, "SocketCAN interface name is too long");
    }

    const int fd = ::socket(PF_CAN, SOCK_RAW, CAN_RAW);
    if (fd < 0) {
        return io_error("socket", errno);
    }

    const int recv_own = 1;
    if (::setsockopt(fd, SOL_CAN_RAW, CAN_RAW_RECV_OWN_MSGS, &recv_own, sizeof(recv_own)) < 0) {
        const int err = errno;
        ::close(fd);
        return io_error("setsockopt(CAN_RAW_RECV_OWN_MSGS)", err);
    }

    struct ifreq ifr {};
    std::strncpy(ifr.ifr_name, interface_name_.c_str(), IFNAMSIZ - 1);
    if (::ioctl(fd, SIOCGIFINDEX, &ifr) < 0) {
        const int err = errno;
        ::close(fd);
        return io_error("ioctl(SIOCGIFINDEX)", err);
    }

    struct sockaddr_can addr {};
    addr.can_family = AF_CAN;
    addr.can_ifindex = ifr.ifr_ifindex;
    if (::bind(fd, reinterpret_cast<struct sockaddr*>(&addr), sizeof(addr)) < 0) {
        const int err = errno;
        ::close(fd);
        return io_error("bind", err);
    }

    socket_fd_ = fd;
    return Status::success();
}

Status SocketCanBus::close() {
    if (socket_fd_ < 0) {
        return Status::success();
    }
    ::close(socket_fd_);
    socket_fd_ = -1;
    return Status::success();
}

Status SocketCanBus::send(const Message& message) {
    if (!is_open()) {
        return Status::failure(Error::NotOpen, "SocketCAN bus is not open");
    }
    if (const Status valid = message.validate(); !valid.ok()) {
        return valid;
    }

    struct can_frame frame {};
    canid_t raw_id = message.id;
    if (message.id_kind == IdKind::Extended) {
        raw_id |= CAN_EFF_FLAG;
    }
    if (message.remote_request) {
        raw_id |= CAN_RTR_FLAG;
    }
    frame.can_id = raw_id;
    frame.can_dlc = message.remote_request ? 0U : static_cast<std::uint8_t>(message.data.size());
    if (!message.remote_request && !message.data.empty()) {
        std::memcpy(frame.data, message.data.data(), message.data.size());
    }

    const ssize_t written = ::write(socket_fd_, &frame, sizeof(frame));
    if (written != static_cast<ssize_t>(sizeof(frame))) {
        return io_error("write", errno);
    }
    if (BusMonitor* mon = monitor(); mon != nullptr) {
        const auto now_ns = std::chrono::duration_cast<std::chrono::nanoseconds>(
            std::chrono::steady_clock::now().time_since_epoch());
        mon->record(
            BusRecord{now_ns, std::string(name()), BusDirection::Tx, message, Error::Ok, {}});
    }
    return Status::success();
}

Status SocketCanBus::receive(Message& out, std::chrono::milliseconds timeout) {
    if (!is_open()) {
        return Status::failure(Error::NotOpen, "SocketCAN bus is not open");
    }
    if (timeout.count() < 0) {
        return Status::failure(Error::InvalidArgument, "receive timeout must be non-negative");
    }

    const std::chrono::milliseconds::rep timeout_ms = timeout.count();
    const int poll_timeout =
        timeout_ms > static_cast<std::chrono::milliseconds::rep>(std::numeric_limits<int>::max())
            ? std::numeric_limits<int>::max()
            : static_cast<int>(timeout_ms);

    struct pollfd pfd {};
    pfd.fd = socket_fd_;
    pfd.events = POLLIN;

    int ready = 0;
    do {
        ready = ::poll(&pfd, 1, poll_timeout);
    } while (ready < 0 && errno == EINTR);

    if (ready == 0) {
        return Status::failure(Error::Timeout, "SocketCAN receive timed out");
    }
    if (ready < 0) {
        return io_error("poll", errno);
    }

    struct can_frame frame {};
    const ssize_t nread = ::read(socket_fd_, &frame, sizeof(frame));
    if (nread != static_cast<ssize_t>(sizeof(frame))) {
        return io_error("read", errno);
    }

    Message received;
    const bool extended = (frame.can_id & CAN_EFF_FLAG) != 0U;
    const bool rtr = (frame.can_id & CAN_RTR_FLAG) != 0U;
    received.id_kind = extended ? IdKind::Extended : IdKind::Standard;
    received.id = frame.can_id & (extended ? CAN_EFF_MASK : CAN_SFF_MASK);
    received.remote_request = rtr;
    if (!rtr) {
        const std::size_t dlc = frame.can_dlc <= 8U ? frame.can_dlc : 8U;
        received.data.assign(frame.data, frame.data + dlc);
    }
    received.timestamp = std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch());

    if (BusMonitor* mon = monitor(); mon != nullptr) {
        mon->record(BusRecord{
            received.timestamp, std::string(name()), BusDirection::Rx, received, Error::Ok, {}});
    }
    out = std::move(received);
    return Status::success();
}

} // namespace aerotest
