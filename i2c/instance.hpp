#pragma once

#include "./../chips.hpp"
#include "./../pin/pin.hpp"

#include <cstdint>

namespace l3 {

namespace i2c {

template <std::uint8_t N> struct Instance {
  static_assert(N >= 1 && N <= 3, "I2C instance must be 1-3");

  static constexpr std::uint8_t number = N;

  static constexpr std::uint32_t gpio_af = LL_GPIO_AF_4;

  static I2C_TypeDef *reg() {
    if constexpr (N == 1) {
      return I2C1;
    } else if constexpr (N == 2) {
      return I2C2;
    } else {
      return I2C3;
    }
  }

  static void enable_clock() {
    LL_APB1_GRP1_EnableClock(apb1_mask());
  }

  static void reset() {
    LL_APB1_GRP1_ForceReset(apb1_mask());
    LL_APB1_GRP1_ReleaseReset(apb1_mask());
  }

  static constexpr bool can_be_scl(Port port, std::uint8_t pin) {
    if constexpr (N == 1) {
      return port == Port::B && (pin == 6 || pin == 8);
    } else if constexpr (N == 2) {
      return port == Port::B && pin == 10;
    } else {
      return port == Port::A && pin == 8;
    }
  }

  static constexpr bool can_be_sda(Port port, std::uint8_t pin) {
    if constexpr (N == 1) {
      return port == Port::B && (pin == 7 || pin == 9);
    } else if constexpr (N == 2) {
      return (port == Port::B && (pin == 3 || pin == 11)) || (port == Port::C && pin == 12);
    } else {
      return (port == Port::B && pin == 4) || (port == Port::C && pin == 9);
    }
  }

private:
  static constexpr std::uint32_t apb1_mask() {
    if constexpr (N == 1) {
      return LL_APB1_GRP1_PERIPH_I2C1;
    } else if constexpr (N == 2) {
      return LL_APB1_GRP1_PERIPH_I2C2;
    } else {
      return LL_APB1_GRP1_PERIPH_I2C3;
    }
  }
};

using I2c1 = Instance<1>;
using I2c2 = Instance<2>;
using I2c3 = Instance<3>;

} // namespace i2c

} // namespace l3
