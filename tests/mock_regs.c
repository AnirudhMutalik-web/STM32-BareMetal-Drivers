#include "stm32f103_regs.h"
GPIO_TypeDef mock_gpioa, mock_gpiob, mock_gpioc;
RCC_TypeDef  mock_rcc;
FLASH_TypeDef mock_flash;
SysTick_TypeDef mock_systick;
USART_TypeDef mock_usart1, mock_usart2, mock_usart3;
NVIC_TypeDef  mock_nvic;
TIM_TypeDef mock_tim2, mock_tim3, mock_tim4;
EXTI_TypeDef mock_exti;
AFIO_TypeDef mock_afio;
ADC_TypeDef mock_adc1;
SPI_TypeDef mock_spi1, mock_spi2;
I2C_TypeDef mock_i2c1, mock_i2c2;
