#pragma once

#if defined(STM32F446xx)
#include "chips/stm32f4/pins.hpp"
#else
#error "This chip is not supported"
#endif
