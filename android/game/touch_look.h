// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <mutex>

namespace bo2zm::android {
struct MouseCounts { int32_t x = 0, y = 0; };


class TouchLook {
  std::mutex mutex_;
  int owner_ = -1;
  float last_x_ = 0, last_y_ = 0, aspect_ = 1, dx_ = 0, dy_ = 0, fraction_x_ = 0, fraction_y_ = 0;
  float gyro_dx_ = 0, gyro_dy_ = 0, gyro_fraction_x_ = 0, gyro_fraction_y_ = 0;
  bool new_gesture_ = false;
  void Reset() {
    owner_ = -1; dx_ = dy_ = fraction_x_ = fraction_y_ = 0;
    gyro_dx_ = gyro_dy_ = gyro_fraction_x_ = gyro_fraction_y_ = 0; new_gesture_ = false;
  }
 public:
  void Cancel() { std::lock_guard lock(mutex_); Reset(); }
  void Gyro(float dx, float dy) {
    if (!std::isfinite(dx) || !std::isfinite(dy) || std::abs(dx) > 10000 || std::abs(dy) > 10000) return;
    std::lock_guard lock(mutex_);
    gyro_dx_ += dx; gyro_dy_ += dy;
    if (!std::isfinite(gyro_dx_) || !std::isfinite(gyro_dy_) || std::abs(gyro_dx_) > 100000000 || std::abs(gyro_dy_) > 100000000) Reset();
  }
  void Touch(int action, int pointer, float x, float y, float width, float height) {
    std::lock_guard lock(mutex_);
    if (action == 3) { Reset(); return; }
    if (pointer < 0 || !std::isfinite(x) || !std::isfinite(y) || !std::isfinite(width) ||
        !std::isfinite(height) || width < 1 || height < 1 || width > 100000 || height > 100000 ||
        std::abs(x) > 1024 || std::abs(y) > 1024) return;
    const float px = x * 1280.0f, py = y * 720.0f;
    if (action == 0) {
      if (owner_ != -1) return;
      owner_ = pointer; last_x_ = px; last_y_ = py;
      aspect_ = (width / height) * .5625f; new_gesture_ = true;
    } else if ((action == 1 || action == 2) && owner_ == pointer) {
      dx_ = std::fma(px - last_x_, aspect_, dx_);
      dy_ += py - last_y_; last_x_ = px; last_y_ = py;
      if (action == 2) owner_ = -1;
    }
  }
  MouseCounts Consume() {
    std::lock_guard lock(mutex_);
    if (new_gesture_) { fraction_x_ = fraction_y_ = 0; new_gesture_ = false; }

    const float x = dx_ * 1.5f + fraction_x_, y = dy_ * 1.5f + fraction_y_;
    const float gx = gyro_dx_ * 1.5f + gyro_fraction_x_, gy = gyro_dy_ * 1.5f + gyro_fraction_y_;
    dx_ = dy_ = gyro_dx_ = gyro_dy_ = 0;

    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(gx) || !std::isfinite(gy) ||
        std::abs(x) > 100000000 || std::abs(y) > 100000000 || std::abs(gx) > 100000000 || std::abs(gy) > 100000000) {
      Reset(); return {};
    }
    const int64_t touch_x = int64_t(x), touch_y = int64_t(y);
    const int64_t gyro_x = int64_t(gx), gyro_y = int64_t(gy);
    const int64_t total_x = touch_x + gyro_x, total_y = touch_y + gyro_y;
    MouseCounts result{int32_t(std::clamp(total_x, int64_t(INT32_MIN), int64_t(INT32_MAX))),
                       int32_t(std::clamp(total_y, int64_t(INT32_MIN), int64_t(INT32_MAX)))};
    fraction_x_ = x - float(touch_x); fraction_y_ = y - float(touch_y);
    gyro_fraction_x_ = gx - float(gyro_x); gyro_fraction_y_ = gy - float(gyro_y);
    if (owner_ == -1) fraction_x_ = fraction_y_ = 0;
    return result;
  }
};
inline TouchLook& RelativeTouch() { static TouchLook value; return value; }
}
