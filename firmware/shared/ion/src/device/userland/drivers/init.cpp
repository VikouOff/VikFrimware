#include <ion/display.h>
#include <ion/storage/file_system.h>
#include <ion/usb.h>

namespace Ion {

void Init() {
  Display::Context::SharedContext.init();
  Storage::FileSystem::sharedFileSystem.init();
  Storage::FileSystem::sharedFileSystem->restoreCopy();
  Ion::USB::Data::init();
}

}  // namespace Ion
