#pragma once

#include "./../chips.hpp"

#include <cstdint>

namespace l3 {

// Requires a 1 ms SysTick. Reading SysTick->CTRL elsewhere clears COUNTFLAG.
class Timeout {
public:
  explicit Timeout(std::uint32_t ms) : remaining_(ms == UINT32_MAX ? ms : ms + 1U) {
    static_cast<void>(SysTick->CTRL);
  }

  bool expired() {
    if ((SysTick->CTRL & SysTick_CTRL_COUNTFLAG_Msk) != 0U && remaining_ != 0U) {
      --remaining_;
    }
    return remaining_ == 0U;
  }

private:
  std::uint32_t remaining_;
};

} // namespace l3
