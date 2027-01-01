// SPDX-License-Identifier: BSD-2-Clause-Patent
// Clean-room ARM SMMUv2 Stage-1 IOVA domain manager for SM8750 QUPv3_1 GENI SE4
// touch SE-DMA (SID 0x00a3) on apps-smmu@15000000.
//
// Architectural facts:
// - ARM SMMUv2 Architecture Specification (ARM IHI 0062D.c) & VMSAv8-64 4 KiB pages.
// - Coexists with NativeUfs, Sm8750Dpu, Sm8750Wifi, Sm8750Video, Sm8750Camera,
//   Sm8750Sensors, ErhaiAudio, and Sm8750UsbHost via Sm8750AppsSmmuGuard
//   (sm8750_apps_smmu_owner). NEVER reuses CB0 or hardcoded SMR slots.
// - Panic-safe detach: NEVER writes back opaque firmware S2CR reset readouts
//   (such as 0x0300006e on TB322FC) that trigger trapped-MMIO external aborts.
//   Only invalidates SMR=0, syncs TLB, and disables the privately owned bank.
//
// Freestanding & -mgeneral-regs-only safe (zero FP/SIMD, zero IOKit headers).
#pragma once
#include <stddef.h>
#include <stdint.h>

namespace erhaitouch::dmasmmu {

// SM8750 apps-smmu@15000000 and QUPv3_1 SE4 SE-DMA stream ID.
constexpr uint64_t kAppsSmmuBase = 0x15000000ULL;
constexpr uint64_t kAppsSmmuSize = 0x00100000ULL;
constexpr uint16_t kTouchSeDmaSid = 0x00a3u;
constexpr uint32_t kTouchSmmuLockTag = 0x54434830u;  // "TCH0"

// Dedicated 4 KiB-aligned page tables + disjoint TX/RX DMA buffers (11 pages = 44 KiB):
//   Pages 0..2  : L1, L2, L3 Stage-1 translation tables (T0SZ=32, 4 KiB granule)
//   Pages 3..6  : 16 KiB TX DMA buffer -> IOVA 0x40000000..0x40003fff
//   Unmapped    : 4 KiB guard page     -> IOVA 0x40004000..0x40004fff
//   Pages 7..10 : 16 KiB RX DMA buffer -> IOVA 0x40005000..0x40008fff
//   Unmapped    : post-RX guard page   -> IOVA 0x40009000..
constexpr uint32_t kPageSize = 4096u;
constexpr uint32_t kTablePages = 3u;
constexpr uint32_t kDmaBufPages = 4u;
constexpr uint32_t kDmaBufBytes = kDmaBufPages * kPageSize;  // 16384 B
constexpr uint32_t kAllocPages = kTablePages + 2u * kDmaBufPages;  // 11 pages
constexpr uint32_t kAllocBytes = kAllocPages * kPageSize;          // 45056 B
constexpr uint32_t kTxPageOffset = kTablePages * kPageSize;
constexpr uint32_t kRxPageOffset = (kTablePages + kDmaBufPages) * kPageSize;

constexpr uint32_t kTxIovaBase = 0x40000000u;
constexpr uint32_t kGuardIova = kTxIovaBase + kDmaBufBytes;            // 0x40004000 (unmapped)
constexpr uint32_t kRxIovaBase = kGuardIova + kPageSize;               // 0x40005000
constexpr uint32_t kPostGuardIova = kRxIovaBase + kDmaBufBytes;        // 0x40009000 (unmapped)

// ARM SMMUv2 global register offsets.
constexpr uint32_t kScr0 = 0x000u;
constexpr uint32_t kIdr0 = 0x020u;
constexpr uint32_t kIdr1 = 0x024u;
constexpr uint32_t kIdr2 = 0x028u;
constexpr uint32_t kGfsr = 0x048u;
constexpr uint32_t kTlbiAllNsNh = 0x068u;
constexpr uint32_t kTlbGSync = 0x070u;
constexpr uint32_t kTlbGStatus = 0x074u;

constexpr uint32_t smrOffset(unsigned slot) { return 0x800u + 4u * slot; }
constexpr uint32_t s2crOffset(unsigned slot) { return 0xc00u + 4u * slot; }
constexpr uint32_t cbarOffset(unsigned bank) { return 0x1000u + 4u * bank; }
constexpr uint32_t cbfrsynraOffset(unsigned bank) { return 0x1400u + 4u * bank; }
constexpr uint32_t cba2rOffset(unsigned bank) { return 0x1800u + 4u * bank; }

// ARM SMMUv2 context bank register offsets.
constexpr uint32_t kCbSctlr = 0x000u;
constexpr uint32_t kCbTcr2 = 0x010u;
constexpr uint32_t kCbTtbr0Lo = 0x020u;
constexpr uint32_t kCbTtbr0Hi = 0x024u;
constexpr uint32_t kCbTtbr1Lo = 0x028u;
constexpr uint32_t kCbTtbr1Hi = 0x02cu;
constexpr uint32_t kCbTcr = 0x030u;
constexpr uint32_t kCbContextIdr = 0x034u;
constexpr uint32_t kCbMair0 = 0x038u;
constexpr uint32_t kCbMair1 = 0x03cu;
constexpr uint32_t kCbFsr = 0x058u;
constexpr uint32_t kCbFarLo = 0x060u;
constexpr uint32_t kCbFarHi = 0x064u;
constexpr uint32_t kCbFsynr0 = 0x068u;
constexpr uint32_t kCbTlbiAll = 0x618u;
constexpr uint32_t kCbTlbSync = 0x7f0u;
constexpr uint32_t kCbTlbStatus = 0x7f4u;

// Register bit definitions.
constexpr uint32_t kScr0ClientPd = 1u << 0;
constexpr uint32_t kScr0ExidEnable = 1u << 3;
constexpr uint32_t kIdr0Exids = 1u << 8;
constexpr uint32_t kIdr0S1ts = 1u << 30;
constexpr uint32_t kIdr1PageSize64k = 1u << 31;
constexpr uint32_t kIdr2Ptfs4k = 1u << 12;

constexpr uint32_t kSmrValid = 0x80000000u;
constexpr uint32_t kS2crTypeShift = 16u;
constexpr uint32_t kS2crTypeMask = 3u;
constexpr uint32_t kS2crBankMask = 0xffu;
constexpr uint32_t kS2crFieldsMask = 0x300ffu;

// SCTLR: M | TRE | AFE | CFRE (record & terminate faults, no stall/IRQ) | ASIDPNE (optional readback).
constexpr uint32_t kSctlrM = 1u << 0;
constexpr uint32_t kSctlrTre = 1u << 1;
constexpr uint32_t kSctlrAfe = 1u << 2;
constexpr uint32_t kSctlrCfre = 1u << 5;
constexpr uint32_t kSctlrCfie = 1u << 6;
constexpr uint32_t kSctlrCfcfg = 1u << 7;
constexpr uint32_t kSctlrHupcf = 1u << 8;
constexpr uint32_t kSctlrAsidpne = 1u << 12;
constexpr uint32_t kSctlrWindow = kSctlrM | kSctlrTre | kSctlrAfe | kSctlrCfre | kSctlrAsidpne;
constexpr uint32_t kSctlrRequired = kSctlrWindow & ~kSctlrAsidpne;
constexpr uint32_t kSctlrMustClear = kSctlrCfie | kSctlrCfcfg | kSctlrHupcf;

// Stage-1 context with stage-2 bypass; MemAttr=0xf, BPSHCFG=3 (NSH).
constexpr uint32_t kCbarStage1 = (1u << 16) | (0xfu << 12) | (3u << 8);
constexpr uint32_t kCba2rVa64 = 1u;
constexpr uint32_t kFsrFaults = 0xc00001feu;

// Non-coherent QUPv3 DMA: 32-bit IA (T0SZ=32, walk starts at L1), 4 KiB granule,
// NC page-table walks, EPD1=1, MAIR0 attr0 = 0x44 (Normal Inner/Outer Non-Cacheable).
constexpr uint32_t kT0sz = 32u;
constexpr uint32_t kTcrWindow = kT0sz | (1u << 23);
constexpr uint32_t kMair0Nc = 0x44u;
constexpr uint32_t kTcr2Sep7 = 7u << 15;

constexpr uint32_t tcr2Window(unsigned pasize) { return (pasize & 7u) | kTcr2Sep7; }
constexpr unsigned idr2Oas(uint32_t idr2) { return (idr2 >> 4) & 0xfu; }
constexpr unsigned kPaBits[6] = {32u, 36u, 40u, 42u, 44u, 48u};

// Shared ASID space when ASIDPNE=0: unique 8-bit ASID equals the private bank index.
constexpr uint32_t asidForBank(unsigned bank) { return bank & 0xffu; }
constexpr uint32_t ttbr0Hi(uint64_t tablePa, unsigned bank) {
    return (uint32_t(tablePa >> 32) & 0xffffu) | (asidForBank(bank) << 16);
}
constexpr uint32_t ttbr1Hi(unsigned bank) { return asidForBank(bank) << 16; }

// VMSAv8-64 4 KiB descriptors: Normal NC (AttrIndx 0), AP=EL0/EL1 RW, AF=1, UXN=1, PXN=1.
constexpr uint64_t kOutMask = 0x0000fffffffff000ULL;
constexpr uint64_t kDescTable = 3ULL;
constexpr uint64_t kDescPage = 3ULL;
constexpr uint64_t kLeafAf = 1ULL << 10;
constexpr uint64_t kLeafApRw = 1ULL << 6;
constexpr uint64_t kLeafPxn = 1ULL << 53;
constexpr uint64_t kLeafUxn = 1ULL << 54;
constexpr uint64_t kLeafRwNc = kLeafAf | kLeafApRw | kLeafPxn | kLeafUxn;

constexpr uint64_t tableDesc(uint64_t pa) { return (pa & kOutMask) | kDescTable; }
constexpr uint64_t pageDesc(uint64_t pa) { return (pa & kOutMask) | kLeafRwNc | kDescPage; }

// Walk the 3-level 4 KiB Stage-1 table (T0SZ=32 -> L1[31:30], L2[29:21], L3[20:12]).
// Returns true and outputs translated PA + raw L3 descriptor if mapped; false on fault.
inline bool walkPageTable(const uint64_t *ptBase, uint64_t iova, uint64_t &paOut, uint64_t *leafOut = nullptr) {
    if (!ptBase || (iova >> 32) != 0ULL) return false;
    const uint64_t *l1 = ptBase;
    const uint64_t *l2 = ptBase + 512u;
    const uint64_t *l3 = ptBase + 1024u;
    const uint64_t d1 = l1[(iova >> 30) & 3u];
    if ((d1 & 3ULL) != kDescTable) return false;
    const uint64_t d2 = l2[(iova >> 21) & 511u];
    if ((d2 & 3ULL) != kDescTable) return false;
    const uint64_t d3 = l3[(iova >> 12) & 511u];
    if ((d3 & 3ULL) != kDescPage) return false;
    paOut = (d3 & kOutMask) | (iova & 0xfffULL);
    if (leafOut) *leafOut = d3;
    return true;
}

// Verify every mapped TX/RX page translates to its exact PA and every guard page faults.
inline bool verifyPageTables(const uint64_t *ptBase, uint64_t allocPa) {
    if (!ptBase || !allocPa || (allocPa & 0xfffULL)) return false;
    const uint64_t txBasePa = allocPa + kTxPageOffset;
    const uint64_t rxBasePa = allocPa + kRxPageOffset;
    uint64_t pa = 0, leaf = 0;
    for (uint32_t i = 0; i < kDmaBufPages; ++i) {
        if (!walkPageTable(ptBase, uint64_t(kTxIovaBase) + uint64_t(i) * kPageSize, pa, &leaf)) return false;
        if (pa != txBasePa + uint64_t(i) * kPageSize) return false;
        if ((leaf & kLeafRwNc) != kLeafRwNc) return false;
        if (!walkPageTable(ptBase, uint64_t(kRxIovaBase) + uint64_t(i) * kPageSize, pa, &leaf)) return false;
        if (pa != rxBasePa + uint64_t(i) * kPageSize) return false;
        if ((leaf & kLeafRwNc) != kLeafRwNc) return false;
    }
    // Guard pages before TX, between TX and RX, and after RX must be unmapped.
    if (walkPageTable(ptBase, uint64_t(kTxIovaBase) - kPageSize, pa)) return false;
    if (walkPageTable(ptBase, uint64_t(kGuardIova), pa)) return false;
    if (walkPageTable(ptBase, uint64_t(kPostGuardIova), pa)) return false;
    if (walkPageTable(ptBase, 0ULL, pa)) return false;
    return true;
}

// Populate the 3-page Stage-1 table mapping ONLY the dedicated 16 KiB TX and 16 KiB RX buffers.
inline bool buildPageTables(uint64_t *ptBase, uint64_t allocPa, unsigned pasizeBits = 36u) {
    if (!ptBase || !allocPa || (allocPa & 0xfffULL) || pasizeBits < 32u || pasizeBits > 48u) return false;
    const uint64_t limit = (pasizeBits >= 64u) ? ~0ULL : (1ULL << pasizeBits);
    if (allocPa >= limit || kAllocBytes > limit - allocPa) return false;

    for (unsigned i = 0; i < kTablePages * 512u; ++i) ptBase[i] = 0ULL;

    uint64_t *l1 = ptBase;
    uint64_t *l2 = ptBase + 512u;
    uint64_t *l3 = ptBase + 1024u;

    l1[(kTxIovaBase >> 30) & 3u] = tableDesc(allocPa + kPageSize);
    l2[(kTxIovaBase >> 21) & 511u] = tableDesc(allocPa + 2ULL * kPageSize);

    const uint32_t txL3Start = (kTxIovaBase >> 12) & 511u;
    const uint32_t rxL3Start = (kRxIovaBase >> 12) & 511u;
    for (uint32_t i = 0; i < kDmaBufPages; ++i) {
        l3[txL3Start + i] = pageDesc(allocPa + kTxPageOffset + uint64_t(i) * kPageSize);
        l3[rxL3Start + i] = pageDesc(allocPa + kRxPageOffset + uint64_t(i) * kPageSize);
    }
    return verifyPageTables(ptBase, allocPa);
}

// Scan all active Stage-1 context banks (except skipBank) for an ASID collision.
template <class Read>
inline bool asidInUse(unsigned pages, unsigned banks, unsigned skipBank, unsigned asid, Read &&rd) {
    for (unsigned b = 0; b < banks; ++b) {
        if (b == skipBank) continue;
        const uint32_t cb = (pages + b) * kPageSize;
        const uint32_t sctlr = rd(cb + kCbSctlr);
        const uint32_t cbar = rd(cbarOffset(b));
        if (!(sctlr & kSctlrM) || !((cbar >> 16) & 3u)) continue;
        const uint32_t t0h = rd(cb + kCbTtbr0Hi);
        const uint32_t t1h = rd(cb + kCbTtbr1Hi);
        if ((t0h >> 16) == asid || (t1h >> 16) == asid) return true;
    }
    return false;
}

struct Plan {
    unsigned rawGroups = 0;
    unsigned allocGroups = 0;
    unsigned banks = 0;
    unsigned firstS1Bank = 0;
    unsigned pages = 0;
    unsigned pasize = 0;
    unsigned validSmrs = 0;
    unsigned occupiedBanks = 0;
    unsigned slot = ~0u;
    unsigned bank = ~0u;
    unsigned asid = 0;
    uint32_t cbOffset = 0;
    uint32_t scr0 = 0;
    uint32_t idr0 = 0;
    uint32_t idr1 = 0;
    uint32_t idr2 = 0;
    uint32_t oldSmr = 0;
    uint32_t oldS2cr = 0;
    bool reuse = false;
    const char *error = nullptr;

