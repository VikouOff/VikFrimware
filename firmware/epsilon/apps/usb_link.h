#pragma once

#include <stddef.h>

/* Cooki: the USB data link. In data mode (Settings > USB), a plugged cable
 * makes the calculator a serial port (CDC-ACM) instead of the DFU device of
 * the installers. Lines that the computer sends starting with '!' are
 * commands for the firmware (!help); the other lines go to Python's input(),
 * and Python's print() goes to the computer too. */
namespace UsbLink {

bool DataMode();
void SetDataMode(bool data);
/* Called by the run loop: moves the bytes, runs the commands. Returns true
 * once the computer asked for the DFU mode (!dfu): the caller enters it. */
bool Poll();
/* The first line received that is not a command, without its line feed;
 * false if there is none yet. */
bool TakeInputLine(char* buffer, size_t size);
// Sends all the bytes, waiting for room (2 s at most without progress)
void Send(const void* bytes, size_t size);

}  // namespace UsbLink
