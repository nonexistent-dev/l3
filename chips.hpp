#pragma once

#if defined(STM32F446xx)
#include "stm32f446xx.h"
#include "stm32f4xx_ll_gpio.h"
#include "stm32f4xx_ll_i2c.h"
#include "stm32f4xx_ll_tim.h"
#include "stm32f4xx_ll_bus.h"
#else
#error "This chip is not supported"
#endif
