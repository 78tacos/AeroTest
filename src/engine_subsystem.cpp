// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/engine_subsystem.hpp"

namespace aerotest {

std::string_view EngineSubsystem::name() const noexcept {
    return "engine";
}

Status EngineSubsystem::on_frame(Bus& bus, const Message& received) {
    if (received.id != kEngineRequestId) {
        return Status::success();
    }
    if (!bus.is_open()) {
        return Status::failure(Error::NotOpen, "bus is not open");
    }

    Message reply;
    reply.id = kEngineReplyId;
    reply.data = {
        static_cast<std::uint8_t>(rpm & 0xFFu),
        static_cast<std::uint8_t>((rpm >> 8u) & 0xFFu),
        static_cast<std::uint8_t>(coolant_c & 0xFFu),
        static_cast<std::uint8_t>((coolant_c >> 8u) & 0xFFu),
    };
    return bus.send(reply);
}

} // namespace aerotest
