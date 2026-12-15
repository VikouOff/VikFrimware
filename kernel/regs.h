#pragma once
/* STM32H730 (N0120) registers this kernel touches. Addresses follow RM0468 and
 * the real N0120 hardware / n0120-emu machine model. */
#include <stdint.h>

#define REG(a) (*(volatile uint32_t *)(a))
#define REG16(a) (*(volatile uint16_t *)(a))
#define REG8(a) (*(volatile uint8_t *)(a))

// Cortex-M7 core & caches
#define SYST_CSR REG(0xE000E010u)
#define SYST_RVR REG(0xE000E014u)
#define SYST_CVR REG(0xE000E018u)
#define NVIC_ISER1 REG(0xE000E104u)
#define NVIC_ICER1 REG(0xE000E184u)
#define NVIC_ICPR1 REG(0xE000E284u)
#define SCB_ICSR REG(0xE000ED04u)
#define SCB_VTOR REG(0xE000ED08u)
#define SCB_AIRCR REG(0xE000ED0Cu)
#define SCB_SCR REG(0xE000ED10u)
#define SCB_CCR REG(0xE000ED14u)
#define SCB_SHPR2 REG(0xE000ED1Cu)
#define SCB_SHPR3 REG(0xE000ED20u)
#define SCB_CCSIDR REG(0xE000ED80u)
#define SCB_CSSELR REG(0xE000ED84u)
#define SCB_CPACR REG(0xE000ED88u)
#define FPU_FPCCR REG(0xE000EF34u)
#define SCB_ICIALLU REG(0xE000EF50u)
#define SCB_DCIMVAC REG(0xE000EF5Cu)
#define SCB_DCISW REG(0xE000EF60u)
#define SCB_DCCMVAC REG(0xE000EF68u)
#define ICSR_PENDSVSET (1u << 28)

// Internal Flash ACR
#define FLASH_ACR REG(0x52002000u)

// RCC
#define RCC_BASE 0x58024400u
#define RCC_CR REG(RCC_BASE + 0x00u)
#define RCC_CFGR REG(RCC_BASE + 0x10u)
#define RCC_D1CFGR REG(RCC_BASE + 0x18u)
#define RCC_D2CFGR REG(RCC_BASE + 0x1Cu)
#define RCC_D3CFGR REG(RCC_BASE + 0x20u)
#define RCC_PLLCKSELR REG(RCC_BASE + 0x28u)
#define RCC_PLLCFGR REG(RCC_BASE + 0x2Cu)
#define RCC_PLL1DIVR REG(RCC_BASE + 0x30u)
#define RCC_PLL1FRACR REG(RCC_BASE + 0x34u)
#define RCC_PLL2DIVR REG(RCC_BASE + 0x38u)
#define RCC_PLL2FRACR REG(RCC_BASE + 0x3Cu)
#define RCC_D1CCIPR REG(RCC_BASE + 0x4Cu)
#define RCC_D2CCIP2R REG(RCC_BASE + 0x54u)
#define RCC_RSR REG(RCC_BASE + 0xD0u)
#define RCC_AHB3ENR REG(RCC_BASE + 0xD4u)
#define RCC_AHB1ENR REG(RCC_BASE + 0xD8u)
#define RCC_AHB2ENR REG(RCC_BASE + 0xDCu)
#define RCC_AHB4ENR REG(RCC_BASE + 0xE0u)
#define RCC_APB4ENR REG(RCC_BASE + 0xF4u)
#define RSR_RMVF (1u << 16)
#define RSR_SFTRSTF (1u << 24)
#define RSR_IWDG1RSTF (1u << 26)

// SYSCFG & EXTI
#define SYSCFG_EXTICR3 REG(0x58000410u)
#define EXTI_BASE 0x58000000u
#define EXTI_RTSR1 REG(EXTI_BASE + 0x00u)
#define EXTI_FTSR1 REG(EXTI_BASE + 0x04u)
#define EXTI_CPUIMR1 REG(EXTI_BASE + 0x80u)
#define EXTI_CPUEMR1 REG(EXTI_BASE + 0x84u)
#define EXTI_CPUPR1 REG(EXTI_BASE + 0x88u)

