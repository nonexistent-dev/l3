#pragma once

#include <cstdint>

#include "stm32f446xx.h"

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
    switch (P) {
    case Port::A:
      return GPIOA;
    case Port::B:
      return GPIOB;
    case Port::C:
      return GPIOC;
    case Port::D:
      return GPIOD;
    case Port::H:
      return GPIOH;
    }
  }
};

} // namespace l3
