// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/mil1553.hpp"

#include <array>
#include <utility>

namespace aerotest {

namespace {

constexpr std::uint8_t kMaxRtAddress = 31U;
constexpr std::uint8_t kBroadcastRtAddress = 31U;
constexpr std::uint8_t kMaxFiveBitField = 31U;

std::chrono::nanoseconds now_ns() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(
        std::chrono::steady_clock::now().time_since_epoch());
}

BusChannel other_channel(BusChannel channel) noexcept {
    return channel == BusChannel::BusA ? BusChannel::BusB : BusChannel::BusA;
}

} // namespace

const char* to_string(BusChannel channel) {
    switch (channel) {
    case BusChannel::BusA:
        return "bus_a";
    case BusChannel::BusB:
        return "bus_b";
    }
    return "unknown";
}

std::uint16_t CommandWord::encode() const noexcept {
    const auto rt = static_cast<std::uint16_t>((static_cast<unsigned>(rt_address) & 0x1FU) << 11U);
    const std::uint16_t tr = transmit ? static_cast<std::uint16_t>(1U << 10U) : 0U;
    const auto sa = static_cast<std::uint16_t>((static_cast<unsigned>(subaddress) & 0x1FU) << 5U);
    const auto wc = static_cast<std::uint16_t>(static_cast<unsigned>(word_count) & 0x1FU);
    return static_cast<std::uint16_t>(rt | tr | sa | wc);
}

CommandWord CommandWord::decode(std::uint16_t raw) noexcept {
    CommandWord cmd;
    cmd.rt_address = static_cast<std::uint8_t>((raw >> 11U) & 0x1FU);
    cmd.transmit = ((raw >> 10U) & 0x01U) != 0U;
    cmd.subaddress = static_cast<std::uint8_t>((raw >> 5U) & 0x1FU);
    cmd.word_count = static_cast<std::uint8_t>(raw & 0x1FU);
    return cmd;
}

Status CommandWord::validate() const {
    if (rt_address > kMaxRtAddress) {
        return Status::failure(Error::InvalidArgument, "1553 RT address exceeds 5-bit range");
    }
    if (subaddress > kMaxFiveBitField) {
        return Status::failure(Error::InvalidArgument, "1553 subaddress exceeds 5-bit range");
    }
    if (word_count > kMaxFiveBitField) {
        return Status::failure(Error::InvalidArgument, "1553 word count exceeds 5-bit range");
    }
    if (rt_address == kBroadcastRtAddress && transmit) {
        return Status::failure(Error::InvalidArgument, "broadcast command cannot request RT->BC");
    }
    return Status::success();
}

std::uint16_t StatusWord::encode() const noexcept {
    auto raw = static_cast<std::uint16_t>((static_cast<unsigned>(rt_address) & 0x1FU) << 11U);
    if (message_error) {
        raw |= static_cast<std::uint16_t>(1U << 10U);
    }
    if (instrumentation) {
        raw |= static_cast<std::uint16_t>(1U << 9U);
    }
    if (service_request) {
        raw |= static_cast<std::uint16_t>(1U << 8U);
    }
    if (broadcast_received) {
        raw |= static_cast<std::uint16_t>(1U << 4U);
    }
    if (busy) {
        raw |= static_cast<std::uint16_t>(1U << 3U);
    }
    if (subsystem_flag) {
        raw |= static_cast<std::uint16_t>(1U << 2U);
    }
    if (dynamic_bus_control) {
        raw |= static_cast<std::uint16_t>(1U << 1U);
    }
    if (terminal_flag) {
        raw |= 1U;
    }
    return raw;
}