    bool ok() const { return error == nullptr && slot != ~0u && bank != ~0u; }
};

struct ApplyState {
    bool bankTouched = false;
    bool s2crTouched = false;
    bool smrTouched = false;
    bool installed = false;
};

struct FaultInfo {
    uint32_t fsr = 0;
    uint32_t farLo = 0;
    uint32_t farHi = 0;
    uint32_t fsynr0 = 0;
    uint32_t cbfrsynra = 0;
    uint32_t gfsr = 0;

    bool hasFault() const { return (fsr & kFsrFaults) != 0u; }
    uint64_t far() const { return (uint64_t(farHi) << 32) | uint64_t(farLo); }
};

// Pure read-only planning pass: surveys all SMR/S2CR slots & context banks without any writes.
// Caller MUST hold Sm8750AppsSmmuGuard across plan() + apply().
template <class Read>
inline Plan plan(uint16_t sid, uint64_t windowBytes, Read &&rd) {
    Plan p{};
    p.scr0 = rd(kScr0);
    p.idr0 = rd(kIdr0);
    p.idr1 = rd(kIdr1);
    p.idr2 = rd(kIdr2);

    if ((p.scr0 & kScr0ClientPd) != 0u) {
        p.error = "SMMU clients disabled (SCR0.CLIENTPD=1)";
        return p;
    }
    if ((p.idr0 & kIdr0Exids) != 0u && (p.scr0 & kScr0ExidEnable) != 0u) {
        p.error = "extended stream ID format unsupported";
        return p;
    }
    if (!(p.idr0 & kIdr0S1ts) || !(p.idr2 & kIdr2Ptfs4k)) {
        p.error = "AArch64 Stage-1 4 KiB unsupported";
        return p;
    }

    p.rawGroups = p.idr0 & 0xffu;
    // Qualcomm apps-smmu slots >= 128 do not behave architecturally for allocation;
    // still scan all rawGroups for SID collision and bank occupancy.
    p.allocGroups = p.rawGroups > 128u ? 128u : p.rawGroups;
    p.banks = p.idr1 & 0xffu;
    p.firstS1Bank = (p.idr1 >> 16) & 0xffu;
    p.pages = 1u << (((p.idr1 >> 28) & 7u) + 1u);

    if ((p.idr1 & kIdr1PageSize64k) != 0u || !p.rawGroups || p.banks < 2u || p.banks > 128u ||
        p.pages > 128u || uint64_t(p.pages + p.banks) * kPageSize > windowBytes) {
        p.error = "unsupported SMMU geometry";
        return p;
    }
    const unsigned oas = idr2Oas(p.idr2);
    if (oas < 1u) {
        p.error = "SMMU OAS is 32-bit";
        return p;
    }
    p.pasize = oas > 5u ? 5u : oas;

    bool usedBank[128] = {};
    unsigned highFreeSlot = ~0u;
    unsigned matches = 0;
    unsigned matchSlot = ~0u;

    for (unsigned i = 0; i < p.rawGroups; ++i) {
        const uint32_t smr = rd(smrOffset(i));
        if (!(smr & kSmrValid)) {
            if (i < p.allocGroups) highFreeSlot = i;
            continue;
        }
        ++p.validSmrs;
        const uint32_t s2cr = rd(s2crOffset(i));
        const uint32_t mask = (smr >> 16) & 0x7fffu;
        const unsigned type = (s2cr >> kS2crTypeShift) & kS2crTypeMask;
        const unsigned refBank = s2cr & kS2crBankMask;
        if (type == 0u && refBank < p.banks) {
            if (!usedBank[refBank]) ++p.occupiedBanks;
            usedBank[refBank] = true;
        }
        if ((((smr ^ sid) & 0x7fffu) & ~mask) == 0u) {
            ++matches;
            matchSlot = i;
            p.oldSmr = smr;
            p.oldS2cr = s2cr;
        }
    }

    if (matches > 1u) {
        p.error = "SID matches multiple SMR slots";
        return p;
    }
    if (matches == 1u) {
        if (((p.oldSmr >> 16) & 0x7fffu) != 0u) {
            p.error = "SID sits in masked SMR group";
            return p;
        }
        if (matchSlot >= p.allocGroups) {
            p.error = "SID match sits above allocatable SMR range";
            return p;
        }
        const unsigned oldType = (p.oldS2cr >> kS2crTypeShift) & kS2crTypeMask;
        const unsigned oldBank = p.oldS2cr & kS2crBankMask;
        if (oldType == 3u) {
            p.error = "SID has invalid S2CR type";
            return p;
        }
        if (oldType == 0u) {
            if (oldBank >= p.banks) {
                p.error = "SID references invalid bank";
                return p;
            }
            const uint32_t oldSctlr = rd((p.pages + oldBank) * kPageSize + kCbSctlr);
            if (oldSctlr & kSctlrM) {
                p.error = "SID already mapped to active Stage-1 bank";
                return p;
            }
        }
        p.reuse = true;
        p.slot = matchSlot;
    } else {
        if (highFreeSlot == ~0u) {
            p.error = "no free SMR slot";
            return p;
        }
        p.slot = highFreeSlot;
        p.oldSmr = rd(smrOffset(p.slot));
        p.oldS2cr = rd(s2crOffset(p.slot));
    }

    // Select an unreferenced, empty high-index Stage-1 context bank. NEVER touch CB0.
    const unsigned minBank = p.firstS1Bank > 1u ? p.firstS1Bank : 1u;
    for (unsigned b = p.banks; b-- > minBank;) {
        if (usedBank[b]) continue;
        const uint32_t cb = (p.pages + b) * kPageSize;
        if (rd(cb + kCbSctlr) & kSctlrM) continue;
        if (rd(cb + kCbTtbr0Lo) != 0u || rd(cb + kCbTtbr0Hi) != 0u ||
            rd(cb + kCbTtbr1Lo) != 0u || rd(cb + kCbTtbr1Hi) != 0u) {
            continue;
        }
        if (asidInUse(p.pages, p.banks, b, asidForBank(b), rd)) continue;
        p.bank = b;
        p.asid = asidForBank(b);
        p.cbOffset = cb;
        return p;
    }

    p.error = "no free high-index Stage-1 context bank";
    return p;
}

// Program private context bank completely, then route S2CR -> SMR, then global TLBI.
// Returns nullptr on success or an error string on failure.
// Note: Caller's `wr` MUST NOT emit `str wzr` on Qualcomm trapped SMMU MMIO.
template <class Read, class Write, class Expired>
inline const char *apply(const Plan &p, uint16_t sid, uint64_t tablePa,
                         Read &&rd, Write &&wr, Expired &&expired, ApplyState &state) {
    if (!p.ok()) return p.error ? p.error : "invalid plan";
    if (!tablePa || (tablePa & 0xfffULL)) return "page table not 4 KiB aligned";
    if (p.pasize >= (sizeof(kPaBits) / sizeof(kPaBits[0]))) return "invalid pasize";
    const uint64_t paLimit = 1ULL << kPaBits[p.pasize];
    if (tablePa >= paLimit || kAllocBytes > paLimit - tablePa) return "DMA allocation outside SMMU OAS";

    const uint32_t cb = p.cbOffset;
    if (rd(cb + kCbSctlr) & kSctlrM) return "target context bank became active";
    if (rd(smrOffset(p.slot)) != p.oldSmr || rd(s2crOffset(p.slot)) != p.oldS2cr) {
        return "target SMR/S2CR changed before programming";
    }

    wr(cb + kCbSctlr, 0u);
    state.bankTouched = true;
    wr(cba2rOffset(p.bank), kCba2rVa64);
    wr(cbarOffset(p.bank), kCbarStage1);
    wr(cb + kCbTcr2, tcr2Window(p.pasize));
    wr(cb + kCbTcr, kTcrWindow);
    wr(cb + kCbTtbr0Lo, uint32_t(tablePa));
    wr(cb + kCbTtbr0Hi, ttbr0Hi(tablePa, p.bank));
    wr(cb + kCbTtbr1Lo, 0u);
    wr(cb + kCbTtbr1Hi, ttbr1Hi(p.bank));
    wr(cb + kCbContextIdr, 0u);
    wr(cb + kCbMair0, kMair0Nc);
    wr(cb + kCbMair1, 0u);

    // Non-zero writes for Qualcomm trapped SMMU TLBI/SYNC registers.
    wr(cb + kCbTlbiAll, 0xffffffffu);
    wr(cb + kCbTlbSync, 0xffffffffu);
    while (rd(cb + kCbTlbStatus) & 1u) {
        if (expired()) return "context TLB sync timeout";
    }

    const uint32_t fsr = rd(cb + kCbFsr);
    if (fsr & kFsrFaults) wr(cb + kCbFsr, fsr & kFsrFaults);

    wr(cb + kCbSctlr, kSctlrWindow);
    const uint32_t sctlr = rd(cb + kCbSctlr);
    if ((sctlr & (kSctlrRequired | kSctlrMustClear)) != kSctlrRequired) return "context SCTLR readback failed";
    if (rd(cba2rOffset(p.bank)) != kCba2rVa64 ||
        rd(cbarOffset(p.bank)) != kCbarStage1 ||
        rd(cb + kCbTtbr0Lo) != uint32_t(tablePa) ||
        rd(cb + kCbTtbr0Hi) != ttbr0Hi(tablePa, p.bank) ||
        rd(cb + kCbTtbr1Hi) != ttbr1Hi(p.bank) ||
        rd(cb + kCbTcr) != kTcrWindow ||
        rd(cb + kCbMair0) != kMair0Nc) {
        return "context bank register readback mismatch";
    }

    // Re-check slot ownership immediately before publishing S2CR -> SMR.
    if (rd(smrOffset(p.slot)) != p.oldSmr || rd(s2crOffset(p.slot)) != p.oldS2cr) {
        return "target slot changed before publish";
    }

    wr(s2crOffset(p.slot), p.bank);
    state.s2crTouched = true;
    if ((rd(s2crOffset(p.slot)) & kS2crFieldsMask) != p.bank) return "S2CR readback mismatch";

    wr(smrOffset(p.slot), kSmrValid | uint32_t(sid));
    state.smrTouched = true;
    if (rd(smrOffset(p.slot)) != (kSmrValid | uint32_t(sid))) return "SMR readback mismatch";

    wr(kTlbiAllNsNh, 0xffffffffu);
    wr(kTlbGSync, 0xffffffffu);
    while (rd(kTlbGStatus) & 1u) {
        if (expired()) return "global TLB sync timeout";
    }

    state.installed = true;
    return nullptr;
}

// Check whether the context bank currently holds our page-table root + bank ASID.
template <class Read>
inline bool cbMatchesTable(const Plan &p, uint64_t tablePa, Read &&rd) {
    if (!p.ok() || !tablePa) return false;
    const uint32_t cb = p.cbOffset;
    return rd(cb + kCbTtbr0Lo) == uint32_t(tablePa) &&
           rd(cb + kCbTtbr0Hi) == ttbr0Hi(tablePa, p.bank);
}

// Fast verification that our installed route and context bank remain intact (e.g., after s2idle wake).
template <class Read>
inline bool verifyRoute(const Plan &p, uint16_t sid, uint64_t tablePa, Read &&rd) {
    if (!p.ok()) return false;
    if (rd(smrOffset(p.slot)) != (kSmrValid | uint32_t(sid))) return false;
    if ((rd(s2crOffset(p.slot)) & kS2crFieldsMask) != p.bank) return false;
    const uint32_t cb = p.cbOffset;
    const uint32_t sctlr = rd(cb + kCbSctlr);
    if ((sctlr & (kSctlrRequired | kSctlrMustClear)) != kSctlrRequired) return false;
    if (rd(cba2rOffset(p.bank)) != kCba2rVa64) return false;
    if (rd(cbarOffset(p.bank)) != kCbarStage1) return false;
    if (!cbMatchesTable(p, tablePa, rd)) return false;
    if (rd(cb + kCbTtbr1Hi) != ttbr1Hi(p.bank)) return false;
    if (rd(cb + kCbTcr) != kTcrWindow) return false;
    if (rd(cb + kCbMair0) != kMair0Nc) return false;
    return true;
}

enum class RouteState : uint8_t {
    Intact = 0,
    OursPartial,
    ClearedOrReclaimed,
};

// Distinguish an intact route, our own partially modified route, vs a CX-collapsed slot/bank
// (including when another concurrently waking driver legitimately reclaimed our old slot or bank).
template <class Read>
inline RouteState classifyRouteState(const Plan &p, uint16_t sid, uint64_t tablePa, Read &&rd) {
    if (verifyRoute(p, sid, tablePa, rd)) return RouteState::Intact;
    if (!p.ok()) return RouteState::ClearedOrReclaimed;
    const bool ourSmr = rd(smrOffset(p.slot)) == (kSmrValid | uint32_t(sid));
    const bool ourBank = ((rd(p.cbOffset + kCbSctlr) & kSctlrM) != 0u) && cbMatchesTable(p, tablePa, rd);
    return (ourSmr || ourBank) ? RouteState::OursPartial : RouteState::ClearedOrReclaimed;
}

// Panic-safe detach: invalidates ONLY SMR=0 (NEVER writes back opaque firmware S2CR such as 0x0300006e),
// performs global TLB sync, confirms no external SMR references our bank, verifies CB ownership via
// tablePa before clearing registers, then disables & clears our bank.
// Returns true ONLY when unroute + bank disable are fully confirmed (safe to free DMA pages).
template <class Read, class Write, class Expired>
inline bool detach(const Plan &p, uint16_t sid, uint64_t tablePa,
                   Read &&rd, Write &&wr, Expired &&expired, ApplyState &state) {
    if (!p.ok()) return !state.installed && !state.smrTouched && !state.bankTouched;

    if (state.smrTouched || state.installed) {
        const uint32_t curSmr = rd(smrOffset(p.slot));
        if (curSmr & kSmrValid) {
            if (curSmr != (kSmrValid | uint32_t(sid))) return false;
            // Clear SMR ONLY. Intentionally leave legal S2CR untouched; NEVER write back p.oldS2cr.
            wr(smrOffset(p.slot), 0u);
            if (rd(smrOffset(p.slot)) & kSmrValid) return false;
        }
        wr(kTlbiAllNsNh, 0xffffffffu);
        wr(kTlbGSync, 0xffffffffu);
        while (rd(kTlbGStatus) & 1u) {
            if (expired()) return false;
        }
    }

    // Confirm no other valid SMR still points to our context bank before disabling it.
    for (unsigned i = 0; i < p.rawGroups; ++i) {
        const uint32_t smr = rd(smrOffset(i));
        if (!(smr & kSmrValid)) continue;
        const uint32_t s2cr = rd(s2crOffset(i));
        if (((s2cr >> kS2crTypeShift) & kS2crTypeMask) == 0u && (s2cr & kS2crBankMask) == p.bank) {
            return false;
        }
    }

    if (state.bankTouched || state.installed) {
        const uint32_t cb = p.cbOffset;
        const uint32_t curSctlr = rd(cb + kCbSctlr);
        const uint32_t curT0Lo = rd(cb + kCbTtbr0Lo);
        const uint32_t curT0Hi = rd(cb + kCbTtbr0Hi);
        const uint32_t wantT0Lo = uint32_t(tablePa);
        const uint32_t wantT0Hi = ttbr0Hi(tablePa, p.bank);
        const bool bankIsOurs = (tablePa != 0ULL) && (curT0Lo == wantT0Lo) && (curT0Hi == wantT0Hi);
        const bool bankIsEmpty = !(curSctlr & kSctlrM) && curT0Lo == 0u && curT0Hi == 0u;
        const bool partialPreEnable = !(curSctlr & kSctlrM) &&
                                      (curT0Lo == 0u || curT0Lo == wantT0Lo) &&
                                      (curT0Hi == 0u || curT0Hi == wantT0Hi);
        if (!(bankIsOurs || bankIsEmpty || partialPreEnable)) {
            // Another driver owns this context bank (e.g., reclaimed after CX collapse); never touch it.
            return false;
        }
        if (!bankIsEmpty) {
            wr(cb + kCbSctlr, 0u);
            if (rd(cb + kCbSctlr) & kSctlrM) return false;
            wr(cb + kCbTtbr0Lo, 0u);
            wr(cb + kCbTtbr0Hi, 0u);
            wr(cb + kCbTtbr1Lo, 0u);
            wr(cb + kCbTtbr1Hi, 0u);
            wr(cb + kCbContextIdr, 0u);
            wr(cb + kCbTlbiAll, 0xffffffffu);
            wr(cb + kCbTlbSync, 0xffffffffu);
            while (rd(cb + kCbTlbStatus) & 1u) {
                if (expired()) return false;
            }
        }
    }

    state.installed = false;
    state.smrTouched = false;
    state.s2crTouched = false;
    state.bankTouched = false;
    return true;
}

template <class Read>
inline FaultInfo readFault(const Plan &p, Read &&rd) {
    FaultInfo f{};
    if (!p.ok()) return f;
    const uint32_t cb = p.cbOffset;
    f.fsr = rd(cb + kCbFsr);
    f.farLo = rd(cb + kCbFarLo);
    f.farHi = rd(cb + kCbFarHi);
    f.fsynr0 = rd(cb + kCbFsynr0);
    f.cbfrsynra = rd(cbfrsynraOffset(p.bank));
    f.gfsr = rd(kGfsr);
    return f;
}

}  // namespace erhaitouch::dmasmmu
