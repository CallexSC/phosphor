#pragma once
#include <HTTPClient.h>

// Cap decoded bytes for both chunked and fixed-length responses.
class BoundedBody final : public Stream {
  String &body;
  size_t limit;
  uint32_t started = millis();
public:
  BoundedBody(String &out, size_t maxBytes) : body(out), limit(maxBytes) {}
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
  size_t write(uint8_t byte) override { return write(&byte, 1); }
  size_t write(const uint8_t *data, size_t n) override {
    if (millis()-started > 10000 || n > limit-body.length()) return 0;
    return body.concat(reinterpret_cast<const char *>(data), n) ? n : 0;
  }
  bool receive(HTTPClient &http) {
    if (http.getSize() > int(limit)) return false;
    int n = http.writeToStream(this);
    return n > 0 && n == int(body.length()) && millis()-started <= 10000;
  }
};
