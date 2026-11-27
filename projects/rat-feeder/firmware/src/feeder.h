#pragma once
// ステッピングモーターで円盤を回し、N 区画分のエサを出す。
// ブロッキングしない: loop() から毎回 update() を呼ぶ。

#include <AccelStepper.h>
#include <stdint.h>

#include "rotor.h"

class Feeder {
 public:
  Feeder();

  void begin();
  void update();

  // 給餌を開始する。動作中なら false。
  bool start(uint8_t compartments);
  bool busy() const { return state_ != State::Idle; }
  // 給餌が完了したとき、1回だけ true を返す
  bool takeFinished();

  // 校正用: 指定ステップだけ回す（区画の位置合わせには影響しない）
  bool jog(int32_t steps);
  // 校正用: 今の位置を区画 0 とみなす
  void zeroHere();

  uint8_t compartmentIndex() const { return index_; }
  uint8_t remaining() const { return remaining_; }

 private:
  enum class State { Idle, Shaking, Advancing, Jogging };

  void finishMove();
  void beginCompartment();

  AccelStepper stepper_;
  feeder::RotorPlan plan_;
  State state_ = State::Idle;
  uint8_t index_ = 0;      // 現在の区画境界（0〜COMPARTMENTS-1）
  uint8_t remaining_ = 0;  // 残りの区画数
  bool finished_ = false;
};
