#pragma once

#include "./../chips.hpp"

namespace l3 {

namespace gpio {

enum class PinConfig {
  ActiveHigh,
  ActiveLow,
};

template <typename PinT> class OutputPin {
public:
  explicit OutputPin(PinConfig pin_cfg) : pin_cfg_(pin_cfg) {
  }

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

    if (pin_cfg_ == PinConfig::ActiveLow) {
      return !is_high;
    }

    return is_high;
  }

  bool is_off() const {
    return !is_on();
  }

private:
  PinConfig pin_cfg_;

  void set_active(bool active) {
    bool set_high = active;

    if (pin_cfg_ == PinConfig::ActiveLow) {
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
