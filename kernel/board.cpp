/* Vik kernel for the NumWorks N0120 (STM32H730): boot, drivers, power.
 * The userland (epsilon-glass) talks to it through the 60 SVCs of
 * shared/ion/src/device/shared/drivers/svcall.h; see svc.cpp. */
#include "kernel.h"
#include "regs.h"

extern "C" {
extern uint32_t _data_load, _data_start, _data_end, _bss_start, _bss_end;
extern uint32_t _ramfunc_load, _ramfunc_start, _ramfunc_end;
extern uint32_t _main_stack_top;
extern void (*__init_array_start[])(), (*__init_array_end[])();
void SVC_Handler();
void PendSV_Handler();
void Fault_Handler();
void jump_to_userland(uint32_t stack, uint32_t entry);
void Reset_Entry();
void Reset_Handler();
void SysTick_Handler();
void EXTI15_10_IRQHandler();
void Default_Handler();
}

/* ---------------------------------------------------------------- header
 * Same place and layout as an official kernel: the userland reads the
 * version from 0x90400008 (Board::kernelHeader) and the security level
 * from 0x90400000. */
struct KernelImageHeader {
  uint32_t securityLevel;
  uint32_t payloadLength;
  uint32_t magic;
  char version[8];
  char commit[8];
  uint32_t footer;
};
__attribute__((section(".kernel_header"), used)) const KernelImageHeader
    k_header = {2, 0x10000, 0xDEC00DF0, KERNEL_VERSION, "vikkern", 0xDEC00DF0};

/* Standard N0120 bootloader entry vector at +0x20 (immediately after the 32-byte
 * header): allows both the relocated sector-1 bootloader (which boots +0x20)
 * and stage0 (which boots +0x400) to launch this kernel identically. */
typedef void (*Vector)();
__attribute__((section(".boot_vector"), used)) const Vector k_boot_vector[2] = {
    reinterpret_cast<Vector>(0x2403FF00u),
    Reset_Entry,
};

/* ---------------------------------------------------------------- vectors */
constexpr int k_numberOfVectors = 16 + 163;
__attribute__((section(".isr_vector"), used)) const Vector k_vectors[k_numberOfVectors] = {
    reinterpret_cast<Vector>(&_main_stack_top),
    Reset_Entry,
    Fault_Handler,  // NMI
    Fault_Handler,  // HardFault
    Fault_Handler,  // MemManage
    Fault_Handler,  // BusFault
    Fault_Handler,  // UsageFault
    nullptr, nullptr, nullptr, nullptr,
    SVC_Handler,
    Default_Handler,  // DebugMon
    nullptr,
    PendSV_Handler,
    SysTick_Handler,
    // External IRQs 0..39 unused
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr,
    // IRQ 40: EXTI15_10 (PC11 On/Off wake-up from Stop mode)
    EXTI15_10_IRQHandler,
};

extern "C" void EXTI15_10_IRQHandler() {
  EXTI_CPUPR1 = (1u << 11);
}

/* ---------------------------------------------------------------- crash
 * A fault stops here: the record stays in DTCM for a debugger (QEMU "xp
 * 0x2001fc00") and the screen turns red. */
struct CrashRecord {
  uint32_t magic, excReturn, ipsr, cfsr, hfsr, mmfar, bfar;
  uint32_t frame[8];
};
__attribute__((section(".noinit"))) CrashRecord g_crash;

extern "C" __attribute__((used)) void kernel_fault(uint32_t *frame, uint32_t excReturn, uint32_t ipsr) {
  asm volatile("cpsid i");
  g_crash.magic = 0xC0FFEE00;
  g_crash.excReturn = excReturn;
  g_crash.ipsr = ipsr;
  g_crash.cfsr = REG(0xE000ED28);
  g_crash.hfsr = REG(0xE000ED2C);
  g_crash.mmfar = REG(0xE000ED34);
  g_crash.bfar = REG(0xE000ED38);
  if (frame) {
    for (int i = 0; i < 8; i++) {
      g_crash.frame[i] = frame[i];
    }
  }
  Display::fill(0xF800);
  while (true) {
    asm volatile("wfi");
  }
}

extern "C" void Default_Handler() { kernel_fault(nullptr, 0, 0); }

/* ---------------------------------------------------------------- clocks
 * 540 MHz CPU (PLL1P), 270 MHz AHB (HPRE=2), 135 MHz APB1-4, 270 MHz FMC
 * (PLL1Q), 100 MHz OCTOSPI (PLL2R), 48 MHz USB (HSI48). */
static constexpr uint32_t k_cpuHz = 540000000;
#define RAMFUNC __attribute__((section(".ramfunc")))

