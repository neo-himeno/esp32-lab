#pragma once
// 本体の操作パネル: ボタン、ブザー、状態 LED（すべてブロッキングしない）

#include <stdint.h>

class Button {
 public:
  enum class Event { None, ShortPress, LongHold };

  explicit Button(uint8_t pin) : pin_(pin) {}
  void begin();
  Event update(uint32_t nowMs);
  bool pressed() const { return stable_; }

 private:
  uint8_t pin_;
  bool lastRaw_ = false;
  bool stable_ = false;
  bool longFired_ = false;
  uint32_t lastChangeMs_ = 0;
  uint32_t pressStartMs_ = 0;
};

class Buzzer {
 public:
  // 鳴らし方: {鳴る ms, 止まる ms, 鳴る ms, ..., 0}
  static const uint16_t kAccepted[];  // ピッ
  static const uint16_t kDone[];      // ピピッ
  static const uint16_t kRejected[];  // ピーー
  static const uint16_t kOverride[];  // ピピピッ

  explicit Buzzer(uint8_t pin) : pin_(pin) {}
  void begin();
  void play(const uint16_t* pattern);
  void update(uint32_t nowMs);

 private:
  void apply(bool on);

  uint8_t pin_;
  const uint16_t* pattern_ = nullptr;
  uint8_t step_ = 0;
  uint32_t stepStartMs_ = 0;
  bool started_ = false;
};

class StatusLed {
 public:
  enum class Mode { Idle, Busy };

  explicit StatusLed(uint8_t pin) : pin_(pin) {}
  void begin();
  void setMode(Mode m) { mode_ = m; }
  void update(uint32_t nowMs);

 private:
  uint8_t pin_;
  Mode mode_ = Mode::Idle;
};
