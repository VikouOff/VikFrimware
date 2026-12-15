#pragma once

#include <stdint.h>

#include "descriptor.h"

namespace Ion {
namespace Device {
namespace USB {

/* A descriptor whose bytes are a constant array, which the compiler leaves in
 * read-only memory. */
class StaticDescriptor : public Descriptor {
 public:
  constexpr StaticDescriptor(const uint8_t* bytes, uint8_t length)
      : Descriptor(bytes[1]), m_bytes(bytes), m_length(length) {}

 protected:
  void push(Channel* c) const override;
  uint8_t bLength() const override { return m_length; }

 private:
  const uint8_t* m_bytes;
  uint8_t m_length;
};

}  // namespace USB
}  // namespace Device
}  // namespace Ion
