// SPDX-License-Identifier: BSD-2-Clause-Patent
// Lenovo Xiaoxin Pad Pro GT 13 (TB378FC / zhiyu) charge-limit & bypass state machine
// over standard Qualcomm BATTMGR PBM_OP_BATTERY_SET (0x31) prop=10 (BATT_CHG_CTRL_LIM, uA).
//
// Hard safety invariants (TB378FC live-measured FirmwareChargeLimitUA = 9,400,000 uA):
//   - NEVER touches OPlus vendor opcodes, USB SETs, or charge-pump drivers.
//   - ONLY ever emits {opcode=0x31, property=10, value in {0, stockFccUA}} where
//     stockFccUA defaults to live-verified 9,400,000 uA (9.4 A) and auto-latches
//     the firmware's initial reported FirmwareChargeLimitUA (clamped 2A..10A).
//   - Forces restore to stockFccUA on stop/reboot/poweroff, PMIC-GLINK disconnect/reconnect,
//     return to Stock mode, or emergency low SOC (<= 10.00%).
//   - Zero automatic writes on boot in Stock mode when never dirtied.
#pragma once
#include <stdint.h>
#include "BatteryBattmgr.h"
#include "ChargeModel.h"

namespace zhiyupower {

constexpr uint32_t kZhiyuFccStockDefaultUA     = 9400000u; // TB378FC live-verified stock FirmwareChargeLimitUA (9.4 A)
constexpr uint32_t kZhiyuFccStockMinUA         = 2000000u; // Sanity floor for auto-latched stock FCC
constexpr uint32_t kZhiyuFccStockMaxUA         = 10000000u; // Sanity ceiling for TB378FC (never exceed 10 A)
constexpr uint32_t kZhiyuFccHoldUA             = 0u;
constexpr uint32_t kZhiyuEmergencySocCenti     = 1000u;    // 10.00% hard floor: always allow charging
constexpr uint32_t kZhiyuDefaultHysteresisCenti = 400u;    // 4.00% band (e.g., 76-80%)
constexpr int32_t  kZhiyuOverTempHoldCentiC    = 4500;     // 45.00 C host-side secondary thermal hold
constexpr int32_t  kZhiyuOverTempResumeCentiC  = 4200;     // 42.00 C release hysteresis
constexpr uint64_t kZhiyuWriteCooldownMs       = 10000u;
constexpr uint32_t kZhiyuChargeWriteTag        = 0x5a48434cu; // "ZHCL"

enum class ZhiyuChargeMode : uint8_t {
    Stock      = 0, // Stock charging (or custom AppleSMC CHLS / zhiyu-charge-limit 55..99%)
    Bypass     = 1, // Hold battery net current ~0 mA while on external power (> 10% SOC)
    Limit80    = 2, // 76-80% hysteresis band
    Window4060 = 3, // 40-60% plugged storage band
};

inline bool validZhiyuChargeMode(uint64_t raw) {
    return raw <= uint64_t(ZhiyuChargeMode::Window4060);
}

inline const char *zhiyuChargeModeName(ZhiyuChargeMode mode) {
    switch (mode) {
    case ZhiyuChargeMode::Stock:      return "stock";
    case ZhiyuChargeMode::Bypass:     return "bypass";
    case ZhiyuChargeMode::Limit80:    return "limit80";
    case ZhiyuChargeMode::Window4060: return "window4060";
    default:                          return "stock";
    }
}

struct ZhiyuChargeInput {
    bool enabled         = false;
    bool ready           = false;
    bool stopping        = false;
    bool telemetryValid  = false;
    bool online          = false;
    uint32_t socCenti    = 0;     // 0..10000
    int32_t tempCentiC   = 2500;  // hundredths of a degree C
    ZhiyuChargeMode mode = ZhiyuChargeMode::Stock;
    unsigned smcLimit    = 0;     // 0, 55..100
};

struct ZhiyuChargeWrite {
    bool valid        = false;
    uint32_t opcode   = 0;
    uint32_t property = 0;
    uint32_t value    = 0;
    uint32_t tag      = kZhiyuChargeWriteTag;
};

struct ZhiyuChargeLimit {
    bool held               = false;
    bool modeHeld           = false;
    bool thermalHeld        = false;
    bool dirty              = false;
    bool restorePending     = false;
    bool inFlight           = false;
    bool stockFccLatched    = false;
    uint32_t stockFccUA     = kZhiyuFccStockDefaultUA;
    uint32_t pendingValue   = kZhiyuFccStockDefaultUA;
    uint32_t appliedFccUA   = kZhiyuFccStockDefaultUA;
    uint32_t targetFccUA    = kZhiyuFccStockDefaultUA;
    uint32_t effectiveLimitPct = 0;
    uint64_t backoffUntilMs = 0;
    uint32_t writesSent     = 0;
    uint32_t writesOk       = 0;
    uint32_t writesFailed   = 0;
    int32_t  lastResult     = 0;
    ZhiyuChargeMode lastMode = ZhiyuChargeMode::Stock;