StatusWord StatusWord::decode(std::uint16_t raw) noexcept {
    StatusWord sw;
    sw.rt_address = static_cast<std::uint8_t>((raw >> 11U) & 0x1FU);
    sw.message_error = ((raw >> 10U) & 0x01U) != 0U;
    sw.instrumentation = ((raw >> 9U) & 0x01U) != 0U;
    sw.service_request = ((raw >> 8U) & 0x01U) != 0U;
    sw.broadcast_received = ((raw >> 4U) & 0x01U) != 0U;
    sw.busy = ((raw >> 3U) & 0x01U) != 0U;
    sw.subsystem_flag = ((raw >> 2U) & 0x01U) != 0U;
    sw.dynamic_bus_control = ((raw >> 1U) & 0x01U) != 0U;
    sw.terminal_flag = (raw & 0x01U) != 0U;
    return sw;
}

Status StatusWord::validate() const {
    if (rt_address >= kBroadcastRtAddress) {
        return Status::failure(Error::InvalidArgument,
                               "status word RT address must be in 0..30 (non-broadcast)");
    }
    return Status::success();
}

void Mil1553Monitor::record(Mil1553Transaction transaction) {
    records_.push_back(std::move(transaction));
}

std::size_t Mil1553Monitor::count_errors() const noexcept {
    std::size_t count = 0;
    for (const Mil1553Transaction& tx : records_) {
        if (tx.outcome != Error::Ok ||
            (tx.status_word.has_value() && tx.status_word->message_error)) {
            ++count;
        }
    }
    return count;
}

EngineRemoteTerminal::EngineRemoteTerminal(std::uint8_t rt_address) : address_(rt_address) {}

Status EngineRemoteTerminal::handle_command(const CommandWord& command,
                                            const std::vector<DataWord>& rx_data,
                                            StatusWord& out_status,
                                            std::vector<DataWord>& out_tx_data) {
    out_status = StatusWord{};
    out_status.rt_address = address_;
    out_tx_data.clear();

    if (command.transmit && command.subaddress == 1U) {
        const std::array<std::uint16_t, 4> telemetry{rpm, egt_c, oil_pressure_psi, status_flags};
        const std::size_t requested = command.effective_word_count();
        if (requested > telemetry.size()) {
            out_status.message_error = true;
            return Status::success();
        }
        out_tx_data.reserve(requested);
        for (std::size_t i = 0; i < requested; ++i) {
            out_tx_data.push_back(DataWord{telemetry[i]});
        }
        return Status::success();
    }

    if (!command.transmit && command.subaddress == 2U) {
        if (rx_data.size() != 1U) {
            out_status.message_error = true;
            return Status::success();
        }
        rpm = rx_data[0].value;
        return Status::success();
    }

    out_status.message_error = true;
    return Status::success();
}

Status Mil1553BusController::register_terminal(RemoteTerminal& terminal) {
    const std::uint8_t addr = terminal.address();
    if (addr >= kBroadcastRtAddress) {
        return Status::failure(Error::InvalidArgument, "RT address must be in 0..30");
    }
    if (terminals_.find(addr) != terminals_.end()) {
        return Status::failure(Error::InvalidArgument, "duplicate MIL-STD-1553 RT address");
    }
    terminals_.emplace(addr, TerminalSlot{&terminal, true});
    return Status::success();
}

void Mil1553BusController::set_channel_enabled(BusChannel channel, bool enabled) noexcept {
    if (channel == BusChannel::BusA) {
        bus_a_enabled_ = enabled;
    } else {
        bus_b_enabled_ = enabled;
    }
}

bool Mil1553BusController::is_channel_enabled(BusChannel channel) const noexcept {
    return channel == BusChannel::BusA ? bus_a_enabled_ : bus_b_enabled_;
}

void Mil1553BusController::set_rt_online(std::uint8_t rt_address, bool online) {
    const auto it = terminals_.find(rt_address);
    if (it != terminals_.end()) {
        it->second.online = online;
    }
}

