/* Vik Open-Source Stage-0 Bootloader for the NumWorks N0120 (STM32H730).
 *
 * Lives in internal flash at 0x08000000 (512 KiB):
 *  1. Brings up the STM32H730 N0120 board: PWR (SMPS/VOS0/USB33D), FLASH_ACR,
 *     RCC (PLL1 540 MHz CPU / 270 MHz AHB / 135 MHz APB, PLL2 100 MHz OCTOSPI,
 *     HSI48 48 MHz USB), GPIOA-E (keypad, FMC LCD, OCTOSPI1, backlight, rails),
 *     FMC Bank 1 (16-bit ST7789V), and OCTOSPI1 (Quad Fast Read 0xEB).
 *  2. Checks keypad key '6' (row 6, col 2). If held, or if neither Slot B
 *     (0x90400000) nor Slot A (0x90000000) holds a valid kernel header, enters
 *     the clean-room USB OTG_HS DFU 1.1 / DfuSe Rescue Mode with LCD status UI.
 *  3. Otherwise boots Slot B (preferred for Vik custom firmware) or falls back
 *     to Slot A.
 *  4. Provides PCB version (~0x1a4) at 0x0807FA00 and the 13-entry Epsilon
 *     trampoline table at 0x0807FC00. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define REG(a) (*(volatile uint32_t *)(a))
#define REG16(a) (*(volatile uint16_t *)(a))
#define REG8(a) (*(volatile uint8_t *)(a))

/* Core */
#define SCB_VTOR REG(0xE000ED08u)
#define SCB_AIRCR REG(0xE000ED0Cu)
#define SCB_CCR REG(0xE000ED14u)
#define SCB_ICIALLU REG(0xE000EF50u)
#define SCB_CSSELR REG(0xE000ED84u)
#define SCB_CCSIDR REG(0xE000ED80u)
#define SCB_DCISW REG(0xE000EF60u)
#define SCB_DCCISW REG(0xE000EF74u)
#define SYST_CSR REG(0xE000E010u)
#define SYST_RVR REG(0xE000E014u)
#define SYST_CVR REG(0xE000E018u)

/* Flash / PWR / RCC */
#define FLASH_ACR REG(0x52002000u)
#define PWR_CR3 REG(0x5802480Cu)
#define PWR_D3CR REG(0x58024818u)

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
#define RCC_AHB3ENR REG(RCC_BASE + 0xD4u)
#define RCC_AHB1ENR REG(RCC_BASE + 0xD8u)
#define RCC_AHB2ENR REG(RCC_BASE + 0xDCu)
#define RCC_AHB4ENR REG(RCC_BASE + 0xE0u)
#define RCC_APB4ENR REG(RCC_BASE + 0xF4u)

/* GPIO */
#define GPIO_BASE(p) (0x58020000u + 0x400u * (p))
#define GPIO_MODER(p) REG(GPIO_BASE(p) + 0x00u)
#define GPIO_OTYPER(p) REG(GPIO_BASE(p) + 0x04u)
#define GPIO_OSPEEDR(p) REG(GPIO_BASE(p) + 0x08u)
#define GPIO_PUPDR(p) REG(GPIO_BASE(p) + 0x0Cu)
#define GPIO_IDR(p) REG(GPIO_BASE(p) + 0x10u)
#define GPIO_ODR(p) REG(GPIO_BASE(p) + 0x14u)
#define GPIO_BSRR(p) REG(GPIO_BASE(p) + 0x18u)
#define GPIO_AFRL(p) REG(GPIO_BASE(p) + 0x20u)
#define GPIO_AFRH(p) REG(GPIO_BASE(p) + 0x24u)
enum { PA = 0, PB = 1, PC = 2, PD = 3, PE = 4 };

/* FMC & ST7789V */
#define FMC_BCR1 REG(0x52004000u)
#define FMC_BTR1 REG(0x52004004u)
#define FMC_BWTR1 REG(0x52004104u)
#define LCD_CMD REG16(0x60000000u)
#define LCD_DATA REG16(0x60020000u)

/* OCTOSPI1 */
#define OSPI_BASE 0x52005000u
#define OSPI_CR REG(OSPI_BASE + 0x00u)
#define OSPI_DCR1 REG(OSPI_BASE + 0x08u)
#define OSPI_DCR2 REG(OSPI_BASE + 0x0Cu)
#define OSPI_SR REG(OSPI_BASE + 0x20u)
#define OSPI_FCR REG(OSPI_BASE + 0x24u)
#define OSPI_DLR REG(OSPI_BASE + 0x40u)
#define OSPI_AR REG(OSPI_BASE + 0x48u)
#define OSPI_DR8 REG8(OSPI_BASE + 0x50u)
#define OSPI_CCR REG(OSPI_BASE + 0x100u)
#define OSPI_TCR REG(OSPI_BASE + 0x108u)
#define OSPI_IR REG(OSPI_BASE + 0x110u)
#define OSPI_ABR REG(OSPI_BASE + 0x120u)

/* USB OTG_HS (DWC2) */
#define OTG_BASE 0x40040000u
#define OTG_GAHBCFG REG(OTG_BASE + 0x008u)
#define OTG_GUSBCFG REG(OTG_BASE + 0x00Cu)
#define OTG_GRSTCTL REG(OTG_BASE + 0x010u)
#define OTG_GINTSTS REG(OTG_BASE + 0x014u)
#define OTG_GINTMSK REG(OTG_BASE + 0x018u)
#define OTG_GRXSTSP REG(OTG_BASE + 0x020u)
#define OTG_GRXFSIZ REG(OTG_BASE + 0x024u)
#define OTG_DIEPTXF0 REG(OTG_BASE + 0x028u)
#define OTG_GCCFG REG(OTG_BASE + 0x038u)
#define OTG_DCFG REG(OTG_BASE + 0x800u)
#define OTG_DCTL REG(OTG_BASE + 0x804u)
#define OTG_DIEPMSK REG(OTG_BASE + 0x810u)
#define OTG_DOEPMSK REG(OTG_BASE + 0x814u)
#define OTG_DAINTMSK REG(OTG_BASE + 0x81Cu)
#define OTG_DIEPCTL0 REG(OTG_BASE + 0x900u)
#define OTG_DIEPINT0 REG(OTG_BASE + 0x908u)
#define OTG_DIEPTSIZ0 REG(OTG_BASE + 0x910u)
#define OTG_DOEPCTL0 REG(OTG_BASE + 0xB00u)
#define OTG_DOEPINT0 REG(OTG_BASE + 0xB08u)
#define OTG_DOEPTSIZ0 REG(OTG_BASE + 0xB10u)
#define OTG_PCGCCTL REG(OTG_BASE + 0xE00u)
#define OTG_DFIFO0 REG(OTG_BASE + 0x1000u)