// GPIO
#define GPIO_BASE(port) (0x58020000u + 0x400u * (port))
#define GPIO_MODER(p) REG(GPIO_BASE(p) + 0x00u)
#define GPIO_OTYPER(p) REG(GPIO_BASE(p) + 0x04u)
#define GPIO_OSPEEDR(p) REG(GPIO_BASE(p) + 0x08u)
#define GPIO_PUPDR(p) REG(GPIO_BASE(p) + 0x0Cu)
#define GPIO_IDR(p) REG(GPIO_BASE(p) + 0x10u)
#define GPIO_ODR(p) REG(GPIO_BASE(p) + 0x14u)
#define GPIO_BSRR(p) REG(GPIO_BASE(p) + 0x18u)
#define GPIO_AFRL(p) REG(GPIO_BASE(p) + 0x20u)
#define GPIO_AFRH(p) REG(GPIO_BASE(p) + 0x24u)
enum { PA = 0, PB, PC, PD, PE };

// PWR
#define PWR_BASE 0x58024800u
#define PWR_CR3 REG(PWR_BASE + 0x0Cu)
#define PWR_CPUCR REG(PWR_BASE + 0x10u)
#define PWR_D3CR REG(PWR_BASE + 0x18u)
#define PWR_WKUPCR REG(PWR_BASE + 0x20u)
#define PWR_WKUPEPR REG(PWR_BASE + 0x28u)

// OCTOSPI1, in front of the 8 MiB NOR flash
#define OSPI_BASE 0x52005000u
#define OSPI_CR REG(OSPI_BASE + 0x00u)
#define OSPI_DCR1 REG(OSPI_BASE + 0x08u)
#define OSPI_DCR2 REG(OSPI_BASE + 0x0Cu)
#define OSPI_SR REG(OSPI_BASE + 0x20u)
#define OSPI_FCR REG(OSPI_BASE + 0x24u)
#define OSPI_DLR REG(OSPI_BASE + 0x40u)
#define OSPI_AR REG(OSPI_BASE + 0x48u)
#define OSPI_DR REG(OSPI_BASE + 0x50u)
#define OSPI_DR8 REG8(OSPI_BASE + 0x50u)
#define OSPI_CCR REG(OSPI_BASE + 0x100u)
#define OSPI_TCR REG(OSPI_BASE + 0x108u)
#define OSPI_IR REG(OSPI_BASE + 0x110u)
#define OSPI_ABR REG(OSPI_BASE + 0x120u)

// FMC & ST7789V panel on bank 1: A16 (byte address bit 17) selects data
#define FMC_BCR1 REG(0x52004000u)
#define FMC_BTR1 REG(0x52004004u)
#define FMC_BWTR1 REG(0x52004104u)
#define LCD_CMD REG16(0x60000000u)
#define LCD_DATA REG16(0x60020000u)

// VREFBUF, ADC1 (N0120 battery on PB0 = ADC1_IN9), CRC, RNG
#define VREFBUF_CSR REG(0x58003C00u)
#define ADC1_BASE 0x40022000u
#define ADC1_ISR REG(ADC1_BASE + 0x00u)
#define ADC1_CR REG(ADC1_BASE + 0x08u)
#define ADC1_SMPR1 REG(ADC1_BASE + 0x14u)
#define ADC1_PCSEL REG(ADC1_BASE + 0x1Cu)
#define ADC1_SQR1 REG(ADC1_BASE + 0x30u)
#define ADC1_DR REG(ADC1_BASE + 0x40u)
#define CRC_DR REG(0x58024C00u)
#define CRC_DR8 REG8(0x58024C00u)
#define CRC_CR REG(0x58024C08u)
#define RNG_CR REG(0x48021800u)
#define RNG_SR REG(0x48021804u)
#define RNG_DR REG(0x48021808u)

// USB OTG_HS (DWC2) used as a full-speed device
#define OTG_BASE 0x40040000u
#define OTG_GAHBCFG REG(OTG_BASE + 0x008u)
#define OTG_GUSBCFG REG(OTG_BASE + 0x00Cu)
#define OTG_GRSTCTL REG(OTG_BASE + 0x010u)
#define OTG_GINTSTS REG(OTG_BASE + 0x014u)
#define OTG_GINTMSK REG(OTG_BASE + 0x018u)
#define OTG_GRXFSIZ REG(OTG_BASE + 0x024u)
#define OTG_DIEPTXF0 REG(OTG_BASE + 0x028u)
#define OTG_GCCFG REG(OTG_BASE + 0x038u)
#define OTG_DCFG REG(OTG_BASE + 0x800u)
#define OTG_DCTL REG(OTG_BASE + 0x804u)
#define OTG_DIEPMSK REG(OTG_BASE + 0x810u)
#define OTG_DAINTMSK REG(OTG_BASE + 0x81Cu)
#define OTG_PCGCCTL REG(OTG_BASE + 0xE00u)

// Internal flash word holding ~PCB version
#define PCB_VERSION_WORD REG(0x0807FA00u)
// 96-bit unique device ID
#define UNIQUE_ID_ADDR 0x1FF1E800u
