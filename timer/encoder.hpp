#pragma once

#include "./../chips.hpp"
#include "./../pin/pin.hpp"
#include "./instance.hpp"

#include <array>
#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace l3 {

namespace timer {

enum class Status : std::uint8_t {
  Ok,
  InvalidConfig,
};

enum class EncoderMode : std::uint8_t {
  X2Ti1,  // count on CH1 edges
  X2Ti2,  // count on CH2 edges
  X4Ti12, // count on both CH1 and CH2 edges
};

enum class Pull : std::uint8_t {
  None,
  Up,
  Down,
};

struct EncoderConfig {
  EncoderMode mode = EncoderMode::X4Ti12;
  bool invert = false;     // reverse the counting direction
  std::uint8_t filter = 0; // input filter ICxF (0-15)
  Pull pull = Pull::None;
};

template <typename T>
concept InstanceType = requires(Port port, std::uint8_t pin) {
  typename T::Counter;
  requires std::unsigned_integral<typename T::Counter>;
  { T::reg() } -> std::same_as<TIM_TypeDef *>;
  { T::enable_clock() };
  { T::reset() };
  { T::gpio_af } -> std::convertible_to<std::uint32_t>;
  { T::can_be_ch1(port, pin) } -> std::same_as<bool>;
  { T::can_be_ch2(port, pin) } -> std::same_as<bool>;
};

template <typename T>
concept PinType = requires {
  { T::port } -> std::convertible_to<Port>;
  { T::pin_number } -> std::convertible_to<std::uint8_t>;
  { T::pin_mask } -> std::convertible_to<std::uint32_t>;
  { T::port_reg() } -> std::same_as<GPIO_TypeDef *>;
  { T::enable_clock() };
};

template <InstanceType Inst, PinType ChA, PinType ChB> class Encoder {
  static_assert(Inst::can_be_ch1(ChA::port, ChA::pin_number), "This pin cannot be CH1 of this timer instance");
  static_assert(Inst::can_be_ch2(ChB::port, ChB::pin_number), "This pin cannot be CH2 of this timer instance");

public:
  using Counter = typename Inst::Counter;
  using Delta = std::make_signed_t<Counter>;

  constexpr explicit Encoder(EncoderConfig config = {}) : config_(config) {
  }

  // Configures the pins and the timer, then starts counting from 0.
  [[nodiscard]] Status init() {
    if (config_.filter >= filter_table.size()) {
      return Status::InvalidConfig;
    }

    ChA::enable_clock();
    ChB::enable_clock();
    Inst::enable_clock();
    Inst::reset();

    configure_pin_af<ChA>();
    configure_pin_af<ChB>();

    LL_TIM_DisableCounter(tim());
    LL_TIM_SetCounterMode(tim(), LL_TIM_COUNTERMODE_UP);
    LL_TIM_SetClockDivision(tim(), LL_TIM_CLOCKDIVISION_DIV1);
    LL_TIM_SetPrescaler(tim(), 0);
    LL_TIM_SetAutoReload(tim(), std::numeric_limits<Counter>::max());

    configure_channel(LL_TIM_CHANNEL_CH1, config_.invert);
    configure_channel(LL_TIM_CHANNEL_CH2, false);
    LL_TIM_SetEncoderMode(tim(), encoder_mode());

    LL_TIM_GenerateEvent_UPDATE(tim()); // load PSC/ARR
    LL_TIM_ClearFlag_UPDATE(tim());
    LL_TIM_CC_EnableChannel(tim(), LL_TIM_CHANNEL_CH1 | LL_TIM_CHANNEL_CH2);

    reset();
    LL_TIM_EnableCounter(tim());
    return Status::Ok;
  }

  Counter count() const {
    return static_cast<Counter>(LL_TIM_GetCounter(tim()));
  }

  void set_count(Counter value) {
    LL_TIM_SetCounter(tim(), value);
    last_ = value;
  }

  void reset() {
    set_count(0);
  }

  // Signed counts since the previous call (or reset). Handles counter wrap-around
  // as long as it is called before the counter moves by half its range.
  Delta delta() {
    const Counter now = count();
    const auto diff = static_cast<Delta>(static_cast<Counter>(now - last_));
    last_ = now;
    return diff;
  }

  bool is_counting_down() const {
    return LL_TIM_GetDirection(tim()) == LL_TIM_COUNTERDIRECTION_DOWN;
  }

private:
  // Indexed by ICxF value.
  static constexpr std::array<std::uint32_t, 16> filter_table = {
      LL_TIM_IC_FILTER_FDIV1,     LL_TIM_IC_FILTER_FDIV1_N2,  LL_TIM_IC_FILTER_FDIV1_N4,  LL_TIM_IC_FILTER_FDIV1_N8,
      LL_TIM_IC_FILTER_FDIV2_N6,  LL_TIM_IC_FILTER_FDIV2_N8,  LL_TIM_IC_FILTER_FDIV4_N6,  LL_TIM_IC_FILTER_FDIV4_N8,
      LL_TIM_IC_FILTER_FDIV8_N6,  LL_TIM_IC_FILTER_FDIV8_N8,  LL_TIM_IC_FILTER_FDIV16_N5, LL_TIM_IC_FILTER_FDIV16_N6,
      LL_TIM_IC_FILTER_FDIV16_N8, LL_TIM_IC_FILTER_FDIV32_N5, LL_TIM_IC_FILTER_FDIV32_N6, LL_TIM_IC_FILTER_FDIV32_N8,
  };

  static TIM_TypeDef *tim() {
    return Inst::reg();
  }

  std::uint32_t encoder_mode() const {
    switch (config_.mode) {
    case EncoderMode::X2Ti1:
      return LL_TIM_ENCODERMODE_X2_TI1;
    case EncoderMode::X2Ti2:
      return LL_TIM_ENCODERMODE_X2_TI2;
    case EncoderMode::X4Ti12:
    default:
      return LL_TIM_ENCODERMODE_X4_TI12;
    }
  }

  std::uint32_t gpio_pull() const {
    switch (config_.pull) {
    case Pull::Up:
      return LL_GPIO_PULL_UP;
    case Pull::Down:
      return LL_GPIO_PULL_DOWN;
    case Pull::None:
    default:
      return LL_GPIO_PULL_NO;
    }
  }

  void configure_channel(std::uint32_t channel, bool inverted) const {
    LL_TIM_IC_SetActiveInput(tim(), channel, LL_TIM_ACTIVEINPUT_DIRECTTI);
    LL_TIM_IC_SetPrescaler(tim(), channel, LL_TIM_ICPSC_DIV1);
    LL_TIM_IC_SetFilter(tim(), channel, filter_table[config_.filter]);
    LL_TIM_IC_SetPolarity(tim(), channel, inverted ? LL_TIM_IC_POLARITY_FALLING : LL_TIM_IC_POLARITY_RISING);
  }

  template <PinType P> void configure_pin_af() const {
    LL_GPIO_SetPinPull(P::port_reg(), P::pin_mask, gpio_pull());
    LL_GPIO_SetPinSpeed(P::port_reg(), P::pin_mask, LL_GPIO_SPEED_FREQ_LOW);
    if constexpr (P::pin_number < 8) {
      LL_GPIO_SetAFPin_0_7(P::port_reg(), P::pin_mask, Inst::gpio_af);
    } else {
      LL_GPIO_SetAFPin_8_15(P::port_reg(), P::pin_mask, Inst::gpio_af);
    }
    LL_GPIO_SetPinMode(P::port_reg(), P::pin_mask, LL_GPIO_MODE_ALTERNATE);
  }

  EncoderConfig config_;
  Counter last_ = 0;
};

} // namespace timer

} // namespace l3