#define SLOT_A_BASE 0x90000000u
#define SLOT_B_BASE 0x90400000u
#define EXT_FLASH_SIZE 0x800000u
#define KERNEL_MAGIC 0xDEC00DF0u

extern uint32_t _s0_data_load, _s0_data_start, _s0_data_end;
extern uint32_t _s0_bss_start, _s0_bss_end, _s0_stack_top;

void stage0_reset(void);
static void stage0_hang(void) {
  for (;;) {
    __asm__ volatile("wfi");
  }
}

__attribute__((section(".vectors"), used)) void (*const stage0_vectors[16])(void) = {
    (void (*)(void))&_s0_stack_top, stage0_reset, stage0_hang, stage0_hang, stage0_hang,
    stage0_hang, stage0_hang, 0, 0, 0, 0, stage0_hang, stage0_hang, 0, stage0_hang, stage0_hang,
};

struct VikBootHeader {
  char magic[8];
  uint32_t version;
  uint32_t flags;
};

__attribute__((section(".vik_boot_header"), used)) const struct VikBootHeader k_vik_boot_header = {
    {'V', 'I', 'K', 'B', 'O', 'O', 'T', '1'},
    0x00010000u,
    0x00000001u,
};

/* ---- Helpers ---- */
static void delay_us(uint32_t us) {
  /* SysTick runs at 540 MHz once PLL1 is active (540 cycles/us). */
  uint32_t ticks = us * 540u;
  while (ticks > 0) {
    uint32_t step = ticks > 0x00FFFFFFu ? 0x00FFFFFFu : ticks;
    SYST_RVR = step - 1u;
    SYST_CVR = 0;
    SYST_CSR = 5u; /* processor clock, enable, no IRQ */
    while (!(SYST_CSR & (1u << 16))) {
    }
    ticks -= step;
  }
  SYST_CSR = 0;
}

static void delay_ms(uint32_t ms) {
  while (ms--) {
    delay_us(1000u);
  }
}

static void cache_invalidate_all(void) {
  __asm__ volatile("dsb; isb");
  SCB_ICIALLU = 0;
  SCB_CSSELR = 0;
  __asm__ volatile("dsb");
  uint32_t ccsidr = SCB_CCSIDR;
  uint32_t sets = ((ccsidr >> 13) & 0x7FFFu) + 1u;
  uint32_t ways = ((ccsidr >> 3) & 0x3FFu) + 1u;
  for (uint32_t s = 0; s < sets; s++) {
    for (uint32_t w = 0; w < ways; w++) {
      SCB_DCISW = (w << 30) | (s << 5);
    }
  }
  __asm__ volatile("dsb; isb");
}

/* ---- GPIO helpers ---- */
static void gpio_af(int port, int pin, int af, int speed) {
  GPIO_OSPEEDR(port) = (GPIO_OSPEEDR(port) & ~(3u << (2 * pin))) | ((uint32_t)speed << (2 * pin));
  GPIO_MODER(port) = (GPIO_MODER(port) & ~(3u << (2 * pin))) | (2u << (2 * pin));
  GPIO_PUPDR(port) &= ~(3u << (2 * pin));
  if (pin < 8) {
    GPIO_AFRL(port) = (GPIO_AFRL(port) & ~(0xFu << (4 * pin))) | ((uint32_t)af << (4 * pin));
  } else {
    GPIO_AFRH(port) =
        (GPIO_AFRH(port) & ~(0xFu << (4 * (pin - 8)))) | ((uint32_t)af << (4 * (pin - 8)));
  }
}

static void gpio_out(int port, int pin, bool od, bool high) {
  GPIO_MODER(port) = (GPIO_MODER(port) & ~(3u << (2 * pin))) | (1u << (2 * pin));
  if (od) {
    GPIO_OTYPER(port) |= (1u << pin);
  } else {
    GPIO_OTYPER(port) &= ~(1u << pin);
  }
  GPIO_PUPDR(port) &= ~(3u << (2 * pin));
  GPIO_BSRR(port) = high ? (1u << pin) : (1u << (pin + 16));
}

static void gpio_in(int port, int pin, int pull) {
  GPIO_MODER(port) &= ~(3u << (2 * pin));
  GPIO_PUPDR(port) = (GPIO_PUPDR(port) & ~(3u << (2 * pin))) | ((uint32_t)pull << (2 * pin));
}

/* ---- Full STM32H730 N0120 Clocks & Board Init ---- */
static void hw_init_clocks(void) {
  /* Flash wait states for 270 MHz AXI (3 WS, WRHIGHFREQ = 3). */
  FLASH_ACR = 0x00000033u;
  /* Switch SYSCLK to HSI if not already. */
  RCC_CFGR = 0;
  while (((RCC_CFGR >> 3) & 7u) != 0) {
  }
  /* Power supply config (N0120 SMPS + USB33D) and VOS0 for 540 MHz. */
  PWR_CR3 = 0x01000044u;
  PWR_D3CR = 0x00002000u;
  while (!(PWR_D3CR & (1u << 13))) {
  }
  /* Turn off PLL1/2 before reconfiguring. */
  RCC_CR &= ~((1u << 24) | (1u << 26));
  while (RCC_CR & ((1u << 25) | (1u << 27))) {
  }
  /* HSI = 64 MHz / 8 = 8 MHz (HSIDIV = 3). */
  RCC_CR = (RCC_CR & ~(3u << 3)) | (3u << 3) | (1u << 0);
  while (!(RCC_CR & (1u << 2))) {
  }
  /* PLL1: 8 MHz / 4 * 270 = 540 MHz (P=1 -> 540 MHz CPU, Q=2 -> 270 MHz FMC).
   * PLL2: 8 MHz / 2 * 50 = 200 MHz (R=2 -> 100 MHz OCTOSPI). */
  RCC_PLLCKSELR = 0x00002040u;
  RCC_PLL1DIVR = 0x0002010Du;
  RCC_PLL1FRACR = 0;
  RCC_PLL2DIVR = 0x01002031u;
  RCC_PLL2FRACR = 0;
  RCC_PLLCFGR = 0x003F0090u;
  /* Bus dividers: CPU=540, AHB=270, APB1/2/3/4=135 MHz. */
  RCC_D1CFGR = 0x00000048u;
  RCC_D2CFGR = 0x00000440u;
  RCC_D3CFGR = 0x00000040u;
  /* Enable PLL1, PLL2, HSI48 (48 MHz for USB). */
  RCC_CR |= (1u << 24) | (1u << 26) | (1u << 12);
  while ((RCC_CR & ((1u << 25) | (1u << 27) | (1u << 13))) !=
         ((1u << 25) | (1u << 27) | (1u << 13))) {
  }
  /* Select PLL1 as SYSCLK. */
  RCC_CFGR = (RCC_CFGR & ~7u) | 3u;
  while (((RCC_CFGR >> 3) & 7u) != 3u) {
  }
  /* Kernel clocks: FMC=PLL1Q, OCTOSPI=PLL2R, USB=HSI48. */
  RCC_D1CCIPR = 0x00000021u;
  RCC_D2CCIP2R = 0x00300000u;
  /* Enable peripheral clocks: GPIOA-E + CRC + ADC3, FMC + OCTOSPI1, ADC12 + OTG_HS, RNG, SYSCFG + VREFBUF. */
  RCC_AHB4ENR |= 0x0128001Fu;
  RCC_AHB3ENR |= (1u << 12) | (1u << 14);
  RCC_AHB1ENR |= (1u << 5) | (1u << 25);
  RCC_AHB2ENR |= (1u << 6);
  RCC_APB4ENR |= (1u << 1) | (1u << 15);
  __asm__ volatile("dsb; isb");
}

