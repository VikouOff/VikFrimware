#include "usb_link.h"

#include <ion.h>
#include <ion/usb.h>
#include <poincare/print.h>
#include <string.h>

#include "apps_container.h"

namespace UsbLink {

namespace Data = Ion::USB::Data;

namespace {

/* In the storage rather than in a static, which would move where the external
 * apps' RAM starts (see the .bss section in userland_shared.ld); the storage
 * copy in flash keeps it across a RESET */
struct __attribute__((packed)) LinkData {
  constexpr static char k_recordName[] = "us";
  uint8_t dataMode = 0;
};

/* Whether TakeInputLine was called since the last Poll: Python's input()
 * waits for a line. A single byte of .bss, which the external apps' RAM can
 * spare (see the ASSERT in userland_shared.ld). */
bool s_inputWanted = false;

LinkData* Record() {
  Ion::Storage::FileSystem* fs = Ion::Storage::FileSystem::sharedFileSystem;
  if (!fs->hasRecord(Ion::Storage::Record(LinkData::k_recordName,
                                          Ion::Storage::systemExtension))) {
    fs->initSystemRecord<LinkData>();
  }
  return fs->findSystemRecord<LinkData>();
}

void SendText(const char* text) { Send(text, strlen(text)); }

// The screen, row by row: "screen 320 240\n", then RGB565 pixels, little-endian
void SendScreen() {
  char head[32];
  Poincare::Print::CustomPrintf(head, sizeof(head), "screen %i %i\n",
                                Ion::Display::Width, Ion::Display::Height);
  SendText(head);
  KDColor row[Ion::Display::Width];
  for (int y = 0; y < Ion::Display::Height; y++) {
    Ion::Display::pullRect(KDRect(0, y, Ion::Display::Width, 1), row);
    Send(row, sizeof(row));
  }
}

void RunCommand(const char* line) {
  char answer[96];
  if (strncmp(line, "!info", 5) == 0) {
    Poincare::Print::CustomPrintf(
        answer, sizeof(answer), "Vik firmware %s, %s, battery %imV\n",
        Ion::softwareVersion(),
        AppsContainer::sharedAppsContainer()->statusText(),
        static_cast<int>(Ion::Battery::voltage() * 1000));
    SendText(answer);
  } else if (strncmp(line, "!screen", 7) == 0) {
    SendScreen();
  } else if (strncmp(line, "!dfu", 4) == 0) {
    SendText("ok: DFU mode, for the installers\n");
    Data::requestDFU();
  } else {
    SendText(
        "!info   version, status bar, battery\n"
        "!screen the screen: a line \"screen 320 240\", then RGB565 pixels\n"
        "!dfu    DFU mode (installers, vik-shell.mjs) until the cable is "
        "plugged again\n"
        "other lines go to Python's input(); print() comes here\n");
  }
}

}  // namespace

bool DataMode() { return Record()->dataMode != 0; }

void SetDataMode(bool data) { Record()->dataMode = data; }

void Send(const void* bytes, size_t size) {
  const uint8_t* p = static_cast<const uint8_t*>(bytes);
  uint64_t progress = Ion::Timing::millis();
  while (size > 0 && Data::hostOpenedPort()) {
    size_t written = Data::write(p, size);
    p += written;
    size -= written;
    if (written > 0) {
      progress = Ion::Timing::millis();
    } else if (Ion::Timing::millis() - progress > 2000) {
      return;  // the computer stopped reading
    }
    Data::poll();
  }
}

bool Poll() {
  if (!Data::isEnabled()) {
    return false;
  }
  Data::poll();
  bool inputWanted = s_inputWanted;
  s_inputWanted = false;
  /* Only the first line received is looked at: one that nobody takes would
   * hold back the commands behind it, so it never stays. */
  char line[64];
  size_t n = Data::peek(line, sizeof(line) - 1);
  line[n] = 0;
  bool complete = strchr(line, '\n') != nullptr;
  bool full = n == sizeof(line) - 1;
  if (n > 0 && line[0] == '!') {
    if (complete) {
      Data::readLine(line, sizeof(line));
      RunCommand(line);
    } else if (full) {
      Data::read(line, n);  // too long for a command: dropped
    }
  } else if (n > 0 && !inputWanted && (complete || full)) {
    // For Python's input(), but no input() waits: dropped
    if (complete) {
      Data::readLine(line, sizeof(line));
    } else {
      Data::read(line, n);
    }
  }
  return Data::takeDFURequest();
}

bool TakeInputLine(char* buffer, size_t size) {
  s_inputWanted = true;
  char first;
  if (Data::peek(&first, 1) == 0 || first == '!') {
    return false;
  }
  size_t n = Data::readLine(buffer, size);
  if (n == 0) {
    return false;
  }
  // Without its line feed (and the carriage return of some terminals)
  while (n > 0 && (buffer[n - 1] == '\n' || buffer[n - 1] == '\r')) {
    buffer[--n] = 0;
  }
  return true;
}

}  // namespace UsbLink
