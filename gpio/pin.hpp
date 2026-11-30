#pragma once

#include <cstdint>

#include "gpio.h"

namespace l3 {

namespace gpio {

enum class PinConfig {
  ActiveHigh,
  ActiveLow,
};

class OutputPin {
public:
  explicit OutputPin(GPIO_TypeDef *port, std::uint32_t pin, PinConfig pin_cfg)
      : port_(port), pin_(pin), pin_cfg_(pin_cfg) {
  }

  void on();
  void off();
  void toggle();

  bool is_on() const;
  bool is_off() const;

private:
  GPIO_TypeDef *port_;
  std::uint32_t pin_;
  PinConfig pin_cfg_;

  void set_active(bool active);
};

} // namespace gpio

} // namespace l3