static bool waitBit(volatile uint32_t &reg, uint32_t mask, bool set, uint32_t limit = 2000000u) {
  while (limit--) {
    if (static_cast<bool>(reg & mask) == set) return true;
  }
  return false;
}

static void configureClockTree() {
  if (((RCC_CFGR >> 3) & 7u) != 3u) {
    FLASH_ACR = 0x00000033u;
    PWR_CR3 = 0x01000044u;
    PWR_D3CR = 0x00002000u;
    waitBit(PWR_D3CR, 1u << 13, true);
    RCC_CR &= ~((1u << 24) | (1u << 26));
    waitBit(RCC_CR, (1u << 25) | (1u << 27), false);
    RCC_CR = (RCC_CR & ~(3u << 3)) | (3u << 3) | (1u << 0);  // HSI/8 = 8 MHz
    waitBit(RCC_CR, 1u << 2, true);
    RCC_PLLCKSELR = 0x00002040u;
    RCC_PLL1DIVR = 0x0002010Du;
    RCC_PLL1FRACR = 0;
    RCC_PLL2DIVR = 0x01002031u;
    RCC_PLL2FRACR = 0;
    RCC_PLLCFGR = 0x003F0090u;
    RCC_D1CFGR = 0x00000048u;
    RCC_D2CFGR = 0x00000440u;
    RCC_D3CFGR = 0x00000040u;
    RCC_CR |= (1u << 24) | (1u << 26) | (1u << 12);
    waitBit(RCC_CR, 1u << 25, true);
    waitBit(RCC_CR, 1u << 27, true);
    waitBit(RCC_CR, 1u << 13, true);
    RCC_CFGR = (RCC_CFGR & ~7u) | 3u;
    for (uint32_t i = 0; i < 2000000u && ((RCC_CFGR >> 3) & 7u) != 3u; i++) {
    }
    RCC_D1CCIPR = 0x00000021u;
  } else if (!(RCC_CR & (1u << 13))) {
    RCC_CR |= (1u << 12);  // HSI48ON
    waitBit(RCC_CR, 1u << 13, true);
  }
  // Select HSI48 for USB without disturbing other kernel clocks (FMC/OCTOSPI).
  RCC_D2CCIP2R = (RCC_D2CCIP2R & ~(3u << 20)) | (3u << 20);
  // And for the RNG (RNGSEL = 00, HSI48): the bootloader may have left it on another clock.
  RCC_D2CCIP2R &= ~(3u << 8);
}

/* ---------------------------------------------------------------- timing
 * SysTick at 540 MHz (540,000 ticks/ms). */
static volatile uint64_t s_millis = 0;

namespace Timing {
void init() {
  SYST_RVR = k_cpuHz / 1000 - 1;
  SYST_CVR = 0;
  SYST_CSR = 0b111;  // processor clock, interrupt, enable
}
RAMFUNC uint64_t millis() {
  uint32_t primask = irqSave();
  uint64_t m = s_millis;
  irqRestore(primask);
  return m;
}
uint64_t micros() {
  uint64_t m;
  uint32_t v;
  do {
    m = millis();
    v = SYST_CVR;
  } while (m != millis());
  return m * 1000 + (k_cpuHz / 1000 - 1 - v) / (k_cpuHz / 1000000);
}
void usleep(uint32_t us) {
  uint64_t end = micros() + us;
  while (micros() < end) {
  }
}
void msleep(uint32_t ms) {
  uint64_t end = millis() + ms;
  while (millis() < end) {
    asm volatile("wfi");
  }
}
}  // namespace Timing

extern "C" RAMFUNC void SysTick_Handler() {
  s_millis = s_millis + 1;
  Kernel::tick();
}

/* ---------------------------------------------------------------- GPIO helper */
static void gpioAF(int port, int pin, int af, int speed) {
  GPIO_OSPEEDR(port) = (GPIO_OSPEEDR(port) & ~(3u << (2 * pin))) | (static_cast<uint32_t>(speed) << (2 * pin));
  GPIO_MODER(port) = (GPIO_MODER(port) & ~(3u << (2 * pin))) | (2u << (2 * pin));
  GPIO_PUPDR(port) &= ~(3u << (2 * pin));
  if (pin < 8) {
    GPIO_AFRL(port) = (GPIO_AFRL(port) & ~(0xFu << (4 * pin))) | (static_cast<uint32_t>(af) << (4 * pin));
  } else {
    GPIO_AFRH(port) = (GPIO_AFRH(port) & ~(0xFu << (4 * (pin - 8)))) | (static_cast<uint32_t>(af) << (4 * (pin - 8)));
  }
}

