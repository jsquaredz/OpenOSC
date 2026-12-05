#pragma once
// The device header of the MCU this build targets: the STM32H7B0 (ZT703S, ZT706S) or, with
// OPENOSC_MCU_AT32F403A, the ZT702S's AT32F403A (vendor/at32). Both bring CMSIS (SCB, NVIC, IRQn_Type).
#if defined(OPENOSC_MCU_AT32F403A)
#include "at32f403a.h"
#else
#include "stm32h7xx.h"
#endif