static void hw_init_gpio_fmc_ospi(void) {
  /* Board power / LCD reset & power rails. */
  gpio_out(PE, 4, false, true);
  gpio_out(PE, 5, false, true);
  gpio_out(PC, 13, false, true);
  gpio_out(PB, 11, false, true);

  /* Keypad rows (PA open-drain, idle high) and columns (PC pull-up). */
  static const uint8_t rows[9] = {1, 0, 2, 3, 6, 7, 8, 10, 15};
  static const uint8_t cols[6] = {1, 9, 11, 4, 5, 6};
  for (int i = 0; i < 9; i++) gpio_out(PA, rows[i], true, true);
  for (int i = 0; i < 6; i++) gpio_in(PC, cols[i], 1);
  gpio_in(PC, 10, 1); /* Battery charger status */

  /* OCTOSPI1 pins (STM32H730 N0120 PCB): CLK=PB2, NCS=PB10, IO0=PB12, IO1=PD12, IO2=PB13, IO3=PD13 */
  gpio_af(PB, 2, 9, 2);
  gpio_af(PB, 10, 9, 2);
  gpio_af(PB, 12, 12, 2);
  gpio_af(PD, 12, 9, 2);
  gpio_af(PB, 13, 4, 2);
  gpio_af(PD, 13, 9, 2);

  /* FMC 16-bit LCD bus pins (STM32H730VBT6 N0120 mapping). */
  gpio_af(PC, 7, 9, 1);   /* FMC_NE1 */
  gpio_af(PD, 11, 12, 1); /* FMC_A16 (DCX) */
  gpio_af(PD, 4, 12, 1);  /* FMC_NOE */
  gpio_af(PD, 5, 12, 1);  /* FMC_NWE */
  gpio_af(PD, 14, 12, 1); /* D0 */
  gpio_af(PD, 15, 12, 1); /* D1 */
  gpio_af(PD, 0, 12, 1);  /* D2 */
  gpio_af(PD, 1, 12, 1);  /* D3 */
  gpio_af(PE, 7, 12, 1);  /* D4 */
  gpio_af(PE, 8, 12, 1);  /* D5 */
  gpio_af(PA, 4, 12, 1);
  gpio_af(PA, 5, 12, 1);
  gpio_af(PB, 14, 12, 1);
  gpio_af(PB, 15, 12, 1);
  gpio_af(PC, 0, 1, 1);
  gpio_af(PC, 12, 1, 1);
  gpio_af(PD, 2, 1, 1);
  gpio_af(PD, 8, 12, 1);
  gpio_af(PD, 9, 12, 1);
  gpio_af(PD, 10, 12, 1);
  gpio_in(PB, 1, 0); /* LCD TE */
  gpio_out(PD, 3, false, false); /* Backlight off initially */

  /* FMC Bank 1 (16-bit, extended mode, N0120 timings). */
  FMC_BCR1 = 0x00005011u;
  FMC_BTR1 = 0x0000430Fu;
  FMC_BWTR1 = 0x00000606u;
  FMC_BCR1 = 0x80005011u;
}

/* ---- OCTOSPI1 External NOR Flash Driver (runs from internal flash!) ---- */
static void ospi_wait_ready(void) {
  while (OSPI_SR & (1u << 5)) {
  }
}

static void ospi_wait_tcf(void) {
  while (!(OSPI_SR & (1u << 1))) {
  }
  OSPI_FCR = (1u << 1);
}

static void ospi_set_mode(uint32_t fmode) {
  if ((OSPI_CR & (3u << 28)) == (3u << 28) && fmode != (3u << 28)) {
    OSPI_CR |= (1u << 1); /* ABORT memory-mapped transaction */
    while (OSPI_CR & (1u << 1)) {
    }
  }
  ospi_wait_ready();
  OSPI_CR = (OSPI_CR & ~(3u << 28)) | fmode | 1u;
}

static void ospi_cmd_only(uint8_t cmd, uint32_t imode) {
  ospi_set_mode(0);
  OSPI_TCR = 0;
  OSPI_CCR = imode;
  OSPI_IR = cmd;
  ospi_wait_tcf();
}

static uint8_t ospi_read_sr(uint8_t cmd) {
  ospi_set_mode(1u << 28);
  OSPI_TCR = 0;
  OSPI_DLR = 0;
  OSPI_CCR = 1u | (1u << 24);
  OSPI_IR = cmd;
  uint8_t v = OSPI_DR8;
  ospi_wait_tcf();
  return v;
}

static void ospi_wait_wip(void) {
  while (ospi_read_sr(0x05) & 1u) {
  }
}

static void ospi_map(void) {
  ospi_set_mode(0);
  OSPI_TCR = 4u;
  OSPI_CCR = 0x03032301u; /* 1-line cmd, 4-line 24-bit addr, 4-line 8-bit alt, 4-line data */
  OSPI_ABR = 0x00u;
  OSPI_IR = 0xEBu; /* Quad I/O Fast Read */
  ospi_set_mode(3u << 28);
  __asm__ volatile("dsb; isb");
}

static void ospi_init(void) {
  ospi_wait_ready();
  OSPI_CR = 0;
  OSPI_DCR1 = 0x02160501u; /* MTYP=2, DEVSIZE=22 (8 MiB), CSHT=5, CKMODE=1 */
  OSPI_DCR2 = 0x00000000u;
  OSPI_CR = 1u;
  /* Software reset in 1-line and 4-line modes, then wake from deep power-down. */
  ospi_cmd_only(0x66, 1u);
  ospi_cmd_only(0x99, 1u);
  ospi_cmd_only(0x66, 3u);
  ospi_cmd_only(0x99, 3u);
  delay_us(50);
  ospi_cmd_only(0xAB, 1u);
  delay_us(20);
  /* Ensure Quad Enable (QE, SR2 bit 1) is set for 0xEB Quad Fast Read. */
  uint8_t sr2 = ospi_read_sr(0x35);
  if (!(sr2 & 0x02u)) {
    ospi_cmd_only(0x06, 1u);
    ospi_set_mode(0);
    OSPI_TCR = 0;
    OSPI_DLR = 0;
    OSPI_CCR = 1u | (1u << 24);
    OSPI_IR = 0x31;
    OSPI_DR8 = sr2 | 0x02u;
    ospi_wait_tcf();
    ospi_wait_wip();
  }
  ospi_map();
}

