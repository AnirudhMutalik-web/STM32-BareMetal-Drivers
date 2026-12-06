/* Minimal STM32F103 register definitions (RM0008).
 * On target: real peripheral addresses.
 * With -DHOST_TEST: "peripherals" are plain structs in RAM so unit tests
 * can inspect exactly what the driver wrote. */
#ifndef STM32F103_REGS_H
#define STM32F103_REGS_H

#include <stdint.h>

typedef struct {
    volatile uint32_t CRL, CRH, IDR, ODR, BSRR, BRR, LCKR;
} GPIO_TypeDef;

typedef struct {
    volatile uint32_t CR, CFGR, CIR, APB2RSTR, APB1RSTR,
                      AHBENR, APB2ENR, APB1ENR, BDCR, CSR;
} RCC_TypeDef;

typedef struct {
    volatile uint32_t ACR, KEYR, OPTKEYR, SR, CR, AR, RESERVED, OBR, WRPR;
} FLASH_TypeDef;

typedef struct {
    volatile uint32_t CTRL, LOAD, VAL, CALIB;
} SysTick_TypeDef;

/* RCC bits */
#define RCC_CR_HSEON      (1u << 16)
#define RCC_CR_HSERDY     (1u << 17)
#define RCC_CR_PLLON      (1u << 24)
#define RCC_CR_PLLRDY     (1u << 25)
#define RCC_CFGR_SW_MASK  (3u << 0)
#define RCC_CFGR_SW_PLL   (2u << 0)
#define RCC_CFGR_SWS_MASK (3u << 2)
#define RCC_CFGR_SWS_PLL  (2u << 2)
#define RCC_CFGR_PPRE1_MASK (7u << 8)
#define RCC_CFGR_PPRE1_DIV2 (4u << 8)
#define RCC_CFGR_PLLSRC   (1u << 16)
#define RCC_CFGR_PLLMUL_MASK (0xFu << 18)
#define RCC_CFGR_PLLMUL9  (7u << 18)
/* FLASH ACR bits */
#define FLASH_ACR_LATENCY_MASK (7u << 0)
#define FLASH_ACR_LATENCY_2    (2u << 0)
#define FLASH_ACR_PRFTBE       (1u << 4)
/* SysTick CTRL bits */
#define SYSTICK_CTRL_ENABLE    (1u << 0)
#define SYSTICK_CTRL_TICKINT   (1u << 1)
#define SYSTICK_CTRL_CLKSOURCE (1u << 2)

#define RCC_APB2ENR_IOPAEN (1u << 2)   /* GPIOB = bit 3, GPIOC = bit 4 */

#ifdef HOST_TEST
extern GPIO_TypeDef mock_gpioa, mock_gpiob, mock_gpioc;
extern RCC_TypeDef  mock_rcc;
extern FLASH_TypeDef mock_flash;
extern SysTick_TypeDef mock_systick;
#define GPIOA (&mock_gpioa)
#define GPIOB (&mock_gpiob)
#define GPIOC (&mock_gpioc)
#define RCC   (&mock_rcc)
#define FLASH (&mock_flash)
#define SysTick (&mock_systick)
#else
#define GPIOA ((GPIO_TypeDef *)0x40010800UL)
#define GPIOB ((GPIO_TypeDef *)0x40010C00UL)
#define GPIOC ((GPIO_TypeDef *)0x40011000UL)
#define RCC   ((RCC_TypeDef  *)0x40021000UL)
#define FLASH ((FLASH_TypeDef *)0x40022000UL)
#define SysTick ((SysTick_TypeDef *)0xE000E010UL)
#endif

#endif
