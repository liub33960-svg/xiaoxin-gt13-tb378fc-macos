// SPDX-License-Identifier: BSD-2-Clause-Patent
// Ported from chenyuhao0628/legion-y700-gen4-macos PR #115 (DoubleTap.h).
#pragma once
#include <stdint.h>

struct DarkDoubleTap {
    // Asleep is the previous phase. A dark resume still needs the firmware check and IRQ rearm.
    static constexpr bool parkBus(bool sleeping, bool dark, bool enabled, bool irqLive) {
        return sleeping || (dark && !(enabled && irqLive));
    }

    enum Phase { idle, down, gap, second, blocked };
    Phase phase = idle;
    uint64_t start = 0, lifted = 0, armed = 0;
    int x = 0, y = 0;
    unsigned finger = 0;

    void reset(uint64_t now) {
        phase = idle;
        armed = now + 450; // Ignore contact while the panel switches off.
    }
    bool near(int a, int b, int radius) const {
        int64_t dx = a - x, dy = b - y;
        return dx * dx + dy * dy <= radius * radius;
    }
    bool feed(uint64_t now, unsigned count, unsigned id, int a, int b) {
        if (count > 1 || (count && now < armed)) phase = blocked;
        if (!count) {
            if (phase == gap) return false; // duplicate release
            bool valid = (phase == down || phase == second) &&
                         now - start >= 20 && now - start <= 190;
            bool wake = valid && phase == second;
            phase = valid && !wake ? gap : idle;
            lifted = now;
            if (wake) armed = now + 1000;
            return wake;
        }
        if (phase == blocked) return false;
        if (phase == down || phase == second) {
            if (id != finger || now - start > 190 || !near(a, b, 64)) phase = blocked;
            return false;
        }
        if (phase == gap && now - lifted < 40) {
            phase = blocked;
            return false;
        }
        phase = phase == gap && now - lifted <= 320 && near(a, b, 150) ? second : down;
        start = now;
        finger = id;
        x = a;
        y = b;
        return false;
    }

    // Same 10-slot Novatek SPI touch layout as ZhiyuTouchHID::report, after checksum validation.
    bool frame(uint64_t now, const uint8_t *buf, bool wide, int width, int height) {
        unsigned active = 0;
        int a = 0, b = 0;
        for (unsigned i = 0; i < 10; ++i) {
            const uint8_t *p = buf + 6 * i;
            unsigned id = p[0] >> 3, status = p[0] & 7;
            if (status != 1 && status != 2) continue;
            a = wide ? ((p[1] << 8) | p[2]) / 10 : (p[1] << 4) | (p[3] >> 4);
            b = wide ? ((p[3] << 8) | p[4]) / 10 : (p[2] << 4) | (p[3] & 15);
            if (!id || id > 10 || active || a >= width || b >= height) {
                phase = blocked;
                return false;
            }
            active = id;
        }
        return feed(now, active != 0, active, a, b);
    }
};
