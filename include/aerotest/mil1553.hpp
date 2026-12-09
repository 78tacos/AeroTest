// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#pragma once

#include "aerotest/status.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace aerotest {

/// Educational MIL-STD-1553B subset (not certified, not standards-conformant).
/// Models Command, Status, and Data words, a Bus Controller (BC), Remote
/// Terminals (RTs), a passive Bus Monitor (BM), redundant Bus A / Bus B
/// failover, RT response timeouts, and malformed-word rejection.

enum class BusChannel { BusA, BusB };

[[nodiscard]] const char* to_string(BusChannel channel);

/// 16-bit MIL-STD-1553 Command Word: [RT:5][T/R:1][SA:5][WC:5].
struct CommandWord {
    std::uint8_t rt_address{0}; ///< 0..30 for RT, 31 for broadcast
    bool transmit{false};       ///< false = BC->RT receive, true = RT->BC transmit
    std::uint8_t subaddress{0}; ///< 1..30 data subaddresses; 0 and 31 are mode codes
    std::uint8_t word_count{0}; ///< 1..31 words; 0 encodes 32 words

    [[nodiscard]] std::uint16_t encode() const noexcept;
    [[nodiscard]] static CommandWord decode(std::uint16_t raw) noexcept;
    [[nodiscard]] Status validate() const;
    [[nodiscard]] std::size_t effective_word_count() const noexcept {
        return word_count == 0U ? 32U : static_cast<std::size_t>(word_count);
    }
};

/// 16-bit MIL-STD-1553 Status Word.
struct StatusWord {
    std::uint8_t rt_address{0};
    bool message_error{false};
    bool instrumentation{false};
    bool service_request{false};
    bool broadcast_received{false};
    bool busy{false};
    bool subsystem_flag{false};
    bool dynamic_bus_control{false};
    bool terminal_flag{false};

    [[nodiscard]] std::uint16_t encode() const noexcept;
    [[nodiscard]] static StatusWord decode(std::uint16_t raw) noexcept;
    [[nodiscard]] Status validate() const;
};

/// 16-bit MIL-STD-1553 Data Word.
struct DataWord {
    std::uint16_t value{0};
};

/// One recorded MIL-STD-1553 bus transaction.
struct Mil1553Transaction {
    std::chrono::nanoseconds timestamp{0};
    BusChannel channel{BusChannel::BusA};
    CommandWord command;
    std::vector<DataWord> tx_data;
    std::optional<StatusWord> status_word;
    std::vector<DataWord> rx_data;
    Error outcome{Error::Ok};
    std::string detail;
};

/// Passive MIL-STD-1553 Bus Monitor (BM).
class Mil1553Monitor {
  public:
    void record(Mil1553Transaction transaction);

    [[nodiscard]] const std::vector<Mil1553Transaction>& records() const noexcept {
        return records_;
    }
    [[nodiscard]] std::size_t size() const noexcept { return records_.size(); }
    void clear() noexcept { records_.clear(); }
    [[nodiscard]] std::size_t count_errors() const noexcept;

  private:
    std::vector<Mil1553Transaction> records_;
};

/// Interface for a simulated MIL-STD-1553 Remote Terminal (RT).
class RemoteTerminal {
  public:
    virtual ~RemoteTerminal() = default;

    RemoteTerminal(const RemoteTerminal&) = delete;
    RemoteTerminal& operator=(const RemoteTerminal&) = delete;

    [[nodiscard]] virtual std::uint8_t address() const noexcept = 0;
    [[nodiscard]] virtual std::string_view name() const noexcept = 0;

    virtual Status handle_command(const CommandWord& command, const std::vector<DataWord>& rx_data,
                                  StatusWord& out_status, std::vector<DataWord>& out_tx_data) = 0;

  protected:
    RemoteTerminal() = default;
};

/// Synthetic Engine Remote Terminal (default RT address 1).
/// - Subaddress 1 (RT->BC transmit): telemetry [rpm, egt_c, oil_pressure_psi, status_flags]
/// - Subaddress 2 (BC->RT receive): 1 word to set target rpm
class EngineRemoteTerminal final : public RemoteTerminal {
  public:
    explicit EngineRemoteTerminal(std::uint8_t rt_address = 1U);

    std::uint16_t rpm{2400U};
    std::uint16_t egt_c{650U};
    std::uint16_t oil_pressure_psi{55U};
    std::uint16_t status_flags{0U};

    [[nodiscard]] std::uint8_t address() const noexcept override { return address_; }
    [[nodiscard]] std::string_view name() const noexcept override { return "engine-rt"; }

    Status handle_command(const CommandWord& command, const std::vector<DataWord>& rx_data,
                          StatusWord& out_status, std::vector<DataWord>& out_tx_data) override;

  private:
    std::uint8_t address_{1U};
};

/// MIL-STD-1553 Bus Controller (BC) with redundant Bus A / Bus B failover,
/// simulated RT disconnect, parity-fault injection, and passive Bus Monitor tap.
class Mil1553BusController {
  public:
    Status register_terminal(RemoteTerminal& terminal);

    void set_monitor(Mil1553Monitor* monitor) noexcept { monitor_ = monitor; }
    [[nodiscard]] Mil1553Monitor* monitor() const noexcept { return monitor_; }

    void set_channel_enabled(BusChannel channel, bool enabled) noexcept;
    [[nodiscard]] bool is_channel_enabled(BusChannel channel) const noexcept;

    void set_active_channel(BusChannel channel) noexcept { active_channel_ = channel; }
    [[nodiscard]] BusChannel active_channel() const noexcept { return active_channel_; }

    void set_auto_failover(bool enabled) noexcept { auto_failover_ = enabled; }
    [[nodiscard]] bool auto_failover() const noexcept { return auto_failover_; }

    void set_rt_online(std::uint8_t rt_address, bool online);
    void inject_bad_parity_next() noexcept { bad_parity_next_ = true; }

    /// Execute one BC->RT or RT->BC transaction.
    Status execute(const CommandWord& command, const std::vector<DataWord>& tx_data,
                   std::optional<StatusWord>& out_status, std::vector<DataWord>& out_rx_data);

  private:
    struct TerminalSlot {
        RemoteTerminal* terminal{nullptr};
        bool online{true};
    };

    void record_transaction(BusChannel channel, const CommandWord& command,
                            const std::vector<DataWord>& tx_data,
                            const std::optional<StatusWord>& status_word,
                            const std::vector<DataWord>& rx_data, Error outcome,
                            std::string detail);

    std::map<std::uint8_t, TerminalSlot> terminals_;
    Mil1553Monitor* monitor_{nullptr};
    BusChannel active_channel_{BusChannel::BusA};
    bool bus_a_enabled_{true};
    bool bus_b_enabled_{true};
    bool auto_failover_{true};
    bool bad_parity_next_{false};
};

} // namespace aerotest