    void latchStockFccIfClean(uint32_t observedFccUA) {
        // Only raise stockFccUA if firmware reports an even higher ceiling (up to 10A);
        // never let 100%-SOC trickle current (e.g. 2.0A) lower the 9.4A fast-charge restore ceiling.
        if (dirty || inFlight) return;
        if (observedFccUA > stockFccUA && observedFccUA <= kZhiyuFccStockMaxUA) {
            stockFccUA = observedFccUA;
            appliedFccUA = observedFccUA;
            targetFccUA = observedFccUA;
            stockFccLatched = true;
        }
    }

    bool isHeld() const { return held && dirty && appliedFccUA == kZhiyuFccHoldUA; }
    bool needsRestore() const {
        return dirty || restorePending || (inFlight && pendingValue == kZhiyuFccHoldUA);
    }

    void onTransportReset() {
        if (inFlight && pendingValue == kZhiyuFccHoldUA) dirty = true;
        inFlight = false;
        backoffUntilMs = 0;
        if (dirty) restorePending = true;
        held = false;
        modeHeld = false;
        thermalHeld = false;
    }

    static ZhiyuChargeMode modeAfterTransportReset(ZhiyuChargeMode current) {
        return current == ZhiyuChargeMode::Bypass ? ZhiyuChargeMode::Stock : current;
    }

    bool evaluateThermalHold(const ZhiyuChargeInput &in) const {
        if (!in.enabled || in.stopping || restorePending) return false;
        if (!in.telemetryValid || !in.online || in.socCenti > 10000u || in.socCenti <= kZhiyuEmergencySocCenti)
            return false;
        if (in.tempCentiC >= kZhiyuOverTempHoldCentiC) return true;
        if (in.tempCentiC <= kZhiyuOverTempResumeCentiC) return false;
        return thermalHeld;
    }

    bool evaluateModeHold(const ZhiyuChargeInput &in, uint32_t &outLimitPct) const {
        outLimitPct = 0;
        if (!in.enabled || in.stopping || restorePending) return false;
        if (!in.telemetryValid || in.socCenti > 10000u) return false;
        if (in.socCenti <= kZhiyuEmergencySocCenti) return false;

        bool modeHold = false;
        switch (in.mode) {
        case ZhiyuChargeMode::Bypass:
            outLimitPct = 0;
            modeHold = in.online;
            break;
        case ZhiyuChargeMode::Limit80:
            outLimitPct = 80u;
            if (!in.online) modeHold = false;
            else if (in.socCenti >= 8000u) modeHold = true;
            else if (in.socCenti <= 7600u) modeHold = false;
            else modeHold = modeHeld;
            break;
        case ZhiyuChargeMode::Window4060:
            outLimitPct = 60u;
            if (!in.online) modeHold = false;
            else if (in.socCenti >= 6000u) modeHold = true;
            else if (in.socCenti <= 4000u) modeHold = false;
            else modeHold = modeHeld;
            break;
        case ZhiyuChargeMode::Stock:
        default:
            if (in.smcLimit >= ChargeModel::kLimitMin && in.smcLimit < ChargeModel::kLimitMax) {
                outLimitPct = in.smcLimit;
                if (!in.online) modeHold = false;
                else {
                    const uint32_t hi = in.smcLimit * 100u;
                    const uint32_t lo = hi > kZhiyuDefaultHysteresisCenti ? hi - kZhiyuDefaultHysteresisCenti : 0u;
                    if (in.socCenti >= hi) modeHold = true;
                    else if (in.socCenti <= lo) modeHold = false;
                    else modeHold = modeHeld;
                }
            }
            break;
        }
        return modeHold;
    }

