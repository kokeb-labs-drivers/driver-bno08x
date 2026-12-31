// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Kokeb Labs
/**
 * @file int_asserted_wrong_parameters.cpp
 * @brief Must NOT compile: a `IntAsserted` hook with the wrong parameters is a mistake, not "no
 * hook" (handbook KB-CPP20-007).
 *
 * EXPECT: IntAsserted hook must be
 */
#include <cstddef>
#include <cstdint>

#include "bno08x.hpp"

class WrongHookPort : public bno08x::HubInterface<WrongHookPort> {
public:
  static constexpr bno08x::Transport kTransport = bno08x::Transport::UartShtp;
  static constexpr bool kPortPacesUartTx = true;
  bool EnsureInitialized() noexcept {
    return true;
  }
  uint32_t NowUs() noexcept {
    return 0U;
  }
  std::size_t UartRead(uint8_t*, std::size_t) noexcept {
    return 0U;
  }
  bool UartWrite(const uint8_t*, std::size_t) noexcept {
    return true;
  }
  bool IntAsserted(int channel) noexcept {
    return channel == 0;
  }
};

int main() {
  WrongHookPort port;
  bno08x::Bno08x<WrongHookPort> hub(port);
  return hub.Ready() ? 1 : 0;
}