static bool ospi_erase_addr(uint32_t addr) {
  if (addr < SLOT_A_BASE || addr >= SLOT_A_BASE + EXT_FLASH_SIZE) return false;
  uint32_t off = addr - SLOT_A_BASE;
  uint8_t cmd;
  if (off < 0x8000u) {
    cmd = 0x20u; /* 4 KiB sector */
    off &= ~0xFFFu;
  } else if (off < 0x10000u) {
    cmd = 0x52u; /* 32 KiB block */
    off &= ~0x7FFFu;
  } else {
    cmd = 0xD8u; /* 64 KiB block */
    off &= ~0xFFFFu;
  }
  ospi_cmd_only(0x06, 1u);
  ospi_set_mode(0);
  OSPI_TCR = 0;
  OSPI_CCR = 1u | (1u << 8) | (2u << 12);
  OSPI_IR = cmd;
  OSPI_AR = off;
  ospi_wait_tcf();
  ospi_wait_wip();
  ospi_map();
  cache_invalidate_all();
  return true;
}

static bool ospi_write_mem(uint32_t addr, const uint8_t *src, uint32_t len) {
  if (addr < SLOT_A_BASE || addr + len > SLOT_A_BASE + EXT_FLASH_SIZE || addr + len < addr) {
    return false;
  }
  while (len > 0) {
    uint32_t off = addr - SLOT_A_BASE;
    uint32_t chunk = 256u - (off & 0xFFu);
    if (chunk > len) chunk = len;
    ospi_cmd_only(0x06, 1u);
    ospi_set_mode(0);
    OSPI_TCR = 0;
    OSPI_DLR = chunk - 1u;
    OSPI_CCR = 1u | (1u << 8) | (2u << 12) | (1u << 24);
    OSPI_IR = 0x02u; /* Page Program */
    OSPI_AR = off;
    for (uint32_t i = 0; i < chunk; i++) {
      OSPI_DR8 = src[i];
    }
    ospi_wait_tcf();
    ospi_wait_wip();
    addr += chunk;
    src += chunk;
    len -= chunk;
  }
  ospi_map();
  cache_invalidate_all();
  return true;
}

/* ---- Keypad scan ---- */
static uint64_t scan_keys(void) {
  static const uint8_t rows[9] = {1, 0, 2, 3, 6, 7, 8, 10, 15};
  static const uint8_t cols[6] = {1, 9, 11, 4, 5, 6};
  uint64_t state = 0;
  for (int r = 0; r < 9; r++) {
    GPIO_BSRR(PA) = 1u << (rows[r] + 16);
    for (volatile int i = 0; i < 40; i++) {
    }
    uint32_t idr = GPIO_IDR(PC);
    GPIO_BSRR(PA) = 1u << rows[r];
    for (int c = 0; c < 6; c++) {
      if (!(idr & (1u << cols[c]))) {
        state |= 1ull << (r * 6 + c);
      }
    }
  }
  return state;
}

/* ---- Minimal ST7789V UI for Rescue Mode ---- */
static void lcd_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color) {
  LCD_CMD = 0x36;
  LCD_DATA = 0xA0;
  LCD_CMD = 0x2A;
  LCD_DATA = x >> 8; LCD_DATA = x & 0xFF;
  LCD_DATA = (x + w - 1) >> 8; LCD_DATA = (x + w - 1) & 0xFF;
  LCD_CMD = 0x2B;
  LCD_DATA = y >> 8; LCD_DATA = y & 0xFF;
  LCD_DATA = (y + h - 1) >> 8; LCD_DATA = (y + h - 1) & 0xFF;
  LCD_CMD = 0x2C;
  uint32_t n = (uint32_t)w * (uint32_t)h;
  while (n--) LCD_DATA = color;
}

static void lcd_init_rescue_ui(void) {
  LCD_CMD = 0x01;
  delay_ms(5);
  LCD_CMD = 0x11;
  delay_ms(5);
  LCD_CMD = 0x3A;
  LCD_DATA = 0x05;
  LCD_CMD = 0x21;
  /* Dark midnight-blue background + cyan/indigo header bar + white DFU frame. */
  lcd_rect(0, 0, 320, 240, 0x0885u);
  lcd_rect(0, 0, 320, 38, 0x112Au);
  lcd_rect(0, 38, 320, 3, 0x07FFu);
  /* Centered "VIK" minimal geometric emblem + DFU progress bar frame. */
  lcd_rect(40, 178, 240, 18, 0x218Bu);
  lcd_rect(42, 180, 236, 14, 0x0885u);
  /* Simple 5x7 blocky "VIK DFU" title in the top bar. */
  static const uint16_t glyphs[6][5] = {
      {0x11, 0x11, 0x11, 0x0A, 0x04}, /* V */
      {0x0E, 0x04, 0x04, 0x04, 0x0E}, /* I */
      {0x11, 0x12, 0x1C, 0x12, 0x11}, /* K */
      {0x1E, 0x11, 0x11, 0x11, 0x1E}, /* D */
      {0x1F, 0x10, 0x1E, 0x10, 0x10}, /* F */
      {0x11, 0x11, 0x11, 0x11, 0x0E}, /* U */
  };
  static const uint16_t xs[6] = {92, 114, 136, 172, 194, 216};
  for (int g = 0; g < 6; g++) {
    for (int row = 0; row < 5; row++) {
      for (int col = 0; col < 5; col++) {
        if (glyphs[g][row] & (1u << (4 - col))) {
          lcd_rect(xs[g] + col * 3, 12 + row * 3, 3, 3, g < 3 ? 0x07FFu : 0xFFFFu);
        }
      }
    }
  }
  LCD_CMD = 0x29;
  /* Turn backlight on at ~80% (one-wire on PD3). */
  GPIO_BSRR(PD) = (1u << (3 + 16));
  delay_us(3000);
  GPIO_BSRR(PD) = (1u << 3);
  delay_us(30);
  for (int i = 0; i < 3; i++) {
    GPIO_BSRR(PD) = (1u << (3 + 16));
    delay_us(20);
    GPIO_BSRR(PD) = (1u << 3);
    delay_us(20);
  }
}

