#pragma once

#include "./../chips.hpp"

#include <cstdint>

namespace l3 {

// Requires a 1 ms SysTick.
inline void delay_us(std::uint32_t us) {
  const std::uint32_t load = SysTick->LOAD + 1U;
  const std::uint32_t ticks = static_cast<std::uint32_t>(static_cast<std::uint64_t>(load) * us / 1000U);

  std::uint32_t prev = SysTick->VAL;
  std::uint32_t elapsed = 0;
  while (elapsed < ticks) {
    const std::uint32_t now = SysTick->VAL;
    elapsed += (prev >= now) ? (prev - now) : (prev + load - now);
    prev = now;
  }
}

} // namespace l3
