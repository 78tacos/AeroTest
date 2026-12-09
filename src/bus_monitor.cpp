// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/bus_monitor.hpp"

#include <utility>

namespace aerotest {

void BusMonitor::record(BusRecord entry) {
    records_.push_back(std::move(entry));
}

std::vector<BusRecord> BusMonitor::filter_by_id(std::uint32_t id) const {
    std::vector<BusRecord> matches;
    for (const BusRecord& entry : records_) {
        if (entry.message.id == id) {
            matches.push_back(entry);
        }
    }
    return matches;
}

std::size_t BusMonitor::count_direction(BusDirection direction) const noexcept {
    std::size_t count = 0;
    for (const BusRecord& entry : records_) {
        if (entry.direction == direction) {
            ++count;
        }
    }
    return count;
}

} // namespace aerotest