static void ui_progress(uint32_t addr, uint16_t color) {
  if (addr < SLOT_A_BASE || addr >= SLOT_A_BASE + EXT_FLASH_SIZE) return;
  uint32_t w = (uint32_t)(((uint64_t)(addr - SLOT_A_BASE) * 236u) / EXT_FLASH_SIZE);
  if (w < 4) w = 4;
  if (w > 236) w = 236;
  lcd_rect(42, 180, (uint16_t)w, 14, color);
}

/* ---- Clean-Room USB OTG_HS DFU 1.1 / DfuSe Rescue Stack ---- */
static const uint8_t k_dev_desc[18] = {
    18, 0x01, 0x00, 0x02, 0x00, 0x00, 0x00, 64,
    0x83, 0x04, /* VID 0x0483 */
    0x91, 0xA2, /* PID 0xA291 */
    0x20, 0x01, /* bcdDevice 1.20 (N0120) */
    1, 2, 3, 1,
};

static const uint8_t k_cfg_desc[36] = {
    /* Configuration descriptor */
    9, 0x02, 36, 0, 1, 1, 0, 0x80, 250,
    /* Interface 0 Alt 0 (External Flash) */
    9, 0x04, 0, 0, 0, 0xFE, 0x01, 0x02, 4,
    /* Interface 0 Alt 1 (SRAM) */
    9, 0x04, 0, 1, 0, 0xFE, 0x01, 0x02, 5,
    /* DFU Functional Descriptor (bmAttributes=0x0B, wTransferSize=2048) */
    9, 0x21, 0x0B, 0xFF, 0x00, 0x00, 0x08, 0x1A, 0x01,
};

static const char *const k_strings[5] = {
    "NumWorks",
    "NumWorks Calculator",
    "VIK-N0120-BOOT",
    "@Flash/0x90000000/08*004Kg,01*032Kg,63*064Kg,64*064Kg",
    "@SRAM/0x24000000/01*252Ke",
};

static uint8_t s_setup[8];
static uint8_t s_io_buf[2048];
static uint8_t s_str_buf[140];
static const uint8_t *s_in_ptr;
static uint32_t s_in_rem;
static bool s_in_zlp;
static bool s_in_active;
static uint32_t s_out_expected;
static uint32_t s_out_pos;
static uint8_t s_alt;
static uint8_t s_dfu_state;
static uint8_t s_dfu_status;
static uint8_t s_dfu_next_state;
static uint8_t s_dfu_next_status;
static uint32_t s_dfu_addr;
static bool s_pending_reboot;
static uint8_t s_status_pkt[6];

static void ep0_arm_out(uint32_t len) {
  if (len > 64) len = 64;
  OTG_DOEPTSIZ0 = (3u << 29) | (1u << 19) | len;
  OTG_DOEPCTL0 = (1u << 31) | (1u << 26); /* EPENA | CNAK */
}

static void ep0_stall(void) {
  OTG_DIEPCTL0 |= (1u << 21);
  OTG_DOEPCTL0 |= (1u << 21);
}

static void ep0_send_packet(const uint8_t *data, uint32_t len) {
  OTG_DIEPTSIZ0 = (1u << 19) | (len & 0x7Fu);
  OTG_DIEPCTL0 = (1u << 31) | (1u << 26); /* EPENA | CNAK */
  for (uint32_t i = 0; i < len; i += 4) {
    uint32_t w = data[i];
    if (i + 1 < len) w |= (uint32_t)data[i + 1] << 8;
    if (i + 2 < len) w |= (uint32_t)data[i + 2] << 16;
    if (i + 3 < len) w |= (uint32_t)data[i + 3] << 24;
    OTG_DFIFO0 = w;
  }
}

static void ep0_start_in(const uint8_t *data, uint32_t avail, uint32_t wlen) {
  uint32_t total = avail < wlen ? avail : wlen;
  s_in_ptr = data;
  s_in_rem = total;
  s_in_zlp = (avail < wlen) && (total > 0) && ((total & 63u) == 0);
  s_in_active = true;
  uint32_t chunk = s_in_rem > 64 ? 64 : s_in_rem;
  ep0_send_packet(s_in_ptr, chunk);
  s_in_ptr += chunk;
  s_in_rem -= chunk;
}

static void ep0_send_zlp(void) {
  s_in_active = false;
  s_in_rem = 0;
  s_in_zlp = false;
  ep0_send_packet(0, 0);
}

static uint32_t build_string_desc(uint8_t idx) {
  if (idx == 0) {
    s_str_buf[0] = 4;
    s_str_buf[1] = 3;
    s_str_buf[2] = 0x09;
    s_str_buf[3] = 0x04;
    return 4;
  }
  if (idx > 5) return 0;
  const char *s = k_strings[idx - 1];
  uint32_t n = 0;
  while (s[n] && n < 64) {
    s_str_buf[2 + n * 2] = (uint8_t)s[n];
    s_str_buf[3 + n * 2] = 0;
    n++;
  }
  s_str_buf[0] = (uint8_t)(2 + n * 2);
  s_str_buf[1] = 3;
  return 2 + n * 2;
}

static bool addr_readable(uint32_t addr, uint32_t len) {
  if (addr + len < addr) return false;
  if (addr >= SLOT_A_BASE && addr + len <= SLOT_A_BASE + EXT_FLASH_SIZE) return true;
  if (addr >= 0x08000000u && addr + len <= 0x08080000u) return true;
  if (addr >= 0x24000000u && addr + len <= 0x2403C000u) return true;
  return false;
}

static void handle_dfu_dnload(uint16_t wValue, const uint8_t *data, uint32_t len) {
  if (len == 0) {
    /* Manifest / Leave DFU: return dfuMANIFEST (7) on GETSTATUS, then reboot. */
    s_dfu_state = 6;      /* dfuMANIFEST_SYNC -> GETSTATUS reports 7 (dfuMANIFEST) */
    s_dfu_status = 0;
    s_dfu_next_state = 2;
    s_dfu_next_status = 0;
    return;
  }
  s_dfu_state = 3; /* dfuDNLOAD_SYNC -> first GETSTATUS reports dfuDNBUSY (4) */
  s_dfu_status = 0;
  if (wValue == 0) {
    uint8_t cmd = data[0];
    if (cmd == 0x21u && len == 5) {
      s_dfu_addr = (uint32_t)data[1] | ((uint32_t)data[2] << 8) | ((uint32_t)data[3] << 16) |
                   ((uint32_t)data[4] << 24);
      s_dfu_next_state = 5; /* dfuDNLOAD_IDLE */
      s_dfu_next_status = 0;
    } else if (cmd == 0x41u && len == 5) {
      uint32_t target = (uint32_t)data[1] | ((uint32_t)data[2] << 8) | ((uint32_t)data[3] << 16) |
                        ((uint32_t)data[4] << 24);
      ui_progress(target, 0xFFE0u);
      if (ospi_erase_addr(target)) {
        s_dfu_next_state = 5;
        s_dfu_next_status = 0;
      } else {
        s_dfu_next_state = 10; /* dfuERROR */
        s_dfu_next_status = 1; /* errTARGET */
      }
    } else {
      s_dfu_next_state = 10;
      s_dfu_next_status = 1;
    }
    return;
  }
  if (wValue >= 2) {
    uint32_t target = s_dfu_addr + (uint32_t)(wValue - 2) * 2048u;
    ui_progress(target, 0x07E0u);
    if (s_alt == 0) {
      if (ospi_write_mem(target, data, len)) {
        s_dfu_next_state = 5;
        s_dfu_next_status = 0;
      } else {
        s_dfu_next_state = 10;
        s_dfu_next_status = 1;
      }
    } else if (s_alt == 1 && target >= 0x24000000u && target + len <= 0x2403C000u) {
      uint8_t *dst = (uint8_t *)target;
      for (uint32_t i = 0; i < len; i++) dst[i] = data[i];
      s_dfu_next_state = 5;
      s_dfu_next_status = 0;
    } else {
      s_dfu_next_state = 10;
      s_dfu_next_status = 1;
    }
  }
}

