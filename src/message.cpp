// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Joseph Ogle

#include "aerotest/message.hpp"

namespace aerotest {

Status Message::validate() const {
    switch (id_kind) {
    case IdKind::Standard:
        if (id > 0x7FFu) {
            return Status::failure(Error::InvalidArgument, "standard CAN id exceeds 0x7FF");
        }
        break;
    case IdKind::Extended:
        if (id > 0x1FFFFFFFu) {
            return Status::failure(Error::InvalidArgument, "extended CAN id exceeds 0x1FFFFFFF");
        }
        break;
    }
    if (data.size() > 8u) {
        return Status::failure(Error::InvalidArgument, "classical CAN payload exceeds 8 bytes");
    }
    if (remote_request && !data.empty()) {
        return Status::failure(Error::InvalidArgument, "remote request frame must have empty data");
    }
    return Status::success();
}

} // namespace aerotest
