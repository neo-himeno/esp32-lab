#pragma once
// ロータリー円盤の区画とモーター位置（ステップ数）の対応づけ
// 28BYJ-48 は 1回転 ≈ 4076 ハーフステップで、区画数で割り切れない。
// 毎回「区画番号 → 絶対位置」で計算することで、端数の誤差が溜まらないようにする。

#include <stdint.h>

namespace feeder {

class RotorPlan {
 public:
  RotorPlan(int32_t stepsPerRev, uint8_t compartments)
      : stepsPerRev_(stepsPerRev), compartments_(compartments ? compartments : 1) {}

  // 区画境界 index（0〜compartments）の絶対位置。index == compartments で1回転ちょうど。
  int32_t positionOf(uint8_t index) const {
    // 四捨五入（負にはならない）
    const int64_t num = static_cast<int64_t>(index) * stepsPerRev_ * 2 + compartments_;
    return static_cast<int32_t>(num / (2 * static_cast<int64_t>(compartments_)));
  }

  int32_t stepsPerRev() const { return stepsPerRev_; }
  uint8_t compartments() const { return compartments_; }

 private:
  int32_t stepsPerRev_;
  uint8_t compartments_;
};

}  // namespace feeder
