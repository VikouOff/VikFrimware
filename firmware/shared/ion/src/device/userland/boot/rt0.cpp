#include <config/board.h>
#include <ion.h>
#include <ion/exam_mode.h>
#include <ion/src/shared/init.h>
#include <ion/src/shared/splash.h>
#include <shared/boot/rt0.h>
#include <shared/drivers/usb.h>
#include <stdlib.h>

#include "isr.h"

void __attribute__((noinline)) start() {
  Ion::Device::Init::configureRAM();
  Ion::Init();
  // Initialize slotInfo to be accessible to Kernel
  Ion::Device::USB::slotInfo();
  /* Cooki: external apps are kept at startup, whatever the reset type. The
   * official software removes them here. A reset asked from the Settings app
   * still calls deleteApps on its own (see coreDeleteApps). */
  // Ion::ExternalApps::deleteApps(Ion::ExamMode::get().isActive(), true);
  /* Cooki: boot animation, as soon as the screen is ours (see
   * shared/ion/src/shared/splash.cpp). */
  Ion::Splash::play();
  ion_main(0, nullptr);
  abort();
}
