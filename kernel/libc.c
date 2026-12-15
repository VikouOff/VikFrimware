/* The few C library functions the kernel and the shared Ion code call. */
#include <stddef.h>
#include <stdint.h>

void *memcpy(void *d, const void *s, size_t n) {
  uint8_t *dd = d;
  const uint8_t *ss = s;
  while (n--) *dd++ = *ss++;
  return d;
}

void *memmove(void *d, const void *s, size_t n) {
  uint8_t *dd = d;
  const uint8_t *ss = s;
  if (dd < ss) {
    while (n--) *dd++ = *ss++;
  } else {
    while (n--) dd[n] = ss[n];
  }
  return d;
}

void *memset(void *d, int c, size_t n) {
  uint8_t *dd = d;
  while (n--) *dd++ = (uint8_t)c;
  return d;
}

int memcmp(const void *a, const void *b, size_t n) {
  const uint8_t *x = a, *y = b;
  for (; n--; x++, y++) {
    if (*x != *y) return *x - *y;
  }
  return 0;
}

size_t strlen(const char *s) {
  size_t n = 0;
  while (s[n]) n++;
  return n;
}

size_t strlcpy(char *d, const char *s, size_t size) {
  size_t len = strlen(s);
  if (size) {
    size_t n = len < size - 1 ? len : size - 1;
    memcpy(d, s, n);
    d[n] = 0;
  }
  return len;
}

void __assert(const char *expression, const char *file, int line) {
  (void)expression, (void)file, (void)line;
  for (;;) {
  }
}
