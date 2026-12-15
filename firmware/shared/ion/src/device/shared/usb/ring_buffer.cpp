#include "ring_buffer.h"

#include <algorithm>

namespace Ion {
namespace Device {
namespace USB {

size_t RingBuffer::read(uint8_t* buffer, size_t size) {
  size_t read = 0;
  while (read < size && m_count > 0) {
    // The bytes end at the write index, or at the end of the storage
    size_t chunkEnd = m_readIndex < m_writeIndex ? m_writeIndex : m_capacity + 1;
    size_t chunk = std::min({size - read, chunkEnd - m_readIndex, m_count});
    memcpy(buffer + read, m_data + m_readIndex, chunk);
    m_readIndex = nextIndex(m_readIndex + chunk - 1);
    m_count -= chunk;
    read += chunk;
  }
  return read;
}

size_t RingBuffer::write(const uint8_t* data, size_t size) {
  size_t written = 0;
  while (written < size && m_count < m_capacity) {
    /* The free bytes end before the read index, or at the end of the storage.
     * The byte before the read index always stays free, so that a full
     * buffer tells apart from an empty one. */
    size_t chunkEnd = m_writeIndex < m_readIndex ? m_readIndex : m_capacity + 1;
    size_t chunk =
        std::min({size - written, chunkEnd - m_writeIndex, m_capacity - m_count});
    memcpy(m_data + m_writeIndex, data + written, chunk);
    m_writeIndex = nextIndex(m_writeIndex + chunk - 1);
    m_count += chunk;
    written += chunk;
  }
  return written;
}

size_t RingBuffer::peek(uint8_t* buffer, size_t size) const {
  size_t index = m_readIndex;
  size_t copied = 0;
  while (copied < size && copied < m_count) {
    buffer[copied++] = m_data[index];
    index = nextIndex(index);
  }
  return copied;
}

size_t RingBuffer::indexOfLineFeed() const {
  size_t index = m_readIndex;
  for (size_t i = 0; i < m_count; i++) {
    if (m_data[index] == '\n') {
      return index;
    }
    index = nextIndex(index);
  }
  return m_capacity + 1;
}

size_t RingBuffer::readLine(char* buffer, size_t bufferSize) {
  size_t lineEnd;
  bool found = hasLine();
  if (found) {
    lineEnd = indexOfLineFeed();
  } else if (m_count == m_capacity) {
    // A full buffer without any line feed is a line of its own.
    lineEnd = m_writeIndex;
  } else {
    return 0;
  }
  size_t length = 0;
  while (m_readIndex != lineEnd) {
    uint8_t byte = m_data[m_readIndex];
    m_readIndex = nextIndex(m_readIndex);
    m_count--;
    if (length + 1 < bufferSize) {
      buffer[length++] = byte;
    }
  }
  if (found) {
    // Skip the line feed
    m_readIndex = nextIndex(m_readIndex);
    m_count--;
  }
  while (length > 0 && buffer[length - 1] == '\r') {
    length--;
  }
  buffer[length] = 0;
  return length;
}

}  // namespace USB
}  // namespace Device
}  // namespace Ion
