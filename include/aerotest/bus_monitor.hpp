// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#pragma once

#include "aerotest/message.hpp"
#include "aerotest/status.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace aerotest {

/// Direction or event type captured by a `BusMonitor`.
enum class BusDirection {
    Tx,   ///< Frame transmitted onto the bus
    Rx,   ///< Frame received from the bus
    Fault ///< Frame dropped, corrupted, or rejected by fault injection
};

/// One recorded bus observation.
struct BusRecord {
    std::chrono::nanoseconds timestamp{0};
    std::string bus_name;
    BusDirection direction{BusDirection::Tx};
    Message message;
    Error status{Error::Ok};
    std::string note;
};

/// Non-owning passive tap that records traffic on a CAN `Bus`.
class BusMonitor {
  public:
    void record(BusRecord entry);

    [[nodiscard]] const std::vector<BusRecord>& records() const noexcept { return records_; }
    [[nodiscard]] std::size_t size() const noexcept { return records_.size(); }
    void clear() noexcept { records_.clear(); }

    [[nodiscard]] std::vector<BusRecord> filter_by_id(std::uint32_t id) const;
    [[nodiscard]] std::size_t count_direction(BusDirection direction) const noexcept;

  private:
    std::vector<BusRecord> records_;
};

} // namespace aerotest
