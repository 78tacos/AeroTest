// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/status.hpp"

namespace aerotest {

const char* to_string(Error error) {
    switch (error) {
    case Error::Ok:
        return "ok";
    case Error::NotOpen:
        return "not_open";
    case Error::Timeout:
        return "timeout";
    case Error::InvalidArgument:
        return "invalid_argument";
    case Error::Io:
        return "io";
    case Error::FaultInjected:
        return "fault_injected";
    case Error::NotImplemented:
        return "not_implemented";
    }
    return "unknown";
}

} // namespace aerotest
