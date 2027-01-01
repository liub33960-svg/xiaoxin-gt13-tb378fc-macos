// SPDX-License-Identifier: GPL-2.0-only
// Hardware reference: yzddmr6/linux-sm8750 at 658c139dd9f3f51acd019545febb65f7a7956be2,
// drivers/media/i2c/sc1300cs.c and sc820cs.c. Register tables retain their provenance.
// Gain encoding reference: Copyright (C) 2015, 2018 MediaTek Inc.
// Origin: https://github.com/oppo-source/android_kernel_oppo_mt6835
// commit 9c93b939b3198a82775bbe3fb74f6e647b533825 (GPL-2.0).
#pragma once
#include "SmartSensTables.h"
#include "Gc08a8Regs.h"
#include "Ov13b10Regs.h"
#include <stddef.h>
namespace erhaicamera {
enum class Sensor { rear, front };
enum class Rail { dovdd, rearDvdd, frontDvdd, avdd, vaf, phyRear, phyFront, phyPll };
constexpr bool shared(Rail r) { return r == Rail::phyRear || r == Rail::phyFront || r == Rail::phyPll; }
// The adapter resolves these board properties from its device-tree node.
struct BoardSensor {
    unsigned address, mclk, mclkHz, phy, linkHz, lanes;
    unsigned sda, scl, reset, resetPpid;
};
struct Mode { unsigned width, height, hts, vts, pixelRate; };
constexpr Mode mode(Sensor s, bool) {
    return s == Sensor::rear ? Mode{zhiyuov13b10::kWidth, zhiyuov13b10::kHeight, zhiyuov13b10::kHts, zhiyuov13b10::kVts30, 480000000}
                            : Mode{eldengc08a8::kWidth, eldengc08a8::kHeight, 1826, 2548, 264000000};
}
constexpr unsigned chipId(Sensor s) { return s == Sensor::rear ? zhiyuov13b10::kExpectedChipId : 0x08a8u; }
constexpr unsigned phyTimerRcg(unsigned phy) { return 0x10004 + 0x20 * phy; }
constexpr unsigned phyTimerBranch(unsigned phy) { return phyTimerRcg(phy) + 0x18; }
constexpr unsigned phyBranch(unsigned phy) { return phyTimerRcg(phy) + 0x1c; }
// One owner serializes both sensors, including shared sensor supplies. The Ops
// adapter must hold the service's sequence lock for this object's entire life.
// A failed vote is considered acquired: cleanup still withdraws our own vote.
template<class Ops> class SmartSens {
    Ops &io;
    const BoardSensor &board;
    Sensor sensor;
    unsigned rails = 0;
    bool clock = false, resetOwned = false, powered = false, streaming = false, configured = false;
    Rail rail(unsigned n) const {
        return n == 0 ? Rail::dovdd : n == 1 ? (sensor == Sensor::rear ? Rail::rearDvdd : Rail::frontDvdd) : Rail::avdd;
    }
    template<size_t N> bool table(const Register (&entries)[N]) {
        for (const auto &r : entries) if (!io.write(board.address, r.address, 1, r.value)) return false;
        return true;
    }
public:
    SmartSens(Ops &ops, const BoardSensor &b, Sensor s): io(ops), board(b), sensor(s) {}
    bool vote(Rail r, bool on) { return shared(r) && !on ? true : io.vote(r, on); }
    // Supplies and clock, reset held; identify() once the bus is up.
    bool powerOn() {
        if (powered || rails || clock || resetOwned) return false;
        if (!vote(sensor == Sensor::rear ? Rail::phyRear : Rail::phyFront, true) || !vote(Rail::phyPll, true)) return false;
        resetOwned = true;
        if (!io.reset(board, false)) { powerOff(); return false; }
        for (unsigned i = 0; i != 3; ++i) {
            ++rails;
            if (!vote(rail(i), true)) { powerOff(); return false; }
            io.delay(1500);
        }
        clock = true;
        if (!io.mclk(board.mclk, board.mclkHz, true)) { powerOff(); return false; }
        io.delay(1500);
        return true;
    }
    bool identify() {
        if (!clock || powered) return false;
        if (!io.reset(board, true)) { powerOff(); return false; }
        io.delay(12000);
        uint32_t id = 0;
        const unsigned reg = sensor == Sensor::rear ? zhiyuov13b10::kRegChipIdHi : 0x03f0u;
        bool ok = io.read(board.address, reg, 2, id);
        if (!ok || id != chipId(sensor)) {
            io.delay(5000);
            ok = io.read(board.address, reg, 2, id);
        }
        if (!ok || id != chipId(sensor)) { powerOff(); return false; }
        powered = true;
        return true;
    }
    bool controls(unsigned exposure, unsigned gain) {
        if (!powered) return false;
        if (sensor == Sensor::front) {
            if (exposure < 4u) exposure = 4u;
            if (exposure > 2532u) exposure = 2532u;
            if (gain < 1024u) gain = 1024u;
            if (gain > 16384u) gain = 16384u;
            return io.write(board.address, eldengc08a8::kRegGroupHold, 1, 0x01u) &&
                   io.write(board.address, eldengc08a8::kRegExposureHi, 1, (exposure >> 8) & 0xffu) &&
                   io.write(board.address, eldengc08a8::kRegExposureLo, 1, exposure & 0xffu) &&
                   io.write(board.address, eldengc08a8::kRegGainHi, 1, (gain >> 8) & 0xffu) &&
                   io.write(board.address, eldengc08a8::kRegGainLo, 1, gain & 0xffu) &&
                   io.write(board.address, eldengc08a8::kRegGroupHold, 1, 0x00u);
        }
        // Rear OV13B10: 24-bit exposure at 0x3500, 16-bit analog gain (ana << 1) at 0x3508 (ana in 0x80..0x7c0).
        if (exposure < 4u) exposure = 4u;
        if (exposure > zhiyuov13b10::kVts30 - 8u) exposure = zhiyuov13b10::kVts30 - 8u;
        if (gain < 1024u) gain = 1024u;
        if (gain > 15872u) gain = 15872u;
        unsigned ana = gain >> 3;  // 1024 -> 0x80 (1x), 15872 -> 0x7c0 (15.5x)
        if (ana < 0x80u) ana = 0x80u;
        if (ana > 0x7c0u) ana = 0x7c0u;
        return io.write(board.address, 0x3500u, 3, exposure) &&
               io.write(board.address, 0x3508u, 2, ana << 1);
    }
    bool configure(bool = true) {
        if (!powered || streaming) return false;
        configured = false;
        if (sensor == Sensor::front) {
            for (const auto &r : eldengc08a8::kGc08a8InitRegs)
                if (!io.write(board.address, r.reg, 1, r.val)) return false;
            for (const auto &r : eldengc08a8::kGc08a8Mode3264x2448Regs)
                if (!io.write(board.address, r.reg, 1, r.val)) return false;
            configured = controls(eldengc08a8::kDefaultExposure, eldengc08a8::kDefaultGain);
            return configured;
        }
        // Rear OV13B10 2104x1560 30fps 4-lane 560 MHz (19.2 MHz MCLK)
        if (!io.write(board.address, 0x0103u, 1, 0x01u)) return false;
        io.delay(5000);
        for (const auto &r : zhiyuov13b10::kOv13b10BaseRegs)
            if (!io.write(board.address, r.reg, 1, r.val)) return false;
        for (const auto &r : zhiyuov13b10::kOv13b10Mode2104x1560Regs)
            if (!io.write(board.address, r.reg, 1, r.val)) return false;
        configured = io.write(board.address, 0x380eu, 2, zhiyuov13b10::kVts30) &&
                     controls(zhiyuov13b10::kDefaultExposure, zhiyuov13b10::kDefaultGain);
        return configured;
    }
    bool start() {
        if (!powered || !configured || streaming) return false;
        streaming = true;
        return io.write(board.address, 0x0100, 1, 1);
    }
    bool stop() {
        if (!streaming) return true;
        if (!io.write(board.address, 0x0100, 1, 0)) return false;
        streaming = false;
        return true;
    }
    void resetAsserted() { streaming = configured = false; }
    bool powerOff() {
        bool ok = true;
        if (streaming) { ok = io.write(board.address, 0x0100, 1, 0); streaming = false; }
        if (clock) { ok = io.mclk(board.mclk, board.mclkHz, false) && ok; clock = false; io.delay(5500); }
        if (resetOwned) { ok = io.reset(board, false) && ok; resetOwned = false; io.delay(1500); }
        while (rails) { ok = vote(rail(--rails), false) && ok; io.delay(1500); }
        powered = configured = false;
        return ok;
    }
};
}
