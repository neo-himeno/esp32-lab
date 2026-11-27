#include "feeder.h"

#include "config.h"

// AccelStepper で 28BYJ-48 を回すときは IN1, IN3, IN2, IN4 の順に渡す
Feeder::Feeder()
    : stepper_(AccelStepper::HALF4WIRE, PIN_STEPPER_IN1, PIN_STEPPER_IN3, PIN_STEPPER_IN2,
               PIN_STEPPER_IN4, false),
      plan_(STEPS_PER_REV, COMPARTMENTS) {}

void Feeder::begin() {
  stepper_.setMaxSpeed(STEPPER_MAX_SPEED);
  stepper_.setAcceleration(STEPPER_ACCEL);
  stepper_.setCurrentPosition(0);
  stepper_.disableOutputs();  // 待機中はコイルに通電しない（発熱防止）
}

bool Feeder::start(uint8_t compartments) {
  if (busy() || compartments == 0) return false;
  remaining_ = compartments;
  finished_ = false;
  stepper_.enableOutputs();
  beginCompartment();
  return true;
}

void Feeder::beginCompartment() {
  // 少し戻してから進める（種のひっかかりをほぐす）
  state_ = State::Shaking;
  stepper_.moveTo(plan_.positionOf(index_) - SHAKE_STEPS);
}

bool Feeder::jog(int32_t steps) {
  if (busy()) return false;
  stepper_.enableOutputs();
  state_ = State::Jogging;
  stepper_.move(steps);
  return true;
}

void Feeder::zeroHere() {
  if (busy()) return;
  stepper_.setCurrentPosition(0);
  index_ = 0;
}

bool Feeder::takeFinished() {
  const bool f = finished_;
  finished_ = false;
  return f;
}

void Feeder::update() {
  if (state_ == State::Idle) return;
  stepper_.run();
  if (stepper_.distanceToGo() == 0) finishMove();
}

void Feeder::finishMove() {
  switch (state_) {
    case State::Shaking:
      state_ = State::Advancing;
      stepper_.moveTo(plan_.positionOf(index_ + 1));
      return;

    case State::Advancing:
      index_++;
      if (index_ >= plan_.compartments()) {
        // 1周したら座標を 0 に戻す（位置の値が増え続けないように）
        index_ = 0;
        stepper_.setCurrentPosition(0);
      }
      remaining_--;
      if (remaining_ > 0) {
        beginCompartment();
        return;
      }
      stepper_.disableOutputs();
      state_ = State::Idle;
      finished_ = true;
      return;

    case State::Jogging:
      // jog 後は区画の位置がずれるので、必要なら zero で合わせ直す
      stepper_.disableOutputs();
      state_ = State::Idle;
      return;

    case State::Idle:
      return;
  }
}
