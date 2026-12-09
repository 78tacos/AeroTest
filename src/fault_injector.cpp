// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/fault_injector.hpp"

namespace aerotest {

Status FaultInjector::arm(FaultSpec spec) {
    if (spec.remaining == 0 || spec.remaining < -1) {
        return Status::failure(Error::InvalidArgument, "fault remaining must be >= 1 or -1");
    }
    armed_.push_back(spec);
    return Status::success();
}

FaultEffect FaultInjector::apply_tx(Message& message) {
    for (auto it = armed_.begin(); it != armed_.end(); ++it) {
        if (it->match_id.has_value() && *it->match_id != message.id) {
            continue;
        }

        FaultEffect effect{Error::Ok, true, std::chrono::milliseconds{0}};
        switch (it->kind) {
        case FaultKind::Drop:
            effect.code = Error::Ok;
            effect.deliver = false;
            break;
        case FaultKind::Corrupt:
            if (it->byte_index >= message.data.size()) {
                return FaultEffect{Error::InvalidArgument, false, std::chrono::milliseconds{0}};
            }
            message.data[it->byte_index] ^= it->xor_mask;
            effect.code = Error::Ok;
            effect.deliver = true;
            break;
        case FaultKind::Delay:
            effect.code = Error::Ok;
            effect.deliver = true;
            effect.extra_delay = it->delay;
            break;
        case FaultKind::Error:
            effect.code = Error::FaultInjected;
            effect.deliver = false;
            break;
        }

        if (it->remaining > 0) {
            --it->remaining;
            if (it->remaining == 0) {
                armed_.erase(it);
            }
        }
        return effect;
    }

    return FaultEffect{Error::Ok, true, std::chrono::milliseconds{0}};
}

} // namespace aerotest
