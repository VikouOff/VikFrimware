#pragma once

namespace Ion {
namespace Splash {

/* Draws the boot animation, between Ion::Init and ion_main. */
void play();

/* Called once each frame of the splash is on screen. The simulator uses it to
 * show them; nothing sets it on the device. */
void setFrameCallback(void (*callback)());

}  // namespace Splash
}  // namespace Ion
