#pragma once

#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <algorithm>

#ifndef ARDUINO
#define ARDUINO 10819
#endif
#ifndef ARDUINOJSON_ENABLE_ARDUINO_STRING
#define ARDUINOJSON_ENABLE_ARDUINO_STRING 1
#endif
#ifndef ARDUINOJSON_ENABLE_ARDUINO_STREAM
#define ARDUINOJSON_ENABLE_ARDUINO_STREAM 1
#endif
#ifndef ARDUINOJSON_ENABLE_PROGMEM
#define ARDUINOJSON_ENABLE_PROGMEM 0
#endif
#ifndef pgm_read_byte
#define pgm_read_byte(addr) (*reinterpret_cast<const uint8_t*>(addr))
#endif
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef F
#define F(s) (s)
#endif
#ifndef PSTR
#define PSTR(s) (s)
#endif

class __FlashStringHelper;

#define OUTPUT 1
#define INPUT 0
#define HIGH 1
#define LOW 0

typedef uint8_t byte;
typedef bool boolean;

namespace mbedo_mock_time {
inline unsigned long& mockMillisRef() {
  static unsigned long ms = 1000;
  return ms;
}
}  // namespace mbedo_mock_time

inline unsigned long millis() {
  return mbedo_mock_time::mockMillisRef();
}

inline void mbedoMockAdvanceMillis(unsigned long deltaMs) {
  mbedo_mock_time::mockMillisRef() += deltaMs;
}

inline void delay(unsigned long ms) {
  mbedo_mock_time::mockMillisRef() += ms;
}

inline void delayMicroseconds(unsigned int us) {
  (void)us;
}

inline void yield() {}

inline void pinMode(uint8_t pin, uint8_t mode) {
  (void)pin;
  (void)mode;
}

inline void digitalWrite(uint8_t pin, uint8_t val) {
  (void)pin;
  (void)val;
}

inline long random(long minVal, long maxVal) {
  if (maxVal <= minVal) return minVal;
  return minVal + (std::rand() % (maxVal - minVal));
}

class String {
public:
  String() = default;
  String(const char* s) : _s(s ? s : "") {}
  String(const String& other) = default;
  String(String&& other) noexcept = default;
  explicit String(int v) : _s(std::to_string(v)) {}
  explicit String(unsigned int v) : _s(std::to_string(v)) {}
  explicit String(long v) : _s(std::to_string(v)) {}
  explicit String(unsigned long v) : _s(std::to_string(v)) {}

  String& operator=(const String& other) = default;
  String& operator=(String&& other) noexcept = default;
  String& operator=(const char* s) {
    _s = s ? s : "";
    return *this;
  }

  void reserve(unsigned int size) { _s.reserve(size); }
  unsigned int length() const { return static_cast<unsigned int>(_s.size()); }
  const char* c_str() const { return _s.c_str(); }
  char operator[](unsigned int index) const { return _s[index]; }

  bool concat(const char* cstr, unsigned int len) {
    if (cstr && len > 0) _s.append(cstr, len);
    return true;
  }
  bool concat(const char* cstr) {
    if (cstr) _s.append(cstr);
    return true;
  }
  bool concat(char c) {
    _s.push_back(c);
    return true;
  }