static void handle_setup(void) {
  uint8_t bmReq = s_setup[0];
  uint8_t bReq = s_setup[1];
  uint16_t wVal = (uint16_t)s_setup[2] | ((uint16_t)s_setup[3] << 8);
  uint16_t wLen = (uint16_t)s_setup[6] | ((uint16_t)s_setup[7] << 8);

  if ((bmReq & 0x60u) == 0x00u) {
    /* Standard USB requests */
    if (bReq == 0x06u && (bmReq & 0x80u)) { /* GET_DESCRIPTOR */
      uint8_t dtype = wVal >> 8;
      uint8_t didx = wVal & 0xFFu;
      if (dtype == 1) {
        ep0_start_in(k_dev_desc, sizeof(k_dev_desc), wLen);
        return;
      }
      if (dtype == 2) {
        ep0_start_in(k_cfg_desc, sizeof(k_cfg_desc), wLen);
        return;
      }
      if (dtype == 3) {
        uint32_t n = build_string_desc(didx);
        if (n) {
          ep0_start_in(s_str_buf, n, wLen);
          return;
        }
      }
      ep0_stall();
      return;
    }
    if (bReq == 0x05u) { /* SET_ADDRESS */
      OTG_DCFG = (OTG_DCFG & ~(0x7Fu << 4)) | (((uint32_t)(wVal & 0x7Fu)) << 4);
      ep0_send_zlp();
      return;
    }
    if (bReq == 0x09u) { /* SET_CONFIGURATION */
      ep0_send_zlp();
      return;
    }
    if (bReq == 0x0Bu) { /* SET_INTERFACE */
      if (wVal <= 1) {
        s_alt = (uint8_t)wVal;
        s_dfu_state = 2;
        s_dfu_status = 0;
        ep0_send_zlp();
      } else {
        ep0_stall();
      }
      return;
    }
    if (bReq == 0x0Au && (bmReq & 0x80u)) { /* GET_INTERFACE */
      ep0_start_in(&s_alt, 1, wLen);
      return;
    }
    if (bReq == 0x00u && (bmReq & 0x80u)) { /* GET_STATUS */
      static const uint8_t zero2[2] = {0, 0};
      ep0_start_in(zero2, 2, wLen);
      return;
    }
    ep0_stall();
    return;
  }

  if ((bmReq & 0x60u) == 0x20u) {
    /* DFU Class requests */
    switch (bReq) {
      case 0: /* DFU_DETACH */
        s_pending_reboot = true;
        ep0_send_zlp();
        return;
      case 1: /* DFU_DNLOAD */
        if (wLen == 0) {
          handle_dfu_dnload(wVal, 0, 0);
          ep0_send_zlp();
        } else if (wLen <= sizeof(s_io_buf)) {
          s_out_expected = wLen;
          s_out_pos = 0;
          ep0_arm_out(wLen);
        } else {
          ep0_stall();
        }
        return;
      case 2: /* DFU_UPLOAD */
        if (wVal >= 2 && wLen <= sizeof(s_io_buf)) {
          uint32_t target = s_dfu_addr + (uint32_t)(wVal - 2) * 2048u;
          if (addr_readable(target, wLen)) {
            const uint8_t *src = (const uint8_t *)target;
            for (uint32_t i = 0; i < wLen; i++) s_io_buf[i] = src[i];
            s_dfu_state = 9; /* dfuUPLOAD_IDLE */
            s_dfu_status = 0;
            ep0_start_in(s_io_buf, wLen, wLen);
            return;
          }
        }
        s_dfu_state = 10;
        s_dfu_status = 1;
        ep0_stall();
        return;
      case 3: /* DFU_GETSTATUS */
        if (s_dfu_state == 3) {
          /* DfuSe: report dfuDNBUSY (4) once, then settle to next state. */
          s_status_pkt[0] = 0;
          s_status_pkt[1] = 1; /* 1 ms poll timeout */
          s_status_pkt[2] = 0;
          s_status_pkt[3] = 0;
          s_status_pkt[4] = 4; /* dfuDNBUSY */
          s_status_pkt[5] = 0;
          s_dfu_state = s_dfu_next_state;
          s_dfu_status = s_dfu_next_status;
        } else if (s_dfu_state == 6) {
          s_status_pkt[0] = 0;
          s_status_pkt[1] = 0;
          s_status_pkt[2] = 0;
          s_status_pkt[3] = 0;
          s_status_pkt[4] = 7; /* dfuMANIFEST */
          s_status_pkt[5] = 0;
          s_dfu_state = 2;
          s_pending_reboot = true;
        } else {
          s_status_pkt[0] = s_dfu_status;
          s_status_pkt[1] = 0;
          s_status_pkt[2] = 0;
          s_status_pkt[3] = 0;
          s_status_pkt[4] = s_dfu_state;
          s_status_pkt[5] = 0;
        }
        ep0_start_in(s_status_pkt, 6, wLen);
        return;
      case 4: /* DFU_CLRSTATUS */
        s_dfu_state = 2;
        s_dfu_status = 0;
        ep0_send_zlp();
        return;
      case 5: /* DFU_GETSTATE */
        ep0_start_in(&s_dfu_state, 1, wLen);
        return;
      case 6: /* DFU_ABORT */
        s_dfu_state = 2;
        s_dfu_status = 0;
        ep0_send_zlp();
        return;
    }
  }
  ep0_stall();
}

