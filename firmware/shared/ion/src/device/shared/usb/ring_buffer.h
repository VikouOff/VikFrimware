#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace Ion {
namespace Device {
namespace USB {

/* Byte queue of a fixed capacity, read and written from the main loop only
 * (the USB device stack of the userland is polled, not interrupted). */
class RingBuffer {
 public:
  RingBuffer(uint8_t* data, size_t size)
      : m_data(data),
        m_capacity(size - 1),
        m_readIndex(0),
        m_writeIndex(0),
        m_count(0) {}

  size_t readable() const { return m_count; }
  size_t writable() const { return m_capacity - m_count; }

  /* Moves up to size bytes out of the buffer, returns how many were moved. */
  size_t read(uint8_t* buffer, size_t size);
  /* Moves up to size bytes into the buffer, returns how many were moved. */
  size_t write(const uint8_t* data, size_t size);
  /* Copies up to size bytes out of the buffer without removing them, returns
   * how many were copied. */
  size_t peek(uint8_t* buffer, size_t size) const;

  /* True if the buffer holds a complete line, that is a '\n'. */
  bool hasLine() const { return indexOfLineFeed() != m_capacity + 1; }

  /* Moves the first line of the buffer (its '\n' included) out of it into the
   * buffer, as a text string without the final '\n' nor '\r'. A line longer
   * than bufferSize - 1 is cut. A full buffer without any '\n' is a line of
   * its own, so that a host sending no line feed cannot block the buffer.
   * Returns the length of the text written. */
  size_t readLine(char* buffer, size_t bufferSize);

  void reset() { m_readIndex = m_writeIndex = m_count = 0; }

 private:
  size_t indexOfLineFeed() const;
  size_t nextIndex(size_t index) const {
    return index + 1 == m_capacity + 1 ? 0 : index + 1;
  }

  uint8_t* m_data;
  size_t m_capacity;
  size_t m_readIndex;
  size_t m_writeIndex;
  size_t m_count;
};

}  // namespace USB
}  // namespace Device
}  // namespace Ion
