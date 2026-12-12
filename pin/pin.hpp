#pragma once

#include "./../chips.hpp"

#include <cstdint>

namespace l3 {
enum class Port {
  A,
  B,
  C,
  D,
  H,
};

template <Port P, std::uint8_t N> struct Pin {
  static_assert(N < 16, "GPIO pin number must be 0-15");

  static constexpr Port port = P;
  static constexpr std::uint8_t pin_number = N;

  static constexpr std::uint32_t pin_mask = 1U << N;

  static GPIO_TypeDef *port_reg() {
    if constexpr (P == Port::A) {
      return GPIOA;
    } else if constexpr (P == Port::B) {
      return GPIOB;
    } else if constexpr (P == Port::C) {
      return GPIOC;
    } else if constexpr (P == Port::D) {
      return GPIOD;
    } else {
      static_assert(P == Port::H, "Unsupported port");
      return GPIOH;
    }
  }

  static void enable_clock() {
    if constexpr (P == Port::A) {
      LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOA);
    } else if constexpr (P == Port::B) {
      LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOB);
    } else if constexpr (P == Port::C) {
      LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOC);
    } else if constexpr (P == Port::D) {
      LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOD);
    } else {
      static_assert(P == Port::H, "Unsupported port");
      LL_AHB1_GRP1_EnableClock(LL_AHB1_GRP1_PERIPH_GPIOH);
    }
  }
};

} // namespace l3