static void gpioOut(int port, int pin, bool high) {
  GPIO_MODER(port) = (GPIO_MODER(port) & ~(3u << (2 * pin))) | (1u << (2 * pin));
  GPIO_OTYPER(port) &= ~(1u << pin);
  GPIO_PUPDR(port) &= ~(3u << (2 * pin));
  GPIO_BSRR(port) = high ? (1u << pin) : (1u << (pin + 16));
}

/* ---------------------------------------------------------------- display
 * ST7789V on FMC Bank 1 (16-bit 8080 bus), drawn in landscape (MADCTL MY|MV).
 * Auto-detects 16-bit RGB565 readback (QEMU) vs real ST7789V 18-bit RGB666
 * readback during init so pullRect() works accurately on both. */
namespace Display {
static bool s_pullRgb565 = false;

static inline void command(uint8_t c) { LCD_CMD = c; }
static inline void data(uint8_t d) { LCD_DATA = d; }

RAMFUNC static void setArea(uint32_t xy, uint32_t wh) {
  int x = static_cast<int16_t>(xy), y = static_cast<int16_t>(xy >> 16);
  int w = static_cast<int16_t>(wh), h = static_cast<int16_t>(wh >> 16);
  int x1 = x + w - 1, y1 = y + h - 1;
  command(0x2A);
  data(x >> 8);
  data(x & 0xFF);
  data(x1 >> 8);
  data(x1 & 0xFF);
  command(0x2B);
  data(y >> 8);
  data(y & 0xFF);
  data(y1 >> 8);
  data(y1 & 0xFF);
}

static uint32_t area(uint32_t wh) {
  int w = static_cast<int16_t>(wh), h = static_cast<int16_t>(wh >> 16);
  return (w > 0 && h > 0) ? w * h : 0;
}

static void initFMCAndPins() {
  // Board & LCD power/reset pins
  gpioOut(PE, 4, true);
  gpioOut(PE, 5, true);
  gpioOut(PC, 13, true);
  gpioOut(PB, 11, true);
  // FMC 16-bit LCD bus pins (N0120 STM32H730 mapping)
  gpioAF(PC, 7, 9, 1);    // FMC_NE1
  gpioAF(PD, 11, 12, 1);  // FMC_A16 (DCX)
  gpioAF(PD, 4, 12, 1);   // FMC_NOE
  gpioAF(PD, 5, 12, 1);   // FMC_NWE
  gpioAF(PD, 14, 12, 1);
  gpioAF(PD, 15, 12, 1);
  gpioAF(PD, 0, 12, 1);
  gpioAF(PD, 1, 12, 1);
  gpioAF(PE, 7, 12, 1);
  gpioAF(PE, 8, 12, 1);
  gpioAF(PA, 4, 12, 1);
  gpioAF(PA, 5, 12, 1);
  gpioAF(PB, 14, 12, 1);
  gpioAF(PB, 15, 12, 1);
  gpioAF(PC, 0, 1, 1);
  gpioAF(PC, 12, 1, 1);
  gpioAF(PD, 2, 1, 1);
  gpioAF(PD, 8, 12, 1);
  gpioAF(PD, 9, 12, 1);
  gpioAF(PD, 10, 12, 1);
  // TE (tearing effect) on PB1: input
  GPIO_MODER(PB) &= ~(3u << 2);
  GPIO_PUPDR(PB) &= ~(3u << 2);
  // FMC Bank 1 (16-bit, extended mode)
  FMC_BCR1 = 0x00005011u;
  FMC_BTR1 = 0x0000430Fu;
  FMC_BWTR1 = 0x00000606u;
  FMC_BCR1 = 0x80005011u;
}

void init() {
  if (!(FMC_BCR1 & (1u << 31))) {
    // Cold boot without prior bootloader LCD init: configure FMC + full ST7789V reset.
    initFMCAndPins();
    command(0x01);  // software reset (ST7789V requires 120 ms before SLPOUT)
    Timing::msleep(120);
    command(0x11);  // sleep out (120 ms recovery)
    Timing::msleep(120);
    command(0xC6);  // 60 Hz frame rate control
    data(0x0F);
  } else {
    // Bootloader already configured FMC, LCD pins, and ST7789V panel; just ensure TE input.
    GPIO_MODER(PB) &= ~(3u << 2);
    GPIO_PUPDR(PB) &= ~(3u << 2);
  }
  command(0xC6);  // 60 Hz frame rate control (matches k_framePeriod = 16 ms)
  data(0x0F);
  command(0x36);  // landscape MADCTL (MY | MV), set once
  data(0xA0);
  command(0x3A);  // 16 bits per pixel (RGB565: 0x55, matches real ST7789V & official kernel)
  data(0x55);
  command(0x35);  // TE line on, V-blank only
  data(0x00);
  command(0x21);  // inversion on: IPS panel shows true colours

  // Probe RAMRD (0x2E) format: write pure blue to (0,0) and read the first word back.
  // QEMU returns the RGB565 pixel (0x001F); the real ST7789V returns [R | G] = 0x0000.
  // Not red: the panel can read it back as [0xF8 | 0x00] = 0xF800, the RGB565 value.
  setArea(0, 1 | (1 << 16));
  command(0x2C);
  LCD_DATA = 0x001Fu;
  command(0x3A);
  data(0x66);
  setArea(0, 1 | (1 << 16));
  command(0x2E);
  (void)LCD_DATA;  // dummy read
  uint16_t probe = LCD_DATA;
  command(0x3A);
  data(0x55);
  s_pullRgb565 = (probe == 0x001Fu);

  fill(0x0000);
  command(0x29);  // display on
}

void sleep(bool asleep) {
  if (asleep) {
    command(0x28);
    command(0x10);
  } else {
    command(0x11);
    Timing::msleep(5);
    command(0x36);
    data(0xA0);
    command(0x3A);
    data(0x55);
    command(0x29);
  }
}

RAMFUNC void pushRect(uint32_t xy, uint32_t wh, const uint16_t *pixels) {
  uint32_t n = area(wh);
  if (n == 0) return;
  setArea(xy, wh);
  command(0x2C);
  volatile uint16_t *dst = &LCD_DATA;
  while (n >= 8) {
    *dst = pixels[0];
    *dst = pixels[1];
    *dst = pixels[2];
    *dst = pixels[3];
    *dst = pixels[4];
    *dst = pixels[5];
    *dst = pixels[6];
    *dst = pixels[7];
    pixels += 8;
    n -= 8;
  }
  while (n--) {
    *dst = *pixels++;
  }
}

RAMFUNC void pushRectUniform(uint32_t xy, uint32_t wh, uint16_t color) {
  uint32_t n = area(wh);
  if (n == 0) return;
  setArea(xy, wh);
  command(0x2C);
  volatile uint16_t *dst = &LCD_DATA;
  while (n >= 8) {
    *dst = color;
    *dst = color;
    *dst = color;
    *dst = color;
    *dst = color;
    *dst = color;
    *dst = color;
    *dst = color;
    n -= 8;
  }
  while (n--) {
    *dst = color;
  }
}

static inline uint16_t rgb888To565(uint8_t r, uint8_t g, uint8_t b) {
  return static_cast<uint16_t>(((r & 0xF8u) << 8) | ((g & 0xFCu) << 3) | (b >> 3));
}

RAMFUNC void pullRect(uint32_t xy, uint32_t wh, uint16_t *pixels) {
  uint32_t n = area(wh);
  if (n == 0) return;
  if (!s_pullRgb565) {
    command(0x3A);
    data(0x66);  // ST7789V RAMRD requires 18-bit COLMOD
  }
  setArea(xy, wh);
  command(0x2E);
  volatile uint16_t *src = &LCD_DATA;
  (void)*src;  // dummy read
  if (s_pullRgb565) {
    for (uint32_t i = 0; i < n; i++) {
      pixels[i] = *src;
    }
    return;
  }
  // Real ST7789V 16-bit 8080-I RAMRD packs 2 pixels into 3 16-bit reads:
  // w0 = [R0:8 | G0:8], w1 = [B0:8 | R1:8], w2 = [G1:8 | B1:8].
  uint32_t i = 0;
  while (i < n) {
    uint16_t w0 = *src;
    uint16_t w1 = *src;
    pixels[i++] = rgb888To565(w0 >> 8, w0 & 0xFF, w1 >> 8);
    if (i < n) {
      uint16_t w2 = *src;
      pixels[i++] = rgb888To565(w1 & 0xFF, w2 >> 8, w2 & 0xFF);
    }
  }
  command(0x3A);
  data(0x55);  // restore 16-bit RGB565
}

RAMFUNC bool waitForVBlank() {
  uint32_t start = static_cast<uint32_t>(s_millis);
  while (GPIO_IDR(PB) & 2u) {
    if (static_cast<uint32_t>(s_millis) - start >= 40u) return false;
  }
  while (!(GPIO_IDR(PB) & 2u)) {
    if (static_cast<uint32_t>(s_millis) - start >= 40u) return false;
  }
  return true;
}

void fill(uint16_t color) { pushRectUniform(0, 320 | (240 << 16), color); }
}  // namespace Display

