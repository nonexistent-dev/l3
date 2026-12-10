#pragma once

#include "./../chips.hpp"

namespace l3 {

namespace gpio {

enum class PinConfig {
  ActiveHigh,
  ActiveLow,
};

template <typename PinT, PinConfig Cfg = PinConfig::ActiveHigh> class OutputPin {
public:
  void on() {
    set_active(true);
  }

  void off() {
    set_active(false);
  }

  void toggle() {
    LL_GPIO_TogglePin(PinT::port_reg(), PinT::pin_mask);
  }

  bool is_on() const {
    bool is_high = static_cast<bool>(LL_GPIO_IsOutputPinSet(PinT::port_reg(), PinT::pin_mask));

    if constexpr (Cfg == PinConfig::ActiveLow) {
      return !is_high;
    } else {
      return is_high;
    }
  }

  bool is_off() const {
    return !is_on();
  }

private:
  void set_active(bool active) {
    bool set_high = active;

    if constexpr (Cfg == PinConfig::ActiveLow) {
      set_high = !set_high;
    }

    if (set_high) {
      LL_GPIO_SetOutputPin(PinT::port_reg(), PinT::pin_mask);
    } else {
      LL_GPIO_ResetOutputPin(PinT::port_reg(), PinT::pin_mask);
    }
  }
};

} // namespace gpio

} // namespace l3