static void usb_rescue_loop(void) {
  lcd_init_rescue_ui();
  /* Configure USB pins: PA9 VBUS input, PA11/PA12 AF10 */
  gpio_in(PA, 9, 0);
  gpio_af(PA, 11, 10, 2);
  gpio_af(PA, 12, 10, 2);

  while (!(OTG_GRSTCTL & (1u << 31))) {
  }
  OTG_GRSTCTL = 1u;
  while (OTG_GRSTCTL & 1u) {
  }
  OTG_GUSBCFG = (1u << 30) | (6u << 10) | (1u << 6); /* FDMOD, TRDT=6, PHYSEL */
  OTG_GCCFG = (1u << 16) | (1u << 21);               /* PWRDWN | VBDEN */
  OTG_PCGCCTL = 0;
  OTG_DCFG = 3u; /* Full speed */
  OTG_GRXFSIZ = 128u;
  OTG_DIEPTXF0 = (128u << 16) | 128u;
  OTG_GINTSTS = 0xFFFFFFFFu;
  OTG_GINTMSK = (1u << 12) | (1u << 13) | (1u << 4) | (1u << 18) | (1u << 19);
  OTG_DAINTMSK = (1u << 0) | (1u << 16);
  OTG_DIEPMSK = 1u;
  OTG_DOEPMSK = (1u << 0) | (1u << 3);
  OTG_GAHBCFG = 1u;

  s_alt = 0;
  s_dfu_state = 2; /* dfuIDLE */
  s_dfu_status = 0;
  s_dfu_addr = SLOT_A_BASE;
  s_in_active = false;
  s_out_expected = 0;
  s_pending_reboot = false;

  /* Soft-connect USB pull-up. */
  OTG_DCTL &= ~2u;

  /* Wait until Key::Six is released before checking reboot keys. */
  uint32_t idle_ticks = 0;
  for (;;) {
    uint32_t g = OTG_GINTSTS;
    if (g & (1u << 12)) { /* USBRST */
      OTG_GINTSTS = (1u << 12);
      OTG_DCFG &= ~(0x7Fu << 4);
      OTG_GRSTCTL = (1u << 4) | (1u << 5);
      while (OTG_GRSTCTL & ((1u << 4) | (1u << 5))) {
      }
      s_dfu_state = 2;
      s_dfu_status = 0;
      s_in_active = false;
      s_out_expected = 0;
      OTG_DOEPCTL0 = (1u << 27);
    }
    if (g & (1u << 13)) { /* ENUMDNE */
      OTG_GINTSTS = (1u << 13);
      OTG_DIEPCTL0 &= ~3u;
      OTG_DOEPCTL0 &= ~3u;
      OTG_DIEPINT0 = 0xFFu;
      OTG_DOEPINT0 = 0xFFu;
      ep0_arm_out(64);
    }
    while (OTG_GINTSTS & (1u << 4)) { /* RXFLVL */
      uint32_t st = OTG_GRXSTSP;
      uint32_t pktsts = (st >> 17) & 0xFu;
      uint32_t bcnt = (st >> 4) & 0x7FFu;
      uint32_t words = (bcnt + 3u) >> 2;
      if (pktsts == 6u) { /* SETUP packet */
        uint32_t w0 = OTG_DFIFO0;
        uint32_t w1 = OTG_DFIFO0;
        s_setup[0] = w0 & 0xFF; s_setup[1] = (w0 >> 8) & 0xFF;
        s_setup[2] = (w0 >> 16) & 0xFF; s_setup[3] = (w0 >> 24) & 0xFF;
        s_setup[4] = w1 & 0xFF; s_setup[5] = (w1 >> 8) & 0xFF;
        s_setup[6] = (w1 >> 16) & 0xFF; s_setup[7] = (w1 >> 24) & 0xFF;
      } else if (pktsts == 2u) { /* OUT data packet */
        for (uint32_t w = 0; w < words; w++) {
          uint32_t v = OTG_DFIFO0;
          for (uint32_t b = 0; b < 4; b++) {
            uint32_t idx = w * 4 + b;
            if (idx < bcnt && s_out_pos < sizeof(s_io_buf)) {
              s_io_buf[s_out_pos++] = (uint8_t)(v >> (b * 8));
            }
          }
        }
      }
    }
    uint32_t doep = OTG_DOEPINT0;
    if (doep & (1u << 3)) { /* STUP */
      OTG_DOEPINT0 = (1u << 3);
      handle_setup();
    }
    if (doep & (1u << 0)) { /* OUT XFRC */
      OTG_DOEPINT0 = (1u << 0);
      if (s_out_expected > 0) {
        if (s_out_pos < s_out_expected) {
          ep0_arm_out(s_out_expected - s_out_pos);
        } else {
          uint16_t wVal = (uint16_t)s_setup[2] | ((uint16_t)s_setup[3] << 8);
          uint32_t len = s_out_expected;
          s_out_expected = 0;
          handle_dfu_dnload(wVal, s_io_buf, len);
          ep0_send_zlp();
        }
      } else {
        if (s_pending_reboot) {
          delay_ms(20);
          OTG_DCTL |= 2u; /* soft disconnect */
          delay_ms(20);
          SCB_AIRCR = 0x05FA0004u;
          for (;;) {
          }
        }
        ep0_arm_out(64);
      }
    }
    uint32_t diep = OTG_DIEPINT0;
    if (diep & (1u << 0)) { /* IN XFRC */
      OTG_DIEPINT0 = (1u << 0);
      if (s_in_rem > 0) {
        uint32_t chunk = s_in_rem > 64 ? 64 : s_in_rem;
        ep0_send_packet(s_in_ptr, chunk);
        s_in_ptr += chunk;
        s_in_rem -= chunk;
      } else if (s_in_zlp) {
        s_in_zlp = false;
        ep0_send_packet(0, 0);
      } else if (s_in_active) {
        s_in_active = false;
        ep0_arm_out(64); /* Status OUT ZLP */
      } else {
        if (s_pending_reboot) {
          delay_ms(20);
          OTG_DCTL |= 2u; /* soft disconnect */
          delay_ms(20);
          SCB_AIRCR = 0x05FA0004u;
          for (;;) {
          }
        }
        ep0_arm_out(64);
      }
    }
    if (++idle_ticks >= 50000u) {
      idle_ticks = 0;
      uint64_t keys = scan_keys();
      /* Press On/Off (8) or Back (5) while '6' (38) is released to reboot. */
      if (!(keys & (1ull << 38)) && (keys & ((1ull << 8) | (1ull << 5)))) {
        OTG_DCTL |= 2u;
        delay_ms(20);
        SCB_AIRCR = 0x05FA0004u;
        for (;;) {
        }
      }
    }
  }
}