void Mil1553BusController::record_transaction(BusChannel channel, const CommandWord& command,
                                              const std::vector<DataWord>& tx_data,
                                              const std::optional<StatusWord>& status_word,
                                              const std::vector<DataWord>& rx_data, Error outcome,
                                              std::string detail) {
    if (monitor_ == nullptr) {
        return;
    }
    monitor_->record(Mil1553Transaction{now_ns(), channel, command, tx_data, status_word, rx_data,
                                        outcome, std::move(detail)});
}

Status Mil1553BusController::execute(const CommandWord& command,
                                     const std::vector<DataWord>& tx_data,
                                     std::optional<StatusWord>& out_status,
                                     std::vector<DataWord>& out_rx_data) {
    if (const Status valid = command.validate(); !valid.ok()) {
        record_transaction(active_channel_, command, tx_data, std::nullopt, {}, valid.code,
                           valid.detail);
        return valid;
    }

    if (!command.transmit && tx_data.size() != command.effective_word_count()) {
        const std::string detail = "BC->RT data word count does not match command word";
        record_transaction(active_channel_, command, tx_data, std::nullopt, {},
                           Error::InvalidArgument, detail);
        return Status::failure(Error::InvalidArgument, detail);
    }

    if (command.transmit && !tx_data.empty()) {
        const std::string detail = "RT->BC transmit command must not include BC tx_data";
        record_transaction(active_channel_, command, tx_data, std::nullopt, {},
                           Error::InvalidArgument, detail);
        return Status::failure(Error::InvalidArgument, detail);
    }

    if (bad_parity_next_) {
        bad_parity_next_ = false;
        const std::string detail = "malformed word: parity check failed";
        record_transaction(active_channel_, command, tx_data, std::nullopt, {},
                           Error::FaultInjected, detail);
        return Status::failure(Error::FaultInjected, detail);
    }

    BusChannel channel = active_channel_;
    if (!is_channel_enabled(channel)) {
        const BusChannel standby = other_channel(channel);
        if (auto_failover_ && is_channel_enabled(standby)) {
            channel = standby;
            active_channel_ = standby;
        } else {
            const std::string detail = "no enabled MIL-STD-1553 bus channel available";
            record_transaction(channel, command, tx_data, std::nullopt, {}, Error::Io, detail);
            return Status::failure(Error::Io, detail);
        }
    }

    const auto it = terminals_.find(command.rt_address);
    if (it == terminals_.end() || !it->second.online || it->second.terminal == nullptr) {
        const std::string detail = "RT response timeout";
        record_transaction(channel, command, tx_data, std::nullopt, {}, Error::Timeout, detail);
        return Status::failure(Error::Timeout, detail);
    }

    StatusWord status_word;
    std::vector<DataWord> rx_data;
    const Status handled =
        it->second.terminal->handle_command(command, tx_data, status_word, rx_data);
    if (!handled.ok()) {
        record_transaction(channel, command, tx_data, std::nullopt, {}, handled.code,
                           handled.detail);
        return handled;
    }

    if (const Status sw_valid = status_word.validate(); !sw_valid.ok()) {
        record_transaction(channel, command, tx_data, status_word, rx_data, sw_valid.code,
                           sw_valid.detail);
        return sw_valid;
    }
    if (status_word.rt_address != command.rt_address) {
        const std::string detail = "status word RT address mismatch";
        record_transaction(channel, command, tx_data, status_word, rx_data, Error::InvalidArgument,
                           detail);
        return Status::failure(Error::InvalidArgument, detail);
    }
    if (command.transmit && !status_word.message_error &&
        rx_data.size() != command.effective_word_count()) {
        const std::string detail = "RT->BC returned unexpected data word count";
        record_transaction(channel, command, tx_data, status_word, rx_data, Error::InvalidArgument,
                           detail);
        return Status::failure(Error::InvalidArgument, detail);
    }

    out_status = status_word;
    out_rx_data = rx_data;
    record_transaction(channel, command, tx_data, status_word, rx_data, Error::Ok, {});
    return Status::success();
}

} // namespace aerotest