/* ---------------------------------------------------------------- backlight
 * One-wire driver on PD3: a rising edge after shutdown starts at 16/16, each
 * short low pulse steps down by one, low for > 2.5 ms shuts it down. */
namespace Backlight {
static uint8_t s_brightness = 0;
static int s_level = 0;

static void pin(bool high) { GPIO_BSRR(PD) = high ? (1u << 3) : (1u << (3 + 16)); }

static void setLevel(int level) {
  if (level == s_level) return;
  pin(false);
  Timing::usleep(3000);
  s_level = 0;
  if (level <= 0) return;
  pin(true);
  Timing::usleep(30);
  for (int l = 16; l > level; l--) {
    pin(false);
    Timing::usleep(20);
    pin(true);
    Timing::usleep(20);
  }
  s_level = level;
}

void init() {
  GPIO_MODER(PD) = (GPIO_MODER(PD) & ~(3u << 6)) | (1u << 6);
  setBrightness(240);
}
void setBrightness(uint8_t b) {
  s_brightness = b;
  setLevel(b == 0 ? 0 : 1 + (b * 15) / 255);
}
uint8_t brightness() { return s_brightness; }
void off() { setLevel(0); }
}  // namespace Backlight

/* ---------------------------------------------------------------- keyboard
 * 9 rows on GPIOA (open drain, the scanned one driven low), 6 columns on
 * GPIOC with pull-ups (PCB >= 0x1a4 wiring). Key = row * 6 + column. */