    ZhiyuChargeWrite decide(const ZhiyuChargeInput &in, uint64_t nowMs) {
        ZhiyuChargeWrite w = {};
        if (in.mode != lastMode) {
            backoffUntilMs = 0;
            lastMode = in.mode;
        }
        if (!in.enabled || !in.ready || in.stopping) {
            if (in.enabled && in.ready && in.stopping && !inFlight && (dirty || restorePending)) {
                return emitWrite(stockFccUA);
            }
            if (!in.enabled) {
                held = false;
                modeHeld = false;
                thermalHeld = false;
                targetFccUA = stockFccUA;
                effectiveLimitPct = 0;
            }
            return w;
        }
        if (inFlight) return w;

        if (restorePending) {
            if (nowMs < backoffUntilMs) return w;
            targetFccUA = stockFccUA;
            held = false;
            modeHeld = false;
            thermalHeld = false;
            return emitWrite(stockFccUA);
        }

        uint32_t limPct = 0;
        const bool wantMode = evaluateModeHold(in, limPct);
        const bool wantThermal = evaluateThermalHold(in);
        const bool wantHold = wantMode || wantThermal;
        effectiveLimitPct = limPct;
        modeHeld = wantMode;
        thermalHeld = wantThermal;
        held = wantHold;
        targetFccUA = wantHold ? kZhiyuFccHoldUA : stockFccUA;

        if (wantHold) {
            if (dirty && appliedFccUA == kZhiyuFccHoldUA) return w;
            if (nowMs < backoffUntilMs) return w;
            return emitWrite(kZhiyuFccHoldUA);
        } else {
            if (dirty) {
                if (nowMs < backoffUntilMs) return w;
                return emitWrite(stockFccUA);
            }
            // Zero automatic writes in Stock when never dirtied.
            return w;
        }
    }

    void onSendFailed(uint64_t nowMs) {
        if (!inFlight) return;
        inFlight = false;
        ++writesFailed;
        lastResult = -1;
        backoffUntilMs = nowMs + kZhiyuWriteCooldownMs;
    }

    void onAck(int32_t result, uint64_t nowMs) {
        if (!inFlight) return;
        inFlight = false;
        lastResult = result;
        if (result == 0) {
            ++writesOk;
            appliedFccUA = pendingValue;
            if (pendingValue == kZhiyuFccHoldUA) {
                dirty = true;
            } else {
                dirty = false;
                restorePending = false;
            }
            backoffUntilMs = 0;
        } else {
            ++writesFailed;
            if (pendingValue == kZhiyuFccHoldUA) dirty = true;
            backoffUntilMs = nowMs + kZhiyuWriteCooldownMs;
        }
    }

private:
    ZhiyuChargeWrite emitWrite(uint32_t fccUA) {
        ZhiyuChargeWrite w = {};
        const uint32_t safeVal = (fccUA == kZhiyuFccHoldUA) ? kZhiyuFccHoldUA : stockFccUA;
        w.valid = true;
        w.opcode = PBM_OP_BATTERY_SET;
        w.property = PbmPropChargeControlLimit;
        w.value = safeVal;
        w.tag = kZhiyuChargeWriteTag;
        inFlight = true;
        pendingValue = safeVal;
        if (safeVal == kZhiyuFccHoldUA) dirty = true;
        ++writesSent;
        return w;
    }
};

} // namespace zhiyupower
