// Just enough of Arduino for PubSubClient to build on this computer (test_mqtt_frame only).
#pragma once
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef bool boolean;
typedef uint8_t byte;

// Each call moves 1 ms, so a read that waits for bytes that never come times out.
inline unsigned long millis() {
  static unsigned long now = 0;
  return now++;
}
inline void yield() {}
#define pgm_read_byte_near(address) (*(const uint8_t*)(address))

class Print {
 public:
  virtual ~Print() = default;
  virtual size_t write(uint8_t) = 0;
  virtual size_t write(const uint8_t* buffer, size_t size) = 0;
};

class Stream : public Print {
 public:
  virtual int available() = 0;
  virtual int read() = 0;
  virtual int peek() = 0;
  virtual void flush() = 0;
};
