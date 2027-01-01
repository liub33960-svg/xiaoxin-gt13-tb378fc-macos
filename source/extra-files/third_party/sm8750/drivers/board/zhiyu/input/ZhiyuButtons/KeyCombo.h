// SPDX-License-Identifier: BSD-2-Clause-Patent
#ifndef ZHIYU_BUTTONS_KEY_COMBO_H
#define ZHIYU_BUTTONS_KEY_COMBO_H
#include <stdint.h>
#include "HidReports.h"
#include "PowerKey.h"

namespace zhiyubuttons {

constexpr uint32_t kCombineKeyDelayMs = 150;
constexpr uint8_t kKeyNearVolume = kKeyVolumeDown, kScreenshotKeys = kKeyPower | kKeyNearVolume;

struct ComboStep {
  uint8_t keys;
  bool pulseNear;
  bool screenshot;
};

class KeyCombo {
 public:
  ComboStep update(uint8_t down, bool enabled, uint64_t ms)
  {
    ComboStep out{down, false, false};
    const bool pair = down == kScreenshotKeys, inTime = ms - since_ <= kCombineKeyDelayMs;
    if (!enabled) state_ = State::passing;
    switch (state_) {
    case State::idle:
      if (!down) break;
      state_ = pair ? State::chord : down == kKeyNearVolume ? State::nearFirst : down == kKeyPower ? State::powerFirst : State::passing;
      since_ = ms;
      break;
    case State::nearFirst:
      if (down == kKeyNearVolume && ms - since_ < kCombineKeyDelayMs) break;
      out.pulseNear = !(down & kKeyNearVolume);
      state_ = pair && inTime ? State::chord : State::passing;
      since_ = ms;
      break;
    case State::powerFirst:
      if (down != kKeyPower) state_ = pair && inTime ? State::chord : State::passing;
      break;
    case State::chord:
      if (down & ~kScreenshotKeys) {
        state_ = State::passing;
      } else if (!pair) {
        state_ = State::taken;
        out.screenshot = true;
      } else if (ms - since_ >= kLongPressMs) {
        state_ = State::longPress;
      }
      break;
    case State::longPress:
    case State::taken:
    case State::passing:
      break;
    }
    if (state_ == State::nearFirst || state_ == State::chord || state_ == State::longPress) out.keys &= ~kKeyNearVolume;
    if (state_ == State::taken) out.keys &= ~kScreenshotKeys;
    if (!down) state_ = State::idle;
    return out;
  }
  void reset() { state_ = State::idle; }
 private:
  enum class State : uint8_t { idle, nearFirst, powerFirst, chord, longPress, taken, passing };
  State state_ = State::idle;
  uint64_t since_ = 0;
};

}  // namespace zhiyubuttons
#endif
