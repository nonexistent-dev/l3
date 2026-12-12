#pragma once

#include "./../chips.hpp"
#include "./../pin/pin.hpp"

#include <cstdint>
#include <type_traits>

namespace l3 {

namespace timer {

// Timers with encoder interface (CH1/CH2) on STM32F446.
template <std::uint8_t N> struct Instance {
  static_assert(N == 1 || N == 2 || N == 3 || N == 4 || N == 5 || N == 8,
                "Timer instance must be 1-5 or 8 (timers with encoder interface)");

  static constexpr std::uint8_t number = N;

  // TIM2 and TIM5 have 32-bit counters.
  using Counter = std::conditional_t<N == 2 || N == 5, std::uint32_t, std::uint16_t>;

  static constexpr std::uint32_t gpio_af = [] {
    if constexpr (N == 1 || N == 2) {
      return LL_GPIO_AF_1;
    } else if constexpr (N == 8) {
      return LL_GPIO_AF_3;
    } else {
      return LL_GPIO_AF_2;
    }
  }();

  static TIM_TypeDef *reg() {
    if constexpr (N == 1) {
      return TIM1;
    } else if constexpr (N == 2) {
      return TIM2;
    } else if constexpr (N == 3) {
      return TIM3;
    } else if constexpr (N == 4) {
      return TIM4;
    } else if constexpr (N == 5) {
      return TIM5;
    } else {
      return TIM8;
    }
  }

  static void enable_clock() {
    if constexpr (on_apb2()) {
      LL_APB2_GRP1_EnableClock(bus_mask());
    } else {
      LL_APB1_GRP1_EnableClock(bus_mask());
    }
  }

  static void reset() {
    if constexpr (on_apb2()) {
      LL_APB2_GRP1_ForceReset(bus_mask());
      LL_APB2_GRP1_ReleaseReset(bus_mask());
    } else {
      LL_APB1_GRP1_ForceReset(bus_mask());
      LL_APB1_GRP1_ReleaseReset(bus_mask());
    }
  }

  static constexpr bool can_be_ch1(Port port, std::uint8_t pin) {
    if constexpr (N == 1) {
      return port == Port::A && pin == 8;
    } else if constexpr (N == 2) {
      return port == Port::A && (pin == 0 || pin == 5 || pin == 15);
    } else if constexpr (N == 3) {
      return (port == Port::A && pin == 6) || (port == Port::B && pin == 4) || (port == Port::C && pin == 6);
    } else if constexpr (N == 4) {
      return port == Port::B && pin == 6;
    } else if constexpr (N == 5) {
      return port == Port::A && pin == 0;
    } else {
      return port == Port::C && pin == 6;
    }
  }

  static constexpr bool can_be_ch2(Port port, std::uint8_t pin) {
    if constexpr (N == 1) {
      return port == Port::A && pin == 9;
    } else if constexpr (N == 2) {
      return (port == Port::A && pin == 1) || (port == Port::B && pin == 3);
    } else if constexpr (N == 3) {
      return (port == Port::A && pin == 7) || (port == Port::B && pin == 5) || (port == Port::C && pin == 7);
    } else if constexpr (N == 4) {
      return port == Port::B && pin == 7;
    } else if constexpr (N == 5) {
      return port == Port::A && pin == 1;
    } else {
      return port == Port::C && pin == 7;
    }
  }

private:
  static constexpr bool on_apb2() {
    return N == 1 || N == 8;
  }

  static constexpr std::uint32_t bus_mask() {
    if constexpr (N == 1) {
      return LL_APB2_GRP1_PERIPH_TIM1;
    } else if constexpr (N == 2) {
      return LL_APB1_GRP1_PERIPH_TIM2;
    } else if constexpr (N == 3) {
      return LL_APB1_GRP1_PERIPH_TIM3;
    } else if constexpr (N == 4) {
      return LL_APB1_GRP1_PERIPH_TIM4;
    } else if constexpr (N == 5) {
      return LL_APB1_GRP1_PERIPH_TIM5;
    } else {
      return LL_APB2_GRP1_PERIPH_TIM8;
    }
  }
};

using Tim1 = Instance<1>;
using Tim2 = Instance<2>;
using Tim3 = Instance<3>;
using Tim4 = Instance<4>;
using Tim5 = Instance<5>;
using Tim8 = Instance<8>;

} // namespace timer

} // namespace l3
