// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file take_int_timestamp_wrong_parameters.cpp
 * @brief Must NOT compile: a `TakeIntTimestamp` hook with the wrong parameters is a mistake, not
 * "no hook" (handbook KB-CPP20-007).
 *
 * EXPECT: TakeIntTimestamp hook must be
 */
#include <cstddef>
#include <cstdint>

#include "bno08x.hpp"

class WrongHookPort : public bno08x::HubInterface<WrongHookPort> {
public:
  static constexpr bno08x::Transport kTransport = bno08x::Transport::I2c;
  bool EnsureInitialized() noexcept {
    return true;
  }
  uint32_t NowUs() noexcept {
    return 0U;
  }
  bool I2cWrite(uint8_t, const uint8_t*, std::size_t) noexcept {
    return true;
  }
  bool I2cRead(uint8_t, uint8_t*, std::size_t) noexcept {
    return true;
  }
  bool IntAsserted() noexcept {
    return false;
  }
  bool TakeIntTimestamp() noexcept {
    return true;
  }
};

int main() {
  WrongHookPort port;
  bno08x::Bno08x<WrongHookPort> hub(port);
  return hub.Ready() ? 1 : 0;
}