namespace KeyboardDriver {
static const uint8_t k_rows[9] = {1, 0, 2, 3, 6, 7, 8, 10, 15};
static const uint8_t k_columns[6] = {1, 9, 11, 4, 5, 6};

void init() {
  // PA0 (the Home / On/Off row) is also WKUP1: while its wake-up function is on, the pin cannot be
  // driven. The bootloader can leave it on; the official kernel clears it before the keypad init.
  PWR_WKUPEPR = 0;
  for (uint8_t r : k_rows) {
    GPIO_MODER(PA) = (GPIO_MODER(PA) & ~(3u << (2 * r))) | (1u << (2 * r));
    GPIO_OTYPER(PA) |= 1u << r;
    GPIO_BSRR(PA) = 1u << r;
  }
  for (uint8_t c : k_columns) {
    GPIO_MODER(PC) &= ~(3u << (2 * c));
    GPIO_PUPDR(PC) = (GPIO_PUPDR(PC) & ~(3u << (2 * c))) | (1u << (2 * c));
  }
  // PC10: battery charger status input (pull-up, active low)
  GPIO_MODER(PC) &= ~(3u << 20);
  GPIO_PUPDR(PC) = (GPIO_PUPDR(PC) & ~(3u << 20)) | (1u << 20);
}

// Matrix positions without a key (7, 9-11 on the Home row, 35, 41, 47, 53), cleared as the official kernel does
static constexpr uint64_t k_existingKeys = (0x001F7DF7ull << 32) | (0xFFFFFFFFull & ~0xE80ull);

/* The official kernel lets each row settle 5 us before reading the columns.
 * Interrupts are masked here, so count SysTick cycles (handles its wrap). */
static void settle() {
  constexpr uint32_t reload = k_cpuHz / 1000, wait = 5 * (k_cpuHz / 1000000);
  uint32_t start = SYST_CVR;
  while ((SYST_CSR & 1u) && (start + reload - SYST_CVR) % reload < wait) {
  }
}

uint64_t scan() {
  uint64_t state = 0;
  uint32_t primask = irqSave();
  for (int r = 0; r < 9; r++) {
    GPIO_BSRR(PA) = 1u << (k_rows[r] + 16);
    settle();
    uint32_t idr = GPIO_IDR(PC);
    GPIO_BSRR(PA) = 1u << k_rows[r];
    for (int c = 0; c < 6; c++) {
      if (!(idr & (1u << k_columns[c]))) {
        state |= 1ull << (r * 6 + c);
      }
    }
  }
  irqRestore(primask);
  return state & k_existingKeys;
}
}  // namespace KeyboardDriver

/* ---------------------------------------------------------------- USB */
namespace Kernel {
bool usbPlugged() { return GPIO_IDR(PA) & (1u << 9); }
bool usbEnumerated() { return OTG_GINTSTS & (1u << 13); }

void usbInit() {
  // PA9 VBUS input, PA11/PA12 D-/D+ on AF10
  GPIO_MODER(PA) &= ~(3u << 18);
  GPIO_PUPDR(PA) &= ~(3u << 18);
  gpioAF(PA, 11, 10, 2);
  gpioAF(PA, 12, 10, 2);
  PWR_CR3 |= 1u << 24;  // USB33DEN
  waitBit(PWR_CR3, 1u << 26, true, 500000u);  // USB33RDY (bounded when on battery)
  waitBit(OTG_GRSTCTL, 1u << 31, true, 500000u);
  OTG_GRSTCTL |= 1;  // core soft reset
  waitBit(OTG_GRSTCTL, 1u, false, 500000u);
  OTG_GCCFG = (1u << 16) | (1u << 21);                     // PWRDWN | VBDEN
  OTG_GUSBCFG = (1u << 30) | (6u << 10) | (1u << 6);       // FDMOD, TRDT=6, PHYSEL
  OTG_GINTSTS = 0xFFFFFFFFu;
  OTG_DCFG = 3u;  // full speed
  OTG_GRXFSIZ = 128u;
  OTG_DIEPTXF0 = (128u << 16) | 128u;
  OTG_GAHBCFG = 1u;  // GINTMSK
  OTG_PCGCCTL = 0;
  OTG_GINTMSK = (1u << 13) | (1u << 4) | (1u << 18);  // ENUMDNE, RXFLVL, IEPINT
  OTG_DAINTMSK = 1u;
  OTG_DIEPMSK = 1u;  // XFRC
  // Stays soft-disconnected until the userland calls USB::enable().
}
}  // namespace Kernel

