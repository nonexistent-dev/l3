#pragma once

#include "./../chips.hpp"
#include "./../pin/pin.hpp"
#include "./../util/critical_section.hpp"
#include "./../util/delay.hpp"
#include "./../util/timeout.hpp"
#include "./instance.hpp"

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <span>

namespace l3 {

namespace i2c {

enum class Status : std::uint8_t {
  Ok,
  Busy,
  Nack,
  Timeout,
  InvalidConfig,
};

enum class DutyCycle : std::uint8_t {
  Two,
  SixteenTo9,
};

struct Config {
  std::uint32_t clock_hz = 100'000;
  DutyCycle duty = DutyCycle::Two;
  bool internal_pullup = false;
  std::uint32_t timeout_ms = 10;
  bool auto_recover = true;
};

template <typename T>
concept InstanceType = requires(Port port, std::uint8_t pin) {
  { T::reg() } -> std::same_as<I2C_TypeDef *>;
  { T::enable_clock() };
  { T::reset() };
  { T::gpio_af } -> std::convertible_to<std::uint32_t>;
  { T::can_be_scl(port, pin) } -> std::same_as<bool>;
  { T::can_be_sda(port, pin) } -> std::same_as<bool>;
};

template <typename T>
concept PinType = requires {
  { T::port } -> std::convertible_to<Port>;
  { T::pin_number } -> std::convertible_to<std::uint8_t>;
  { T::pin_mask } -> std::convertible_to<std::uint32_t>;
  { T::port_reg() } -> std::same_as<GPIO_TypeDef *>;
  { T::enable_clock() };
};

template <InstanceType Inst, PinType Scl, PinType Sda> class Master {
  static_assert(Inst::can_be_scl(Scl::port, Scl::pin_number), "This pin cannot be SCL of this I2C instance");
  static_assert(Inst::can_be_sda(Sda::port, Sda::pin_number), "This pin cannot be SDA of this I2C instance");

public:
  constexpr explicit Master(Config config = {}) : config_(config) {
  }

  // Call after SystemClock_Config().
  [[nodiscard]] Status init() {
    Scl::enable_clock();
    Sda::enable_clock();
    Inst::enable_clock();
    return recover();
  }

  [[nodiscard]] Status recover() {
    LL_I2C_Disable(i2c());
    const bool bus_free = release_bus_by_gpio();
    configure_pin_af<Scl>();
    configure_pin_af<Sda>();
    Inst::reset();
    const Status s = configure_peripheral();
    if (s != Status::Ok) {
      return s;
    }
    return bus_free ? Status::Ok : Status::Busy;
  }

  [[nodiscard]] Status write(std::uint8_t addr, std::span<const std::uint8_t> data) {
    Timeout timeout{config_.timeout_ms};
    Status s = begin_write(addr, timeout);
    if (s == Status::Ok) {
      s = transmit(data, timeout);
    }
    if (s == Status::Ok) {
      s = wait_btf_if_sent(!data.empty(), timeout);
    }
    return end_write(s);
  }

  [[nodiscard]] Status read(std::uint8_t addr, std::span<std::uint8_t> data) {
    if (data.empty()) {
      return Status::Ok;
    }
    Timeout timeout{config_.timeout_ms};
    Status s = acquire_bus(timeout);
    if (s == Status::Ok) {
      s = start(addr, Direction::Read, timeout);
    }
    if (s == Status::Ok) {
      s = receive(data, timeout);
    }
    return finish(s);
  }

  [[nodiscard]] Status write_reg(std::uint8_t addr, std::uint8_t reg, std::span<const std::uint8_t> data) {
    Timeout timeout{config_.timeout_ms};
    Status s = begin_write(addr, timeout);
    if (s == Status::Ok) {
      s = transmit(std::span<const std::uint8_t>{&reg, 1}, timeout);
    }
    if (s == Status::Ok) {
      s = transmit(data, timeout);
    }
    if (s == Status::Ok) {
      s = wait_btf_if_sent(true, timeout);
    }
    return end_write(s);
  }

  [[nodiscard]] Status write_reg(std::uint8_t addr, std::uint8_t reg, std::uint8_t value) {
    return write_reg(addr, reg, std::span<const std::uint8_t>{&value, 1});
  }

  [[nodiscard]] Status read_reg(std::uint8_t addr, std::uint8_t reg, std::span<std::uint8_t> data) {
    if (data.empty()) {
      return Status::Ok;
    }
    Timeout timeout{config_.timeout_ms};
    Status s = begin_write(addr, timeout);
    if (s == Status::Ok) {
      s = transmit(std::span<const std::uint8_t>{&reg, 1}, timeout);
    }
    if (s == Status::Ok) {
      s = wait_btf_if_sent(true, timeout);
    }
    if (s == Status::Ok) {
      s = start(addr, Direction::Read, timeout);
    }
    if (s == Status::Ok) {
      s = receive(data, timeout);
    }
    return finish(s);
  }

  [[nodiscard]] Status read_reg(std::uint8_t addr, std::uint8_t reg, std::uint8_t &value) {
    return read_reg(addr, reg, std::span<std::uint8_t>{&value, 1});
  }

  [[nodiscard]] Status probe(std::uint8_t addr) {
    return write(addr, {});
  }

private:
  enum class Direction : std::uint8_t {
    Write = 0,
    Read = 1,
  };

  static constexpr std::uint32_t max_standard_hz = 100'000;
  static constexpr std::uint32_t max_fast_hz = 400'000;
  static constexpr std::uint32_t recovery_half_period_us = 5;

  static I2C_TypeDef *i2c() {
    return Inst::reg();
  }

  static std::uint32_t pclk1_hz() {
    const std::uint32_t ppre1 = (RCC->CFGR & RCC_CFGR_PPRE1) >> RCC_CFGR_PPRE1_Pos;
    const std::uint32_t shift = ppre1 < 4U ? 0U : ppre1 - 3U;
    return SystemCoreClock >> shift;
  }

  Status configure_peripheral() const {
    const std::uint32_t pclk1 = pclk1_hz();
    const std::uint32_t pclk1_mhz = pclk1 / 1'000'000U;
    const bool fast = config_.clock_hz > max_standard_hz;

    if (config_.clock_hz == 0U || config_.clock_hz > max_fast_hz || pclk1_mhz > 50U || pclk1_mhz < (fast ? 4U : 2U)) {
      return Status::InvalidConfig;
    }

    const std::uint32_t duty = config_.duty == DutyCycle::SixteenTo9 ? LL_I2C_DUTYCYCLE_16_9 : LL_I2C_DUTYCYCLE_2;

    LL_I2C_Disable(i2c());
    LL_I2C_SetMode(i2c(), LL_I2C_MODE_I2C);
    LL_I2C_ConfigSpeed(i2c(), pclk1, config_.clock_hz, duty);
    LL_I2C_SetOwnAddress1(i2c(), 0, LL_I2C_OWNADDRESS1_7BIT);
    LL_I2C_Enable(i2c());
    LL_I2C_AcknowledgeNextData(i2c(), LL_I2C_ACK); // ACK cannot be set while PE=0
    return Status::Ok;
  }

  template <PinType P> void configure_pin_common() const {
    LL_GPIO_SetPinOutputType(P::port_reg(), P::pin_mask, LL_GPIO_OUTPUT_OPENDRAIN);
    LL_GPIO_SetPinSpeed(P::port_reg(), P::pin_mask, LL_GPIO_SPEED_FREQ_VERY_HIGH);
    LL_GPIO_SetPinPull(P::port_reg(), P::pin_mask, config_.internal_pullup ? LL_GPIO_PULL_UP : LL_GPIO_PULL_NO);
  }

  template <PinType P> void configure_pin_af() const {
    configure_pin_common<P>();
    if constexpr (P::pin_number < 8) {
      LL_GPIO_SetAFPin_0_7(P::port_reg(), P::pin_mask, Inst::gpio_af);
    } else {
      LL_GPIO_SetAFPin_8_15(P::port_reg(), P::pin_mask, Inst::gpio_af);
    }
    LL_GPIO_SetPinMode(P::port_reg(), P::pin_mask, LL_GPIO_MODE_ALTERNATE);
  }

  template <PinType P> void configure_pin_gpio_high() const {
    LL_GPIO_SetOutputPin(P::port_reg(), P::pin_mask); // avoid a low glitch on switching to output
    configure_pin_common<P>();
    LL_GPIO_SetPinMode(P::port_reg(), P::pin_mask, LL_GPIO_MODE_OUTPUT);
  }

  template <PinType P> static void drive(bool high) {
    if (high) {
      LL_GPIO_SetOutputPin(P::port_reg(), P::pin_mask);
    } else {
      LL_GPIO_ResetOutputPin(P::port_reg(), P::pin_mask);
    }
    delay_us(recovery_half_period_us);
  }

  template <PinType P> static bool is_high() {
    return LL_GPIO_IsInputPinSet(P::port_reg(), P::pin_mask) != 0U;
  }

  static bool wait_scl_high() {
    for (std::uint32_t i = 0; i < 200U; ++i) {
      if (is_high<Scl>()) {
        return true;
      }
      delay_us(recovery_half_period_us);
    }
    return false;
  }

  bool release_bus_by_gpio() const {
    configure_pin_gpio_high<Scl>();
    configure_pin_gpio_high<Sda>();
    delay_us(recovery_half_period_us);

    for (int i = 0; i < 9 && !is_high<Sda>(); ++i) {
      drive<Scl>(false);
      drive<Scl>(true);
      if (!wait_scl_high()) {
        return false;
      }
    }

    // STOP
    drive<Scl>(false);
    drive<Sda>(false);
    drive<Scl>(true);
    drive<Sda>(true);

    return is_high<Scl>() && is_high<Sda>();
  }

  template <typename Cond> static Status wait(Cond cond, Timeout &timeout, bool check_nack = false) {
    while (!cond()) {
      if (check_nack && LL_I2C_IsActiveFlag_AF(i2c())) {
        LL_I2C_ClearFlag_AF(i2c());
        return Status::Nack;
      }
      if (timeout.expired()) {
        return Status::Timeout;
      }
    }
    return Status::Ok;
  }

  static Status wait_idle(Timeout &timeout) {
    LL_I2C_DisableBitPOS(i2c());
    const Status s = wait([] { return !LL_I2C_IsActiveFlag_BUSY(i2c()); }, timeout);
    return s == Status::Timeout ? Status::Busy : s;
  }

  Status acquire_bus(Timeout &timeout) {
    Status s = wait_idle(timeout);
    if (s == Status::Busy && config_.auto_recover && recover() == Status::Ok) {
      timeout = Timeout{config_.timeout_ms};
      s = wait_idle(timeout);
    }
    return s;
  }

  // Leaves ADDR set; the caller clears it.
  static Status start(std::uint8_t addr, Direction dir, Timeout &timeout) {
    LL_I2C_GenerateStartCondition(i2c());
    const Status s = wait([] { return LL_I2C_IsActiveFlag_SB(i2c()) != 0U; }, timeout);
    if (s != Status::Ok) {
      return s;
    }
    LL_I2C_TransmitData8(i2c(), static_cast<std::uint8_t>((addr << 1) | static_cast<std::uint8_t>(dir)));
    return wait([] { return LL_I2C_IsActiveFlag_ADDR(i2c()) != 0U; }, timeout, true);
  }

  Status begin_write(std::uint8_t addr, Timeout &timeout) {
    Status s = acquire_bus(timeout);
    if (s == Status::Ok) {
      s = start(addr, Direction::Write, timeout);
    }
    if (s == Status::Ok) {
      LL_I2C_ClearFlag_ADDR(i2c());
    }
    return s;
  }

  static Status transmit(std::span<const std::uint8_t> data, Timeout &timeout) {
    for (const std::uint8_t byte : data) {
      const Status s = wait([] { return LL_I2C_IsActiveFlag_TXE(i2c()) != 0U; }, timeout, true);
      if (s != Status::Ok) {
        return s;
      }
      LL_I2C_TransmitData8(i2c(), byte);
    }
    return Status::Ok;
  }

  static Status wait_btf_if_sent(bool sent, Timeout &timeout) {
    if (!sent) {
      return Status::Ok;
    }
    return wait([] { return LL_I2C_IsActiveFlag_BTF(i2c()) != 0U; }, timeout, true);
  }

  static Status end_write(Status s) {
    if (s == Status::Ok) {
      LL_I2C_GenerateStopCondition(i2c());
    }
    return finish(s);
  }

  // RM0390 master receiver sequences for N = 1, 2 and > 2. Generates STOP.
  static Status receive(std::span<std::uint8_t> buf, Timeout &timeout) {
    auto rxne = [] { return LL_I2C_IsActiveFlag_RXNE(i2c()) != 0U; };
    auto btf = [] { return LL_I2C_IsActiveFlag_BTF(i2c()) != 0U; };
    const std::size_t n = buf.size();

    if (n == 1) {
      LL_I2C_AcknowledgeNextData(i2c(), LL_I2C_NACK);
      {
        CriticalSection cs;
        LL_I2C_ClearFlag_ADDR(i2c());
        LL_I2C_GenerateStopCondition(i2c());
      }
      const Status s = wait(rxne, timeout);
      if (s != Status::Ok) {
        return s;
      }
      buf[0] = LL_I2C_ReceiveData8(i2c());
      return Status::Ok;
    }

    if (n == 2) {
      LL_I2C_AcknowledgeNextData(i2c(), LL_I2C_NACK);
      LL_I2C_EnableBitPOS(i2c());
      LL_I2C_ClearFlag_ADDR(i2c());
      const Status s = wait(btf, timeout);
      if (s != Status::Ok) {
        return s;
      }
      {
        CriticalSection cs;
        LL_I2C_GenerateStopCondition(i2c());
        buf[0] = LL_I2C_ReceiveData8(i2c());
      }
      buf[1] = LL_I2C_ReceiveData8(i2c());
      LL_I2C_DisableBitPOS(i2c());
      return Status::Ok;
    }

    LL_I2C_AcknowledgeNextData(i2c(), LL_I2C_ACK);
    LL_I2C_ClearFlag_ADDR(i2c());

    std::size_t i = 0;
    while (n - i > 3) {
      const Status s = wait(rxne, timeout);
      if (s != Status::Ok) {
        return s;
      }
      buf[i++] = LL_I2C_ReceiveData8(i2c());
    }

    Status s = wait(btf, timeout);
    if (s != Status::Ok) {
      return s;
    }
    LL_I2C_AcknowledgeNextData(i2c(), LL_I2C_NACK);
    buf[i++] = LL_I2C_ReceiveData8(i2c());

    s = wait(btf, timeout);
    if (s != Status::Ok) {
      return s;
    }
    {
      CriticalSection cs;
      LL_I2C_GenerateStopCondition(i2c());
      buf[i++] = LL_I2C_ReceiveData8(i2c());
    }
    buf[i] = LL_I2C_ReceiveData8(i2c());
    return Status::Ok;
  }

  static Status finish(Status s) {
    if (s != Status::Ok) {
      LL_I2C_GenerateStopCondition(i2c());
      LL_I2C_DisableBitPOS(i2c());
      LL_I2C_AcknowledgeNextData(i2c(), LL_I2C_ACK);
    }
    return s;
  }

  Config config_;
};

} // namespace i2c

} // namespace l3