/* ---- Slot Validation & Boot ---- */
static bool slot_valid(uint32_t slot_base) {
  const uint32_t *hdr = (const uint32_t *)slot_base;
  if (hdr[2] != KERNEL_MAGIC || hdr[7] != KERNEL_MAGIC) return false;
  const uint32_t *vec = (const uint32_t *)(slot_base + 0x400u);
  uint32_t sp = vec[0];
  uint32_t pc = vec[1];
  if (!((sp >= 0x20000000u && sp <= 0x20020000u) || (sp >= 0x24000000u && sp <= 0x24040000u))) {
    return false;
  }
  if ((pc & 1u) == 0 || pc < slot_base || pc >= slot_base + 0x10000u) {
    return false;
  }
  return true;
}

static void boot_slot(uint32_t slot_base) {
  const uint32_t *vec = (const uint32_t *)(slot_base + 0x400u);
  __asm__ volatile("cpsid i");
  SCB_VTOR = slot_base + 0x400u;
  __asm__ volatile("dsb; isb");
  __asm__ volatile("msr msp, %0; bx %1" ::"r"(vec[0]), "r"(vec[1]));
  __builtin_unreachable();
}

void stage0_reset(void) {
  __asm__ volatile("cpsid i");
  for (uint32_t *s = &_s0_data_load, *d = &_s0_data_start; d < &_s0_data_end;) *d++ = *s++;
  for (uint32_t *d = &_s0_bss_start; d < &_s0_bss_end;) *d++ = 0;

  hw_init_clocks();
  hw_init_gpio_fmc_ospi();
  ospi_init();

  /* Check Key::Six (row 6, col 2 = bit 38) for Rescue Mode. */
  uint64_t keys = scan_keys();
  if (keys & (1ull << 38)) {
    usb_rescue_loop();
  }

  /* Prefer Slot B (Vik custom firmware), fallback to Slot A. */
  if (slot_valid(SLOT_B_BASE)) {
    boot_slot(SLOT_B_BASE);
  }
  if (slot_valid(SLOT_A_BASE)) {
    boot_slot(SLOT_A_BASE);
  }
  /* Neither slot is valid: enter Rescue DFU mode automatically. */
  usb_rescue_loop();
}

/* ---- Trampoline functions (0x0807FC00) ---- */
static void tramp_stub_suspend(void) {}
static int tramp_flash_erase(int sector) {
  uint32_t addr;
  if (sector < 0 || sector >= 8 + 1 + 127) return 0;
  if (sector < 8) addr = SLOT_A_BASE + (uint32_t)sector * 0x1000u;
  else if (sector == 8) addr = SLOT_A_BASE + 0x8000u;
  else addr = SLOT_A_BASE + (uint32_t)(sector - 8) * 0x10000u;
  return ospi_erase_addr(addr) ? 1 : 0;
}
static int tramp_flash_write(void *d, const void *s, size_t n) {
  return ospi_write_mem((uint32_t)(uintptr_t)d, (const uint8_t *)s, (uint32_t)n) ? 1 : 0;
}

static int t_memcmp(const void *a, const void *b, size_t n) {
  const uint8_t *x = (const uint8_t *)a, *y = (const uint8_t *)b;
  for (; n--; x++, y++) {
    if (*x != *y) return (int)*x - (int)*y;
  }
  return 0;
}

static void *t_memcpy(void *d, const void *s, size_t n) {
  uint8_t *dd = (uint8_t *)d;
  const uint8_t *ss = (const uint8_t *)s;
  while (n--) *dd++ = *ss++;
  return d;
}

static void *t_memmove(void *d, const void *s, size_t n) {
  uint8_t *dd = (uint8_t *)d;
  const uint8_t *ss = (const uint8_t *)s;
  if (dd < ss) {
    while (n--) *dd++ = *ss++;
  } else if (dd > ss) {
    while (n--) dd[n] = ss[n];
  }
  return d;
}

static void *t_memset(void *d, int c, size_t n) {
  uint8_t *dd = (uint8_t *)d;
  while (n--) *dd++ = (uint8_t)c;
  return d;
}

static char *t_strchr(const char *s, int c) {
  char ch = (char)c;
  for (;;) {
    if (*s == ch) return (char *)s;
    if (*s == '\0') return 0;
    s++;
  }
}

static int t_strcmp(const char *a, const char *b) {
  while (*a && (*a == *b)) {
    a++;
    b++;
  }
  return (int)(uint8_t)*a - (int)(uint8_t)*b;
}

static size_t t_strlen(const char *s) {
  size_t n = 0;
  while (s[n]) n++;
  return n;
}

static size_t t_strlcpy(char *d, const char *s, size_t size) {
  size_t len = t_strlen(s);
  if (size) {
    size_t n = len < size - 1 ? len : size - 1;
    t_memcpy(d, s, n);
    d[n] = '\0';
  }
  return len;
}

static size_t t_strlcat(char *d, const char *s, size_t size) {
  size_t dlen = 0;
  while (dlen < size && d[dlen]) dlen++;
  size_t slen = t_strlen(s);
  if (dlen == size) return size + slen;
  size_t avail = size - dlen - 1;
  size_t n = slen < avail ? slen : avail;
  t_memcpy(d + dlen, s, n);
  d[dlen + n] = '\0';
  return dlen + slen;
}

static int t_strncmp(const char *a, const char *b, size_t n) {
  for (; n--; a++, b++) {
    if (*a != *b) return (int)(uint8_t)*a - (int)(uint8_t)*b;
    if (*a == '\0') return 0;
  }
  return 0;
}

__attribute__((section(".pcb_version"), used)) const uint32_t stage0_pcb_version = ~0x1a4u;

__attribute__((section(".trampoline"), used)) void *const stage0_trampoline[13] = {
    (void *)tramp_stub_suspend, // 0: TRAMPOLINE_SUSPEND
    (void *)tramp_flash_erase,  // 1: TRAMPOLINE_EXTERNAL_FLASH_ERASE_SECTOR
    (void *)tramp_flash_write,  // 2: TRAMPOLINE_EXTERNAL_FLASH_WRITE_MEMORY
    (void *)t_memcmp,           // 3: TRAMPOLINE_MEMCMP
    (void *)t_memcpy,           // 4: TRAMPOLINE_MEMCPY
    (void *)t_memmove,          // 5: TRAMPOLINE_MEMMOVE
    (void *)t_memset,           // 6: TRAMPOLINE_MEMSET
    (void *)t_strchr,           // 7: TRAMPOLINE_STRCHR
    (void *)t_strcmp,           // 8: TRAMPOLINE_STRCMP
    (void *)t_strlcat,          // 9: TRAMPOLINE_STRLCAT
    (void *)t_strlcpy,          // 10: TRAMPOLINE_STRLCPY
    (void *)t_strlen,           // 11: TRAMPOLINE_STRLEN
    (void *)t_strncmp,          // 12: TRAMPOLINE_STRNCMP
};
