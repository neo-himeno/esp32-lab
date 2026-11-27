#include "panel.h"

#include <Arduino.h>

#include "config.h"

// ---------------- Button ----------------

void Button::begin() {
  pinMode(pin_, INPUT_PULLUP);
  lastRaw_ = stable_ = (digitalRead(pin_) == LOW);
  // 起動時に押されていても、離すまでは反応させない
  longFired_ = stable_;
}

Button::Event Button::update(uint32_t nowMs) {
  const bool raw = (digitalRead(pin_) == LOW);  // 押すと LOW
  if (raw != lastRaw_) {
    lastRaw_ = raw;
    lastChangeMs_ = nowMs;
  }

  if (nowMs - lastChangeMs_ >= BUTTON_DEBOUNCE_MS && raw != stable_) {
    stable_ = raw;
    if (stable_) {
      pressStartMs_ = nowMs;
      longFired_ = false;
    } else {
      const bool wasLong = longFired_;
      longFired_ = false;
      if (!wasLong && nowMs - pressStartMs_ < BUTTON_SHORT_MAX_MS) return Event::ShortPress;
      // 1〜5秒で離した場合は何もしない（キャンセル扱い）
    }
  }

  if (stable_ && !longFired_ && nowMs - pressStartMs_ >= BUTTON_LONG_MS) {
    longFired_ = true;
    return Event::LongHold;
  }
  return Event::None;
}

// ---------------- Buzzer ----------------

const uint16_t Buzzer::kAccepted[] = {80, 0};
const uint16_t Buzzer::kDone[] = {80, 80, 80, 0};
const uint16_t Buzzer::kRejected[] = {600, 0};
const uint16_t Buzzer::kOverride[] = {60, 60, 60, 60, 60, 0};

void Buzzer::begin() {
  pinMode(pin_, OUTPUT);
  apply(false);
}

void Buzzer::apply(bool on) { digitalWrite(pin_, on ? HIGH : LOW); }

void Buzzer::play(const uint16_t* pattern) {
  pattern_ = pattern;
  step_ = 0;
  started_ = false;
}

void Buzzer::update(uint32_t nowMs) {
  if (!pattern_) return;
  if (!started_) {
    started_ = true;
    stepStartMs_ = nowMs;
    apply(true);
    return;
  }
  if (nowMs - stepStartMs_ < pattern_[step_]) return;

  step_++;
  if (pattern_[step_] == 0) {
    apply(false);
    pattern_ = nullptr;
    return;
  }
  stepStartMs_ = nowMs;
  apply(step_ % 2 == 0);  // 偶数番目 = 鳴る、奇数番目 = 止まる
}

// ---------------- StatusLed ----------------

void StatusLed::begin() {
  pinMode(pin_, OUTPUT);
  digitalWrite(pin_, LOW);
}

void StatusLed::update(uint32_t nowMs) {
  bool on;
  if (mode_ == Mode::Busy) {
    on = (nowMs / 100) % 2 == 0;  // 速い点滅
  } else {
    on = (nowMs % 2000) < 50;  // 2秒ごとに一瞬光る（生きている合図）
  }
  digitalWrite(pin_, on ? HIGH : LOW);
}