/* ---------------------------------------------------------------- battery
 * N0120 reads battery voltage via VREFBUF (2.5 V) + ADC1 channel 9 (PB0)
 * behind a 1/2 resistor divider. */
namespace Battery {
static void init() {
  // PB0 analog mode
  GPIO_MODER(PB) |= 3u;
  GPIO_PUPDR(PB) &= ~3u;
  // Enable 2.5 V internal VREFBUF (skip if already ready)
  if (!(VREFBUF_CSR & (1u << 3))) {
    VREFBUF_CSR = 1u;
    waitBit(VREFBUF_CSR, 1u << 3, true, 1000000u);
  }
  // If bootloader already calibrated and enabled ADC1 (ADEN=1), keep it as-is!
  // On real STM32H7, writing CR=0 does not clear ADEN and running ADCAL while ADEN=1 hangs.
  if (!(ADC1_CR & 1u)) {
    REG(0x40022308u) = (3u << 16);  // ADC12_CCR: CKMODE = HCLK/4
    ADC1_CR = 0;
    ADC1_CR = (1u << 28);  // ADVREGEN
    Timing::usleep(20);
    ADC1_CR = (1u << 28) | (1u << 16);               // BOOST
    ADC1_CR = (1u << 28) | (1u << 16) | (1u << 30);  // ADCALLIN
    ADC1_CR |= (1u << 31);                           // ADCAL
    waitBit(ADC1_CR, 1u << 31, false, 1000000u);
    ADC1_ISR = 0x100Du;
    ADC1_CR = (1u << 28) | (1u << 16) | (1u << 30) | 1u;  // ADEN
    waitBit(ADC1_ISR, 1u, true, 1000000u);
  }
  ADC1_PCSEL = (1u << 9);   // Channel 9 (PB0)
  ADC1_SQR1 = (9u << 6);    // L=0 (1 conv), SQ1=9
  ADC1_SMPR1 = (7u << 27);  // Channel 9 max sample time
}

float voltage() {
  ADC1_ISR = (1u << 2) | (1u << 3);
  ADC1_CR |= (1u << 2);  // ADSTART
  if (!waitBit(ADC1_ISR, 1u << 2, true, 500000u)) {
    return 3.9f;
  }
  return ADC1_DR * 5.0f / 65535.0f;
}

uint32_t level(bool) {
  static int previous = 5;
  static const float k_thresholds[5] = {3.6f, 3.7f, 3.75f, 3.8f, 3.9f};
  constexpr float k_hysteresis = 0.02f;
  float v = voltage();
  int next = 5;
  for (int i = 0; i < 5; i++) {
    if (v < k_thresholds[i] + (i < previous ? -k_hysteresis : k_hysteresis)) {
      next = i;
      break;
    }
  }
  previous = next;
  return next;
}

bool isCharging() {
  return Kernel::usbPlugged() && !(GPIO_IDR(PC) & (1u << 10));
}
}  // namespace Battery

/* ---------------------------------------------------------------- reset & power */
static uint32_t s_lastResetSoftware = 0;

