// SPDX-License-Identifier: BSD-2-Clause-Patent
// Clean-room SM8750 QUPv3_1 SE4 (spi@a90000) hardware SPI FIFO & SE-DMA helper for ErhaiTouch.
// Register/clock facts from Linux mainline drivers/clk/qcom/gcc-sm8750.c,
// drivers/spi/spi-geni-qcom.c, drivers/soc/qcom/qcom-geni-se.c, sm8750.dtsi,
// and UniXNU/QcomGeniSpi (BSD-2-Clause-Patent).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

namespace erhaitouch::genispi {

// SM8750 QUPv3_1 (geniqup@ac0000) SE4 (spi@a90000) and GCC (clock-controller@100000)
constexpr uint64_t kGccBase = 0x00100000ULL, kGccBytes = 0x60000ULL;
constexpr uint64_t kQup1Base = 0x00ac0000ULL, kQup1Bytes = 0x2000ULL;
constexpr uint64_t kSe4Base = 0x00a90000ULL, kSe4Bytes = 0x4000ULL;

constexpr uint32_t kQupHwVer = 0x0004u;
constexpr uint32_t kGccGpll0Status = 0x0000u;     // bit 31 = PLL locked/active
constexpr uint32_t kGccQup1Vote = 0x52008u;       // GCC_APCS_CLOCK_BRANCH_ENA_VOTE_1
constexpr uint32_t kVoteCore2x = 1u << 18;
constexpr uint32_t kVoteCore   = 1u << 19;
constexpr uint32_t kVoteMAhb   = 1u << 20;
constexpr uint32_t kVoteSAhb   = 1u << 21;
constexpr uint32_t kVoteS4     = 1u << 26;
constexpr uint32_t kVoteAll    = kVoteCore2x | kVoteCore | kVoteMAhb | kVoteSAhb | kVoteS4;

struct GccBranch {
    const char *name;
    uint32_t cbcr;
    uint32_t vote;
    bool hwcg;
};
constexpr GccBranch kBranches[] = {
    {"m-ahb",  0x23140u, kVoteMAhb,   true},
    {"s-ahb",  0x23144u, kVoteSAhb,   true},
    {"core",   0x23148u, kVoteCore,   false},
    {"core2x", 0x2315cu, kVoteCore2x, false},
    {"s4",     0x183ccu, kVoteS4,     false},
};
constexpr uint32_t kCbcrClkOff = 1u << 31, kCbcrHwCtl = 1u << 1;

// gcc_qupv3_wrap1_s4_clk_src RCG
constexpr uint32_t kRcgS4 = 0x183dcu;
constexpr uint32_t kRcgCmd = 0x00u, kRcgCfg = 0x04u, kRcgM = 0x08u, kRcgN = 0x0cu, kRcgD = 0x10u;
constexpr uint32_t kRcgDfsCmd = 0x14u, kRcgDfsPerf = 0x1cu, kRcgDfsM = 0x5cu, kRcgDfsN = 0x9cu;
constexpr uint32_t kRcgCmdUpdate = 1u << 0;
constexpr uint32_t kRcgCmdRootEn = 1u << 1;
constexpr uint32_t kRcgCmdRootOff = 1u << 31;
constexpr uint32_t kRcgCfgRateMask = (7u << 8) | (3u << 12) | 0x1fu;
constexpr uint32_t kRcgDfsLevels = 8u;
constexpr uint32_t kTcxoHz = 19200000u;
constexpr uint32_t kDmaTargetSpiHz = 9600000u;  // 19.2 MHz TCXO / 2 = 9.6 MHz SPI
constexpr uint32_t kDmaMaxOptSpiHz = 20000000u; // Hard ceiling for opt-in DFS clock A/B
constexpr uint32_t kDmaFwChunkBytes = 15360u;   // 15 KiB NT36536 SRAM burst (15360+1 <= 16 KiB DMA buf)

// GENI SE common + SPI-specific register offsets
constexpr uint32_t kForceDefault = 0x020u, kOutputCtrl = 0x024u, kCgcCtrl = 0x028u;
constexpr uint32_t kGeniStatus = 0x040u, kSerMClkCfg = 0x048u, kIfDisable = 0x064u;
constexpr uint32_t kFwRevision = 0x068u, kClkSel = 0x07cu;
constexpr uint32_t kSpiCpha = 0x224u, kSpiLoopback = 0x22cu, kSpiCpol = 0x230u;
constexpr uint32_t kSpiDemuxOutInv = 0x24cu, kSpiDemuxSel = 0x250u;
constexpr uint32_t kByteGran = 0x254u, kDmaModeEn = 0x258u, kSpiTransCfg = 0x25cu;
constexpr uint32_t kTxPack0 = 0x260u, kTxPack1 = 0x264u, kSpiWordLen = 0x268u;
constexpr uint32_t kSpiTxTransLen = 0x26cu, kSpiRxTransLen = 0x270u;
constexpr uint32_t kSpiPrePostDly = 0x274u, kSpiDelayCnt = 0x278u;
constexpr uint32_t kRxPack0 = 0x284u, kRxPack1 = 0x288u;
constexpr uint32_t kMCmd0 = 0x600u, kMCmdCtrl = 0x604u;
constexpr uint32_t kMIrqStatus = 0x610u, kMIrqEn = 0x614u, kMIrqClear = 0x618u;
constexpr uint32_t kSIrqEn = 0x644u, kSIrqClear = 0x648u;
constexpr uint32_t kTxFifo = 0x700u, kRxFifo = 0x780u;
constexpr uint32_t kTxFifoStatus = 0x800u, kRxFifoStatus = 0x804u;
constexpr uint32_t kTxWatermark = 0x80cu, kRxWatermark = 0x810u, kRxRfrWatermark = 0x814u;
constexpr uint32_t kDmaTxPtrL = 0xc30u, kDmaTxPtrH = 0xc34u, kDmaTxAttr = 0xc38u, kDmaTxLen = 0xc3cu;
constexpr uint32_t kDmaTxIrqStat = 0xc40u, kDmaTxIrqClr = 0xc44u, kDmaTxIrqEn = 0xc48u;
constexpr uint32_t kDmaTxIrqEnSet = 0xc4cu, kDmaTxIrqEnClr = 0xc50u, kDmaTxLenIn = 0xc54u, kDmaTxFsmRst = 0xc58u;
constexpr uint32_t kDmaRxPtrL = 0xd30u, kDmaRxPtrH = 0xd34u, kDmaRxAttr = 0xd38u, kDmaRxLen = 0xd3cu;
constexpr uint32_t kDmaRxIrqStat = 0xd40u, kDmaRxIrqClr = 0xd44u, kDmaRxIrqEn = 0xd48u;
constexpr uint32_t kDmaRxIrqEnSet = 0xd4cu, kDmaRxIrqEnClr = 0xd50u, kDmaRxLenIn = 0xd54u, kDmaRxFsmRst = 0xd58u;
constexpr uint32_t kGsiEventEn = 0xe18u, kSeIrqEn = 0xe1cu;
constexpr uint32_t kHwParam0 = 0xe24u, kHwParam1 = 0xe28u, kDmaGeneralCfg = 0xe30u, kDmaDebug = 0xe40u;

constexpr uint32_t kProtoSpi = 1u;
constexpr uint32_t kFifoIfDisable = 1u << 0;
constexpr uint32_t kDmaModeEnable = 1u << 0;
constexpr uint32_t kMCmdActive = 1u << 0;
constexpr uint32_t kCmdAbort = 1u << 1, kCmdCancel = 1u << 2;
constexpr uint32_t kMCmdDone = 1u << 0, kMCmdCancel = 1u << 4, kMCmdAbort = 1u << 5;
constexpr uint32_t kMCmdErrors = (1u << 1) | (1u << 2) | (1u << 3) | (1u << 24) | (1u << 25) | (1u << 28) | (1u << 29);
constexpr uint32_t kMCommonIrqs = 0x7eu | (1u << 22) | (1u << 23) | (1u << 24) | (1u << 25) | (1u << 28) | (1u << 29);
constexpr uint32_t kMFifoIrqs = kMCmdDone | (1u << 26) | (1u << 27) | (1u << 30);
constexpr uint32_t kDefaultCgc = 0x7fu, kDefaultOutputCtrl = 0x7fu, kDmaCgcOn = 0xfu;
constexpr uint32_t kSeIrqDmaRx = 1u << 0, kSeIrqDmaTx = 1u << 1, kSeIrqM = 1u << 2, kSeIrqS = 1u << 3;
constexpr uint32_t kSeIrqAll = kSeIrqDmaRx | kSeIrqDmaTx | kSeIrqM | kSeIrqS;
constexpr uint32_t kDmaDone = 1u << 0, kDmaEot = 1u << 1, kDmaAhbErr = 1u << 2, kDmaResetDone = 1u << 3;
constexpr uint32_t kDmaTxAttrEotBuf = 1u << 0;
constexpr uint32_t kDmaDebugTxActive = 1u << 0, kDmaDebugRxActive = 1u << 1;
constexpr uint32_t kSerClkEnable = 1u << 0, kClkDivShift = 4u, kClkDivMax = 0xfffu;
constexpr uint32_t kTxWordsMask = 0x0fffffffu, kRxWordsMask = 0x01ffffffu;
constexpr uint32_t kOpcodeShift = 27u;
constexpr uint32_t kMParamFragmentation = 1u << 2;
constexpr uint32_t kSpiCmdTxOnly = 1u, kSpiCmdRxOnly = 2u, kSpiCmdTxRx = 7u;
// Full-duplex opcode in Linux spi-geni-qcom.c & UniXNU/QcomGeniSpi: SPI_TX_ONLY | SPI_RX_ONLY = 3.
constexpr uint32_t kSpiCmdDmaTxRx = kSpiCmdTxOnly | kSpiCmdRxOnly;

// 8-bit MSB-first, 4 bytes per 32-bit FIFO word (geni_se_config_packing(8, 4, true))
constexpr uint32_t kSpiPackCfg0 = 0x0007f8feu;
constexpr uint32_t kSpiPackCfg1 = 0x000ffefeu;
constexpr uint32_t kSpiByteGran = 0u;
constexpr uint32_t kSpiWordLen8 = 4u;  // bpw(8) - MIN_WORD_LEN(4)

struct ClockChoice {
    bool ok = false;
    bool dfs = false;
    uint32_t level = 0;
    uint32_t sourceHz = 0;
    uint32_t divider = 1;
    uint32_t actualHz = 0;
    uint32_t serClkCfg = 0;
};

inline uint32_t decodeParentMap0Hz(uint32_t src) {
    switch (src & 7u) {
        case 0: return 19200000u;   // BI_TCXO
        case 1: return 600000000u;  // GPLL0_OUT_MAIN
        case 6: return 300000000u;  // GPLL0_OUT_EVEN
        default: return 0u;
    }
}

inline uint32_t decodeDfsLevelHz(uint32_t cfg, uint32_t mReg, uint32_t nReg) {
    const uint32_t parentHz = decodeParentMap0Hz((cfg >> 8) & 7u);
    if (!parentHz) return 0u;
    const uint32_t hdiv = cfg & 0x1fu;
    const uint32_t mode = (cfg >> 12) & 3u;
    uint64_t rate = (uint64_t(parentHz) * 2ULL) / uint64_t(hdiv + 1u);
    if (mode != 0u) {
        const uint32_t m = mReg & 0xffffu;
        const uint32_t nMinusM = (~nReg) & 0xffffu;
        const uint32_t n = m + nMinusM;
        if (!m || !n) return 0u;
        rate = (rate * uint64_t(m)) / uint64_t(n);
    }
    return uint32_t(rate);
}

inline uint32_t decodeFifoDepth(uint32_t hwParam0, uint32_t qupVer) {
    const uint32_t maj = qupVer >> 28;
    const uint32_t min = (qupVer >> 16) & 0xfffu;
    const bool wide = (maj == 3u && min >= 10u) || maj > 3u;
    return (hwParam0 >> 16) & (wide ? 0xffu : 0x3fu);
}

inline uint32_t decodeFifoWidth(uint32_t hwParam0) {
    return (hwParam0 >> 24) & 0x3fu;
}

inline uint32_t decodeProto(uint32_t fwRev) {
    return (fwRev >> 8) & 0xffu;
}

inline ClockChoice chooseSpiClock(uint32_t targetHz, const uint32_t *levels, unsigned count, bool isDfs) {
    ClockChoice best{};
    if (!targetHz || !levels || !count) return best;
    uint32_t bestDelta = 0xffffffffu;
    for (unsigned i = 0; i < count; ++i) {
        const uint32_t src = levels[i];
        if (!src) continue;
        uint32_t div = (src + targetHz - 1u) / targetHz;
        if (div < 1u) div = 1u;
        if (div > kClkDivMax) div = kClkDivMax;
        const uint32_t actual = src / div;
        if (!actual || actual > targetHz) continue;
        const uint32_t delta = targetHz - actual;
        if (!best.ok || delta < bestDelta || (delta == bestDelta && src < best.sourceHz)) {
            best.ok = true;
            best.dfs = isDfs;
            best.level = i;
            best.sourceHz = src;
            best.divider = div;
            best.actualHz = actual;
            best.serClkCfg = (div << kClkDivShift) | kSerClkEnable;
            bestDelta = delta;
        }
    }
    return best;
}

// Pure-logic polling FIFO transfer engine (testable on host with fake MMIO!).
// Streams optional 1- or 2-byte prefix + payload without heap or large stack buffers.
template <typename Rd, typename Wr, typename NowUs, typename DelayUs>
inline bool fifoTransfer(Rd &&rd, Wr &&wr, NowUs &&nowUs, DelayUs &&delayUs,
                         uint32_t txFifoDepth,
                         const uint8_t *txPrefix, unsigned txPrefixLen,
                         const uint8_t *txData, unsigned txDataLen,
                         uint8_t *rxOut, unsigned rxSkip, unsigned rxWant,
                         uint32_t timeoutUs = 25000u) {
    const unsigned txTotal = txPrefixLen + txDataLen;
    const unsigned rxTotal = rxWant ? (rxSkip + rxWant) : 0u;
    if (!txTotal && !rxTotal) return true;
    const bool doTx = txTotal > 0u;
    const bool doRx = rxTotal > 0u;
    const unsigned xferLen = (txTotal > rxTotal) ? txTotal : rxTotal;
    if (xferLen > 0xffffffu || txFifoDepth < 4u) return false;

    const uint64_t tStart = nowUs();
    while (rd(kGeniStatus) & kMCmdActive) {
        if (nowUs() - tStart > 5000u) return false;
        delayUs(1u);
    }

    wr(kTxWatermark, 0u);
    wr(kMIrqClear, 0xffffffffu);

    uint32_t opcode = 0u;
    if (doTx && doRx) {
        opcode = kSpiCmdTxRx;
        wr(kSpiTxTransLen, xferLen);
        wr(kSpiRxTransLen, xferLen);
    } else if (doTx) {
        opcode = kSpiCmdTxOnly;
        wr(kSpiTxTransLen, xferLen);
    } else {
        opcode = kSpiCmdRxOnly;
        wr(kSpiRxTransLen, xferLen);
    }

    wr(kMCmd0, opcode << kOpcodeShift);

    unsigned txSent = 0u;
    unsigned rxGot = 0u;
    const unsigned txGoal = doTx ? xferLen : 0u;
    const unsigned rxGoal = doRx ? xferLen : 0u;

    auto nextTxByte = [&](unsigned idx) -> uint8_t {
        if (idx < txPrefixLen) return txPrefix[idx];
        const unsigned di = idx - txPrefixLen;
        if (txData && di < txDataLen) return txData[di];
        return 0u;
    };

    auto pushTx = [&]() {
        if (txSent >= txGoal) return;
        uint32_t used = rd(kTxFifoStatus) & kTxWordsMask;
        while (txSent < txGoal && used < txFifoDepth) {
            uint32_t w = 0u;
            const unsigned n = (txGoal - txSent >= 4u) ? 4u : (txGoal - txSent);
            for (unsigned b = 0; b < n; ++b) {
                w |= uint32_t(nextTxByte(txSent + b)) << (8u * b);
            }
            wr(kTxFifo, w);
            txSent += n;
            ++used;
        }
    };

    auto drainRx = [&]() {
        if (rxGot >= rxGoal) return;
        uint32_t words = rd(kRxFifoStatus) & kRxWordsMask;
        while (words > 0u && rxGot < rxGoal) {
            const uint32_t w = rd(kRxFifo);
            const unsigned n = (rxGoal - rxGot >= 4u) ? 4u : (rxGoal - rxGot);
            for (unsigned b = 0; b < n; ++b) {
                const unsigned idx = rxGot + b;
                if (idx >= rxSkip && idx - rxSkip < rxWant) {
                    rxOut[idx - rxSkip] = uint8_t(w >> (8u * b));
                }
            }
            rxGot += n;
            --words;
        }
    };

    bool cmdDone = false;
    while (true) {
        pushTx();
        drainRx();
        const uint32_t irq = rd(kMIrqStatus);
        if (irq & kMCmdDone) {
            cmdDone = true;
            wr(kMIrqClear, irq);
            drainRx();
            if (txSent >= txGoal && rxGot >= rxGoal) return true;
            // Final small settle if last RX word is still committing to FIFO status
            for (unsigned r = 0; r < 16u && rxGot < rxGoal; ++r) {
                delayUs(1u);
                drainRx();
            }
            return txSent >= txGoal && rxGot >= rxGoal;
        }
        if (irq & (kMCmdCancel | kMCmdAbort)) {
            wr(kMIrqClear, irq);
            return false;
        }
        if (nowUs() - tStart > timeoutUs) {
            // Cancel/abort stuck command cleanly
            wr(kMCmdCtrl, kCmdCancel);
            delayUs(10u);
            if (rd(kGeniStatus) & kMCmdActive) {
                wr(kMCmdCtrl, kCmdAbort);
                delayUs(10u);
            }
            wr(kMIrqClear, 0xffffffffu);
            return false;
        }
        if (txSent >= txGoal && rxGot >= rxGoal && !cmdDone) {
            delayUs(1u);
        }
    }
}

// Prefer BI_TCXO (19.2 MHz / 2 = 9.6 MHz) for SE-DMA SPI so we never depend on shared GPLL0 or SM8550 DFS writes.
inline ClockChoice chooseDmaSpiClock(uint32_t maxSpiHz, const uint32_t *levels, unsigned count, bool isDfs) {
    if (!maxSpiHz || !levels || !count) return ClockChoice{};
    for (unsigned i = 0; i < count; ++i) {
        if (levels[i] == kTcxoHz) {
            uint32_t div = (kTcxoHz + maxSpiHz - 1u) / maxSpiHz;
            if (div < 1u) div = 1u;
            if (div > kClkDivMax) div = kClkDivMax;
            const uint32_t actual = kTcxoHz / div;
            if (actual && actual <= maxSpiHz) {
                ClockChoice c{};
                c.ok = true;
                c.dfs = isDfs;
                c.level = i;
                c.sourceHz = kTcxoHz;
                c.divider = div;
                c.actualHz = actual;
                c.serClkCfg = (div << kClkDivShift) | kSerClkEnable;
                return c;
            }
        }
    }
    return chooseSpiClock(maxSpiHz, levels, count, isDfs);
}

// Default (requestedHz == 0 or <= 9.6 MHz, or non-DFS) stays strictly on BI_TCXO 9.6 MHz.
// Explicit opt-in requestedHz > 9.6 MHz selects from the read-only pre-populated DFS table
// (clamped to kDmaMaxOptSpiHz) without ever writing RCG 0x183dc for GPLL0.
inline ClockChoice chooseFastDmaSpiClock(uint32_t requestedHz, const uint32_t *levels, unsigned count, bool isDfs) {
    if (!requestedHz || requestedHz <= kDmaTargetSpiHz || !isDfs) {
        const uint32_t target = (requestedHz && requestedHz < kDmaTargetSpiHz) ? requestedHz : kDmaTargetSpiHz;
        return chooseDmaSpiClock(target, levels, count, isDfs);
    }
    const uint32_t clamped = requestedHz > kDmaMaxOptSpiHz ? kDmaMaxOptSpiHz : requestedHz;
    ClockChoice fast = chooseSpiClock(clamped, levels, count, true);
    return fast.ok ? fast : chooseDmaSpiClock(kDmaTargetSpiHz, levels, count, true);
}

// Compute a conservative wire-time pre-wait (us) so the CPU avoids hammering QUPv3 AHB slave
// registers while SE-DMA is actively shifting bits, while always waking before completion.
inline uint32_t dmaPreWaitUs(uint32_t chunkBytes, uint32_t spiClockHz, uint32_t timeoutUs) {
    if (chunkBytes < 16u || spiClockHz < 1000000u || timeoutUs < 8u) return 0u;
    const uint64_t wireUs = (uint64_t(chunkBytes) * 8000000ULL) / uint64_t(spiClockHz);
    if (wireUs <= 24u) return 0u;
    const uint64_t pctMargin = wireUs / 5u;
    const uint64_t margin = pctMargin > 16u ? pctMargin : 16u;
    if (wireUs <= margin) return 0u;
    uint64_t pre = wireUs - margin;
    const uint64_t cap = uint64_t(timeoutUs) / 2u;
    if (pre > cap) pre = cap;
    return uint32_t(pre);
}

struct DmaDiag {
    uint32_t txIrq = 0;
    uint32_t rxIrq = 0;
    uint32_t mIrq = 0;
    uint32_t geniStatus = 0;
    uint32_t txLenIn = 0;
    uint32_t rxLenIn = 0;
    uint32_t dmaDebug = 0;
    bool timedOut = false;
    bool ahbErr = false;
    bool mErr = false;
    bool precheckFailed = false;
};

// Cancel/abort any active master command and reset TX/RX DMA FSMs cleanly.
// Returns true iff both the master sequencer and DMA TX/RX engines confirm idle.
template <typename Rd, typename Wr, typename NowUs, typename DelayUs>
inline bool dmaQuiesce(Rd &&rd, Wr &&wr, NowUs &&nowUs, DelayUs &&delayUs, uint32_t timeoutUs = 2000u) {
    if (rd(kGeniStatus) & kMCmdActive) {
        wr(kMCmdCtrl, kCmdCancel);
        const uint64_t tCancel = nowUs();
        while ((rd(kGeniStatus) & kMCmdActive) && (nowUs() - tCancel < timeoutUs)) {
            const uint32_t st = rd(kMIrqStatus);
            if (st) wr(kMIrqClear, st);
            if (st & (kMCmdCancel | kMCmdDone)) break;
            delayUs(1u);
        }
        if (rd(kGeniStatus) & kMCmdActive) {
            wr(kMCmdCtrl, kCmdAbort);
            const uint64_t tAbort = nowUs();
            while ((rd(kGeniStatus) & kMCmdActive) && (nowUs() - tAbort < timeoutUs)) {
                const uint32_t st = rd(kMIrqStatus);
                if (st) wr(kMIrqClear, st);
                if (st & (kMCmdAbort | kMCmdDone)) break;
                delayUs(1u);
            }
        }
    }

    wr(kDmaTxFsmRst, 1u);
    const uint64_t tTx = nowUs();
    while (!(rd(kDmaTxIrqStat) & kDmaResetDone) && (nowUs() - tTx < timeoutUs)) delayUs(1u);
    wr(kDmaTxIrqClr, 0xffffffffu);

    wr(kDmaRxFsmRst, 1u);
    const uint64_t tRx = nowUs();
    while (!(rd(kDmaRxIrqStat) & kDmaResetDone) && (nowUs() - tRx < timeoutUs)) delayUs(1u);
    wr(kDmaRxIrqClr, 0xffffffffu);

    wr(kMIrqClear, 0xffffffffu);
    wr(kSIrqClear, 0xffffffffu);

    return !(rd(kGeniStatus) & kMCmdActive) &&
           !(rd(kDmaDebug) & (kDmaDebugTxActive | kDmaDebugRxActive));
}

// Configure GENI SE4 for polled SE-DMA Mode 0 8-bit MSB-first SPI (works with TZ FIFO_IF_DISABLE=1).
// Clears SE_GSI_EVENT_EN=0 and enforces SE_GENI_DMA_MODE_EN=1 with readback checks.
template <typename Rd, typename Wr, typename NowUs, typename DelayUs>
inline bool dmaConfigureSe(Rd &&rd, Wr &&wr, NowUs &&nowUs, DelayUs &&delayUs,
                           const ClockChoice &clk, uint32_t fifoDepth) {
    if (!clk.ok || fifoDepth < 4u) return false;
    if ((rd(kGeniStatus) & kMCmdActive) || (rd(kDmaDebug) & (kDmaDebugTxActive | kDmaDebugRxActive))) {
        if (!dmaQuiesce(rd, wr, nowUs, delayUs)) return false;
    }

    wr(kGsiEventEn, 0u);
    wr(kMIrqClear, 0xffffffffu);
    wr(kSIrqClear, 0xffffffffu);
    wr(kDmaTxIrqClr, 0xffffffffu);
    wr(kDmaRxIrqClr, 0xffffffffu);
    wr(kCgcCtrl, rd(kCgcCtrl) | kDefaultCgc);
    wr(kDmaGeneralCfg, rd(kDmaGeneralCfg) | kDmaCgcOn);
    wr(kOutputCtrl, rd(kOutputCtrl) | kDefaultOutputCtrl);
    wr(kForceDefault, 1u);
    wr(kSeIrqEn, kSeIrqAll);
    wr(kRxWatermark, fifoDepth > 3u ? fifoDepth - 3u : 1u);
    wr(kRxRfrWatermark, fifoDepth > 2u ? fifoDepth - 2u : 1u);
    wr(kMIrqEn, (rd(kMIrqEn) | kMCommonIrqs) & ~kMFifoIrqs);
    wr(kSIrqEn, 0u);
    wr(kDmaModeEn, rd(kDmaModeEn) | kDmaModeEnable);
    wr(kDmaRxIrqEnSet, kDmaDone | kDmaEot | kDmaAhbErr);
    wr(kDmaTxIrqEnSet, kDmaDone | kDmaEot | kDmaAhbErr);

    wr(kTxPack0, kSpiPackCfg0);
    wr(kTxPack1, kSpiPackCfg1);
    wr(kRxPack0, kSpiPackCfg0);
    wr(kRxPack1, kSpiPackCfg1);
    wr(kByteGran, kSpiByteGran);
    wr(kSpiWordLen, kSpiWordLen8);
    wr(kSpiLoopback, 0u);
    wr(kSpiDemuxSel, 0u);
    wr(kSpiCpha, 0u);
    wr(kSpiCpol, 0u);
    wr(kSpiDemuxOutInv, 0u);
    wr(kSpiTransCfg, 0u);  // CS_TOGGLE=0: hardware CS0 held low for entire command
    wr(kSpiPrePostDly, 0u);
    wr(kSpiDelayCnt, 0u);
    wr(kClkSel, clk.level & 7u);
    wr(kSerMClkCfg, clk.serClkCfg);

    return rd(kGsiEventEn) == 0u &&
           (rd(kDmaModeEn) & kDmaModeEnable) == kDmaModeEnable &&
           (rd(kClkSel) & 7u) == (clk.level & 7u) &&
           rd(kSerMClkCfg) == clk.serClkCfg;
}

// Pure-logic SE-DMA transfer engine supporting TX-only, RX-only, and full-duplex TX+RX,
// with automatic chunking up to dmaBufBytes via GENI_M_PARAM_FRAGMENTATION and explicit cache ops.
template <typename Rd, typename Wr, typename NowUs, typename DelayUs,
          typename CleanFn, typename CleanInvalFn, typename InvalFn>
inline bool dmaTransfer(Rd &&rd, Wr &&wr, NowUs &&nowUs, DelayUs &&delayUs,
                        CleanFn &&cacheClean, CleanInvalFn &&cacheCleanInval, InvalFn &&cacheInval,
                        uint8_t *txVirt, uint64_t txIova, uint8_t *rxVirt, uint64_t rxIova, uint32_t dmaBufBytes,
                        const uint8_t *txPrefix, unsigned txPrefixLen,
                        const uint8_t *txData, unsigned txDataLen,
                        uint8_t *rxOut, unsigned rxSkip, unsigned rxWant,
                        DmaDiag *diagOut = nullptr,
                        uint32_t timeoutUs = 50000u,
                        uint32_t spiClockHz = 0u,
                        bool diagOnErrorOnly = false) {
    DmaDiag diag{};
    auto finish = [&](bool ok) {
        if (diagOut) *diagOut = diag;
        return ok;
    };

    const unsigned txTotal = txPrefixLen + txDataLen;
    const unsigned rxTotal = rxWant ? (rxSkip + rxWant) : 0u;
    if (!txTotal && !rxTotal) return finish(true);
    if ((txPrefixLen && !txPrefix) || (txDataLen && !txData)) {
        diag.precheckFailed = true;
        return finish(false);
    }
    if (!txVirt || !rxVirt || !txIova || !rxIova || !dmaBufBytes) {
        diag.precheckFailed = true;
        return finish(false);
    }
    const bool doTx = txTotal > 0u;
    const bool doRx = rxTotal > 0u;
    if (doRx && !rxOut) {
        diag.precheckFailed = true;
        return finish(false);
    }
    const unsigned totalLen = (txTotal > rxTotal) ? txTotal : rxTotal;
    if (totalLen > 0xffffffu) {
        diag.precheckFailed = true;
        return finish(false);
    }

    // Verify SE4 is still in SE-DMA mode with GSI disabled before touching DMA triggers.
    if (rd(kGsiEventEn) != 0u || !(rd(kDmaModeEn) & kDmaModeEnable)) {
        diag.precheckFailed = true;
        return finish(false);
    }

    auto fillTxChunk = [&](unsigned chunkOff, unsigned chunkLen) {
        unsigned pos = 0u;
        if (chunkOff < txPrefixLen) {
            const unsigned n = (txPrefixLen - chunkOff) < chunkLen ? (txPrefixLen - chunkOff) : chunkLen;
            memcpy(txVirt, txPrefix + chunkOff, n);
            pos += n;
        }
        if (pos < chunkLen) {
            const unsigned absPos = chunkOff + pos;
            if (txData && absPos < txTotal) {
                const unsigned dataOff = absPos - txPrefixLen;
                const unsigned dataRem = txDataLen - dataOff;
                const unsigned n = dataRem < (chunkLen - pos) ? dataRem : (chunkLen - pos);
                memcpy(txVirt + pos, txData + dataOff, n);
                pos += n;
            }
        }
        if (pos < chunkLen) {
            memset(txVirt + pos, 0, chunkLen - pos);
        }
    };

    unsigned offset = 0u;
    while (offset < totalLen) {
        const unsigned rem = totalLen - offset;
        const unsigned chunk = rem < dmaBufBytes ? rem : dmaBufBytes;
        const bool keepCs = (offset + chunk) < totalLen;

        const uint64_t tStart = nowUs();
        while (rd(kGeniStatus) & kMCmdActive) {
            if (nowUs() - tStart > 5000u) {
                diag.timedOut = true;
                diag.geniStatus = rd(kGeniStatus);
                (void)dmaQuiesce(rd, wr, nowUs, delayUs);
                return finish(false);
            }
            delayUs(1u);
        }

        if (doTx) {
            fillTxChunk(offset, chunk);
            cacheClean(txVirt, chunk);
            wr(kSpiTxTransLen, chunk);
        }
        if (doRx) {
            // Avoid dirtying rxVirt before DMA RX so dc civac invalidates clean lines without DRAM writeback.
            cacheCleanInval(rxVirt, chunk);
            wr(kSpiRxTransLen, chunk);
        }

        wr(kMIrqClear, 0xffffffffu);
        if (doTx) wr(kDmaTxIrqClr, 0xffffffffu);
        if (doRx) wr(kDmaRxIrqClr, 0xffffffffu);

        const uint32_t opcode = (doTx && doRx) ? kSpiCmdDmaTxRx : (doTx ? kSpiCmdTxOnly : kSpiCmdRxOnly);
        wr(kMCmd0, (opcode << kOpcodeShift) | (keepCs ? kMParamFragmentation : 0u));

        // Arm RX DMA before TX DMA so RX is ready before the first SCLK edge.
        if (doRx) {
            wr(kDmaRxPtrL, uint32_t(rxIova));
            wr(kDmaRxPtrH, uint32_t(rxIova >> 32));
            wr(kDmaRxAttr, 0u);
            wr(kDmaRxLen, chunk);
        }
        if (doTx) {
            wr(kDmaTxPtrL, uint32_t(txIova));
            wr(kDmaTxPtrH, uint32_t(txIova >> 32));
            wr(kDmaTxAttr, kDmaTxAttrEotBuf);
            wr(kDmaTxLen, chunk);
        }

        const uint32_t preWait = dmaPreWaitUs(chunk, spiClockHz, timeoutUs);
        if (preWait) delayUs(preWait);

        bool txDone = !doTx;
        bool rxDone = !doRx;
        bool chunkOk = false;
        unsigned tightPolls = 0u;
        while (true) {
            const uint32_t ts = (doTx && !txDone) ? rd(kDmaTxIrqStat) : 0u;
            const uint32_t rs = (doRx && !rxDone) ? rd(kDmaRxIrqStat) : 0u;
            const uint32_t ms = rd(kMIrqStatus);
            if (ts) wr(kDmaTxIrqClr, ts);
            if (rs) wr(kDmaRxIrqClr, rs);
            if (ms) wr(kMIrqClear, ms);
            diag.txIrq |= ts;
            diag.rxIrq |= rs;
            diag.mIrq |= ms;

            if ((ts & kDmaAhbErr) || (rs & kDmaAhbErr)) {
                diag.ahbErr = true;
                break;
            }
            if (ms & kMCmdErrors) {
                diag.mErr = true;
                break;
            }
            if (ts & kDmaDone) txDone = true;
            if (rs & kDmaDone) rxDone = true;
            if (txDone && rxDone && !(rd(kGeniStatus) & kMCmdActive)) {
                // Re-check for late errors after master sequencer retires.
                const uint32_t lateTs = doTx ? rd(kDmaTxIrqStat) : 0u;
                const uint32_t lateRs = doRx ? rd(kDmaRxIrqStat) : 0u;
                const uint32_t lateMs = rd(kMIrqStatus);
                if (lateTs) wr(kDmaTxIrqClr, lateTs);
                if (lateRs) wr(kDmaRxIrqClr, lateRs);
                if (lateMs) wr(kMIrqClear, lateMs);
                diag.txIrq |= lateTs;
                diag.rxIrq |= lateRs;
                diag.mIrq |= lateMs;
                if ((lateTs & kDmaAhbErr) || (lateRs & kDmaAhbErr)) {
                    diag.ahbErr = true;
                    break;
                }
                if (lateMs & kMCmdErrors) {
                    diag.mErr = true;
                    break;
                }
                chunkOk = true;
                break;
            }
            if (nowUs() - tStart > timeoutUs) {
                diag.timedOut = true;
                break;
            }
            if (spiClockHz == 0u || tightPolls >= 64u) {
                delayUs(1u);
            } else {
                ++tightPolls;
            }
        }

        if (!chunkOk || !diagOnErrorOnly) {
            diag.txLenIn = doTx ? rd(kDmaTxLenIn) : 0u;
            diag.rxLenIn = doRx ? rd(kDmaRxLenIn) : 0u;
            diag.geniStatus = rd(kGeniStatus);
            diag.dmaDebug = rd(kDmaDebug);
        }

        if (!chunkOk) {
            (void)dmaQuiesce(rd, wr, nowUs, delayUs);
            return finish(false);
        }

        if (doRx) {
            cacheInval(rxVirt, chunk);
            const unsigned chunkEnd = offset + chunk;
            const unsigned wantEnd = rxSkip + rxWant;
            if (chunkEnd > rxSkip && offset < wantEnd) {
                const unsigned copyStart = offset > rxSkip ? offset : rxSkip;
                const unsigned copyEnd = chunkEnd < wantEnd ? chunkEnd : wantEnd;
                memcpy(rxOut + (copyStart - rxSkip), rxVirt + (copyStart - offset), copyEnd - copyStart);
            }
        }
        offset += chunk;
    }

    return finish(true);
}

}  // namespace erhaitouch::genispi
