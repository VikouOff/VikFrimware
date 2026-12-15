#include "static_descriptor.h"

namespace Ion {
namespace Device {
namespace USB {

void StaticDescriptor::push(Channel* c) const {
  for (uint8_t i = 0; i < m_length; i++) {
    c->push(m_bytes[i]);
  }
}

}  // namespace USB
}  // namespace Device
}  // namespace Ion