namespace Power {
static bool s_standbyMode = false;
void selectStandbyMode(bool standby) { s_standbyMode = standby; }

[[noreturn]] void standby() {
  asm volatile("cpsid i");
  Display::sleep(true);
  Backlight::off();
  // Wake up on WKUP1 = PA0, keypad row 1 (Home, On/Off...), rising edge
  PWR_WKUPCR = 0x3F;
  PWR_WKUPEPR = (1u << 0) | (2u << 16);
  PWR_CPUCR |= 0b111 | (1u << 9);
  SCB_SCR |= 1u << 2;
  asm volatile("dsb; wfi");
  while (true) {
  }
}

/* Stop mode, from ITCM: on wake-up the chip runs on HSI with every PLL off, so the external flash
 * (OCTOSPI on PLL2) cannot be read until they are back, nor can the EXTI handler in it run.
 * Interrupts stay masked (WFI still wakes on a pending one) until the clocks are as before:
 * the oscillators and PLLs that were on, then the system clock. Dividers and muxes are kept by Stop. */
RAMFUNC __attribute__((noinline)) static void stopUntilWakeUp() {
  constexpr uint32_t hse = 1u << 16, csi = 1u << 7, hsi48 = 1u << 12;
  constexpr uint32_t plls = (1u << 24) | (1u << 26) | (1u << 28);
  uint32_t cr = RCC_CR, sw = RCC_CFGR & 7u, vos = PWR_D3CR & (3u << 14), primask;
  asm volatile("mrs %0, primask; cpsid i" : "=r"(primask)::"memory");
  PWR_CPUCR = (PWR_CPUCR & ~7u) | (1u << 9);  // Stop mode (PDDS_D1/D2/D3 = 0), clear flags
  SCB_SCR |= (1u << 2);  // SLEEPDEEP
  asm volatile("dsb; wfi; isb" ::: "memory");
  SCB_SCR &= ~(1u << 2);
  // Stop leaves the core voltage at its lowest scale: back to the one 540 MHz needs before the PLLs
  PWR_D3CR = (PWR_D3CR & ~(3u << 14)) | vos;
  for (uint32_t i = 0; i < 1000u; i++) {  // let VOSRDY drop before polling it
    asm volatile("nop");
  }
  for (uint32_t i = 0; i < 2000000u && !(PWR_D3CR & (1u << 13)); i++) {  // VOSRDY
  }
  RCC_CR |= cr & (hse | csi | hsi48);
  for (uint32_t i = 0; i < 2000000u && (RCC_CR & (cr & (hse | csi | hsi48)) << 1) != (cr & (hse | csi | hsi48)) << 1; i++) {
  }
  RCC_CR |= cr & plls;
  for (uint32_t i = 0; i < 2000000u && (RCC_CR & (cr & plls) << 1) != (cr & plls) << 1; i++) {
  }
  RCC_CFGR = (RCC_CFGR & ~7u) | sw;
  for (uint32_t i = 0; i < 2000000u && ((RCC_CFGR >> 3) & 7u) != sw; i++) {
  }
  if (!primask) {
    asm volatile("cpsie i" ::: "memory");
  }
}

static bool onOffDown() { return KeyboardDriver::scan() & (1ull << 8); }

void suspend(bool checkIfOnOffKeyReleased) {
  if (s_standbyMode) {
    standby();
  }
  uint8_t brightness = Backlight::brightness();
  Display::sleep(true);
  Backlight::off();
  if (checkIfOnOffKeyReleased) {
    while (onOffDown()) {
      Timing::msleep(10);
    }
  }
  // True STM32H7 Stop mode with EXTI11 wake-up on PC11 (On/Off column 2)
  // while driving PA0 (row 1) low.
  SYST_CSR &= ~1u;  // stop SysTick during Stop mode
  GPIO_BSRR(PA) = (1u << (0 + 16));  // drive PA0 (row 1) low
  SYSCFG_EXTICR3 = (SYSCFG_EXTICR3 & ~(0xFu << 12)) | (2u << 12);  // EXTI11 -> GPIOC
  EXTI_RTSR1 &= ~(1u << 11);
  EXTI_FTSR1 |= (1u << 11);
  EXTI_CPUPR1 = (1u << 11);
  EXTI_CPUIMR1 |= (1u << 11);
  NVIC_ICPR1 = (1u << (40 - 32));
  NVIC_ISER1 = (1u << (40 - 32));

  stopUntilWakeUp();

  // Clean up EXTI11 & row 1 drive
  EXTI_CPUIMR1 &= ~(1u << 11);
  EXTI_CPUPR1 = (1u << 11);
  NVIC_ICER1 = (1u << (40 - 32));
  GPIO_BSRR(PA) = (1u << 0);  // release PA0 high

  SYST_CSR |= 1u;

  while (onOffDown()) {
    Timing::msleep(10);
  }
  Display::sleep(false);
  Backlight::setBrightness(brightness);
}
}  // namespace Power

namespace Reset {
[[noreturn]] void core() {
  asm volatile("dsb");
  SCB_AIRCR = 0x05FA0004;
  asm volatile("dsb");
  while (true) {
  }
}
uint32_t lastResetType() { return s_lastResetSoftware; }
}  // namespace Reset