  void trim() {
    size_t start = 0;
    while (start < _s.size() && std::isspace(static_cast<unsigned char>(_s[start]))) start++;
    size_t end = _s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(_s[end - 1]))) end--;
    _s = _s.substr(start, end - start);
  }

  void toLowerCase() {
    for (char& c : _s) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  }

  void toUpperCase() {
    for (char& c : _s) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
  }

  int indexOf(char ch, unsigned int fromIndex = 0) const {
    if (fromIndex >= _s.size()) return -1;
    size_t pos = _s.find(ch, fromIndex);
    return pos == std::string::npos ? -1 : static_cast<int>(pos);
  }

  int indexOf(const char* str, unsigned int fromIndex = 0) const {
    if (!str || fromIndex >= _s.size()) return -1;
    size_t pos = _s.find(str, fromIndex);
    return pos == std::string::npos ? -1 : static_cast<int>(pos);
  }

  int indexOf(const String& str, unsigned int fromIndex = 0) const {
    return indexOf(str.c_str(), fromIndex);
  }

  bool startsWith(const char* prefix) const {
    if (!prefix) return false;
    size_t n = std::strlen(prefix);
    return _s.size() >= n && _s.compare(0, n, prefix) == 0;
  }

  bool startsWith(const String& prefix) const {
    return startsWith(prefix.c_str());
  }

  bool endsWith(const char* suffix) const {
    if (!suffix) return false;
    size_t n = std::strlen(suffix);
    return _s.size() >= n && _s.compare(_s.size() - n, n, suffix) == 0;
  }

  bool endsWith(const String& suffix) const {
    return endsWith(suffix.c_str());
  }

  String substring(unsigned int beginIndex) const {
    if (beginIndex >= _s.size()) return String("");
    return String(_s.substr(beginIndex).c_str());
  }

  String substring(unsigned int beginIndex, unsigned int endIndex) const {
    if (beginIndex >= _s.size() || endIndex <= beginIndex) return String("");
    size_t count = std::min(static_cast<size_t>(endIndex - beginIndex), _s.size() - beginIndex);
    return String(_s.substr(beginIndex, count).c_str());
  }

  void replace(const char* findStr, const char* replaceStr) {
    if (!findStr || !replaceStr || findStr[0] == '\0') return;
    size_t fLen = std::strlen(findStr);
    size_t rLen = std::strlen(replaceStr);
    size_t pos = 0;
    while ((pos = _s.find(findStr, pos)) != std::string::npos) {
      _s.replace(pos, fLen, replaceStr);
      pos += rLen;
    }
  }

  long toInt() const { return std::atol(_s.c_str()); }
  float toFloat() const { return static_cast<float>(std::atof(_s.c_str())); }

  String& operator+=(const String& rhs) { _s += rhs._s; return *this; }
  String& operator+=(const char* rhs) { if (rhs) _s += rhs; return *this; }
  String& operator+=(char c) { _s += c; return *this; }
  String& operator+=(int v) { _s += std::to_string(v); return *this; }
  String& operator+=(unsigned int v) { _s += std::to_string(v); return *this; }
  String& operator+=(long v) { _s += std::to_string(v); return *this; }
  String& operator+=(unsigned long v) { _s += std::to_string(v); return *this; }

  friend String operator+(const String& a, const String& b) {
    String r(a);
    r += b;
    return r;
  }
  friend String operator+(const String& a, const char* b) {
    String r(a);
    r += b;
    return r;
  }
  friend String operator+(const char* a, const String& b) {
    String r(a);
    r += b;
    return r;
  }

  bool operator==(const String& rhs) const { return _s == rhs._s; }
  bool operator==(const char* rhs) const { return _s == (rhs ? rhs : ""); }
  bool operator!=(const String& rhs) const { return !(*this == rhs); }
  bool operator!=(const char* rhs) const { return !(*this == rhs); }

private:
  std::string _s;
};

class IPAddress {
public:
  IPAddress() : _octets{0, 0, 0, 0} {}
  IPAddress(uint8_t a, uint8_t b, uint8_t c, uint8_t d) : _octets{a, b, c, d} {}
  String toString() const {
    char buf[24];
    std::snprintf(buf, sizeof(buf), "%u.%u.%u.%u", _octets[0], _octets[1], _octets[2], _octets[3]);
    return String(buf);
  }
private:
  uint8_t _octets[4];
};

class Print;
class Printable {
public:
  virtual ~Printable() {}
  virtual size_t printTo(Print& p) const = 0;
};

class Print {
public:
  virtual ~Print() {}
  virtual size_t write(uint8_t b) = 0;
  virtual size_t write(const uint8_t* buffer, size_t size) {
    size_t n = 0;
    for (size_t i = 0; i < size; i++) {
      n += write(buffer[i]);
    }
    return n;
  }
  size_t print(const char* s) {
    if (!s) return 0;
    return write(reinterpret_cast<const uint8_t*>(s), std::strlen(s));
  }
  size_t print(const String& s) {
    return write(reinterpret_cast<const uint8_t*>(s.c_str()), s.length());
  }
  size_t print(char c) { return write(static_cast<uint8_t>(c)); }
  size_t print(int v) { return print(String(v)); }
  size_t print(unsigned int v) { return print(String(v)); }
  size_t print(long v) { return print(String(v)); }
  size_t print(unsigned long v) { return print(String(v)); }
  size_t println() { return print("\r\n"); }
  size_t println(const char* s) { return print(s) + println(); }
  size_t println(const String& s) { return print(s) + println(); }
  size_t println(char c) { return print(c) + println(); }
  size_t println(int v) { return print(v) + println(); }
  size_t println(unsigned int v) { return print(v) + println(); }
  size_t println(long v) { return print(v) + println(); }
  size_t println(unsigned long v) { return print(v) + println(); }
};

class Stream : public Print {
public:
  virtual int available() = 0;
  virtual int read() = 0;
  virtual int peek() = 0;
  virtual void flush() {}
  void setTimeout(unsigned long timeout) { _timeout = timeout; }
  String readStringUntil(char terminator) {
    String out;
    while (available() > 0) {
      int c = read();
      if (c < 0 || static_cast<char>(c) == terminator) break;
      out += static_cast<char>(c);
    }
    return out;
  }
protected:
  unsigned long _timeout = 1000;
};

class NullSerial : public Stream {
public:
  size_t write(uint8_t) override { return 1; }
  int available() override { return 0; }
  int read() override { return -1; }
  int peek() override { return -1; }
};

inline NullSerial Serial;
