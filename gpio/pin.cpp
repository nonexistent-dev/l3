#include "pin.hpp"

void l3::gpio::OutputPin::on() {
  set_active(true);
}

void l3::gpio::OutputPin::off() {
  set_active(false);
}

bool l3::gpio::OutputPin::is_on() const {
  bool is_high = static_cast<bool>(LL_GPIO_IsOutputPinSet(port_, pin_));

  if (pin_cfg_ == PinConfig::ActiveLow) {
    return !is_high;
  }

  return is_high;
}

bool l3::gpio::OutputPin::is_off() const {
  return !is_on();
}

void l3::gpio::OutputPin::toggle() {
  set_active(!is_on());
}

void l3::gpio::OutputPin::set_active(bool active) {
  bool set_high = active;

  if (pin_cfg_ == PinConfig::ActiveLow) {
    set_high = !set_high;
  }

  if (set_high) {
    LL_GPIO_SetOutputPin(port_, pin_);
  } else {
    LL_GPIO_ResetOutputPin(port_, pin_);
  }
}