/* ---------------------------------------------------------------- boot */
static void initClocksAndCore() {
  configureClockTree();
  // Peripheral clocks: GPIOA-K, CRC, ADC3 (AHB4); OTG_HS, ADC12 (AHB1);
  // RNG (AHB2); FMC, OCTOSPI1 (AHB3); SYSCFG, VREFBUF (APB4).
  RCC_AHB4ENR |= 0x7FFu | (1u << 19) | (1u << 24);
  RCC_AHB1ENR |= (1u << 5) | (1u << 25);
  RCC_AHB2ENR |= (1u << 6);
  RCC_AHB3ENR |= (1u << 12) | (1u << 14);
  RCC_APB4ENR |= (1u << 1) | (1u << 15);
  uint32_t rsr = RCC_RSR;
  s_lastResetSoftware = (rsr & (RSR_SFTRSTF | RSR_IWDG1RSTF)) ? 1 : 0;
  RCC_RSR = RSR_RMVF;
  // Priorities: SysTick above SVC (a waiting SVC still sees time and keys),
  // PendSV below everything (context switches happen last).
  SCB_SHPR2 = 0x80u << 24;                  // SVCall
  SCB_SHPR3 = (0x40u << 24) | (0xF0u << 16);  // SysTick, PendSV
  RNG_CR |= 1u << 2;
}

static void enableCaches() {
  // Enable Cortex-M7 32 KiB L1 I-Cache
  if (!(SCB_CCR & (1u << 17))) {
    asm volatile("dsb; isb");
    SCB_ICIALLU = 0;
    asm volatile("dsb; isb");
    SCB_CCR |= (1u << 17);
    asm volatile("dsb; isb");
  }
  // Invalidate all L1 D-Cache sets/ways before enabling 32 KiB L1 D-Cache.
  // MPU Region 0 marks FMC LCD (0x60000000) Strongly-Ordered so it is never cached.
  if (!(SCB_CCR & (1u << 16))) {
    SCB_CSSELR = 0;
    asm volatile("dsb");
    uint32_t ccsidr = SCB_CCSIDR;
    if (ccsidr != 0) {
      uint32_t sets = ((ccsidr >> 13) & 0x7FFFu) + 1u;
      uint32_t ways = ((ccsidr >> 3) & 0x3FFu) + 1u;
      uint32_t lineShift = (ccsidr & 7u) + 4u;
      uint32_t wayShift = (ways > 1u) ? static_cast<uint32_t>(__builtin_clz(ways - 1u)) : 0u;
      if (sets <= 1024u && ways <= 16u) {
        for (uint32_t s = 0; s < sets; s++) {
          for (uint32_t w = 0; w < ways; w++) {
            SCB_DCISW = (w << wayShift) | (s << lineShift);
          }
        }
        asm volatile("dsb");
      }
    }
    SCB_CCR |= (1u << 16);
    asm volatile("dsb; isb");
  }
}

extern "C" __attribute__((noreturn)) void kernel_main() {
  initClocksAndCore();
  Timing::init();
  KeyboardDriver::init();
  Battery::init();
  Display::init();
  Backlight::init();
  Kernel::usbInit();
  Kernel::initEvents();

  // Userland of this slot: header (0x30 bytes, magic 0xDEC0EDFE at both ends),
  // then its vector table {stack, entry}.
  const uint32_t *header = reinterpret_cast<const uint32_t *>(KERNEL_START + 0x20000);
  if (header[0] != 0xDEC0EDFE || header[11] != 0xDEC0EDFE) {
    Display::fill(0x001F);  // blue: no userland
    while (true) {
      asm volatile("wfi");
    }
  }
  jump_to_userland(header[12], header[13]);
  while (true) {
  }
}

extern "C" __attribute__((noreturn, used)) void Reset_Handler() {
  asm volatile("cpsid i");
  // Reset_Entry already configured MPU (Region 0 = FMC LCD 0x60000000 Strongly-Ordered,
  // Region 1/2 = 8 MiB external flash WBWA + OOB guard, PRIVDEFENA) and disabled SysTick.
  SYST_CSR = 0;
  asm volatile("dsb; isb");
  SCB_VTOR = reinterpret_cast<uint32_t>(k_vectors);
  for (uint32_t *s = &_data_load, *d = &_data_start; d < &_data_end;) *d++ = *s++;
  for (uint32_t *d = &_bss_start; d < &_bss_end;) *d++ = 0;
  for (uint32_t *s = &_ramfunc_load, *d = &_ramfunc_start; d < &_ramfunc_end;) *d++ = *s++;
  // FPU on; always stack the FP context on exceptions (no lazy stacking), so
  // the circuit breaker can save and restore a whole userland context.
  SCB_CPACR |= 0xFu << 20;
  FPU_FPCCR = (FPU_FPCCR | (1u << 31)) & ~(1u << 30);
  enableCaches();
  for (auto f = __init_array_start; f < __init_array_end; f++) (*f)();
  asm volatile("cpsie i");
  kernel_main();
}
