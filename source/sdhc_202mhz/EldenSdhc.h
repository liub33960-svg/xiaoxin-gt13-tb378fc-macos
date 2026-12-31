// SPDX-License-Identifier: BSD-2-Clause-Patent
// Lenovo Legion Y700 Gen 4 (TB322FC / elden) SM8750 SDCC2 / SDHCI-MSM v5 microSD controller.
// Hardware specs verified from sm8750-lenovo-elden.dts (&sdhc_2: sdhci@8804000, cd-gpios GPIO 55
// ACTIVE_HIGH, vmmc=ldob9 2.96V, vqmmc=ldob8 2.96V). Protocol & register sequence adapted from
// mainline Linux sdhci-msm.c and miaoyu114514-coder/Y700-macOS (BSD-2-Clause-Patent).
#ifndef ELDEN_SDHC_H
#define ELDEN_SDHC_H

#include <stddef.h>
#include <stdint.h>
#ifdef KERNEL
#include <IOKit/IOBufferMemoryDescriptor.h>
#include <Sm8750SmmuStream.h>
#endif

namespace elden_sdhc {

// SM8750 / TB322FC Physical Addresses
static constexpr uint64_t kCmdDbPhys       = 0x81c60000ULL;
static constexpr uint64_t kCmdDbSize       = 0x00020000ULL;
static constexpr uint64_t kGccSdcc2Phys    = 0x00114000ULL;
static constexpr uint64_t kGccSdcc2Size    = 0x00001000ULL;
static constexpr uint64_t kTlmmSdcc2Phys   = 0x0f1db000ULL;
static constexpr uint64_t kTlmmCdGpioPhys  = 0x0f137000ULL;  // TLMM 0x0f100000 + 55 * 0x1000
static constexpr uint64_t kTlmmPageSize    = 0x00001000ULL;
static constexpr uint64_t kSdhciPhys       = 0x08804000ULL;
static constexpr uint64_t kSdhciSize       = 0x00001000ULL;

// RPMh VRM Regulator Offsets (ldob9 = vmmc 2.96V, ldob8 = vqmmc 2.96V)
static constexpr uint32_t kRpmhStateActive = 0u;
static constexpr uint32_t kVrmRegVoltage   = 0x0u;
static constexpr uint32_t kVrmRegEnable    = 0x4u;
static constexpr uint32_t kVrmRegMode      = 0x8u;
static constexpr uint32_t kVrmModeNpm      = 7u;
static constexpr uint32_t kVddMv           = 2960u;
static constexpr uint32_t kVddIoMv         = 2960u;

// Block geometry
static constexpr uint32_t kBlockSize       = 512u;
static constexpr uint32_t kMaxChunkBlocks  = 512u;  // 256 KiB aligned bounce buffer for high-throughput V30 transfers

// Boot-arg elden-sdhc modes. Only mode 2 allows writes.
static constexpr uint32_t kModeDisabled    = 0u;
static constexpr uint32_t kModeReadOnly    = 1u;
static constexpr uint32_t kModeReadWrite   = 2u;

inline constexpr bool allowWriteForMode(uint32_t mode) {
  return mode == kModeReadWrite;
}

// TLMM SDC2_HDRV_PULL_CTL (0x0f1db000) & GPIO 55 CD (0x0f137000)
inline constexpr uint32_t makeSdcc2PinCtl(
    uint32_t clkPull, uint32_t clkDrv,
    uint32_t cmdPull, uint32_t cmdDrv,
    uint32_t datPull, uint32_t datDrv) {
  return ((clkPull & 3u) << 14) | ((cmdPull & 3u) << 11) | ((datPull & 3u) << 9) |
         ((clkDrv  & 7u) << 6)  | ((cmdDrv  & 7u) << 3)  | ((datDrv  & 7u) << 0);
}

// TB378FC stock DT drive strength (4mA = 1 for 25MHz DS; 10mA CLK / 6mA CMD&DAT for 1.8V UHS-I SDR50/SDR104)
static constexpr uint32_t kTlmmSdcc2On      = makeSdcc2PinCtl(0, 1, 3, 1, 3, 1);
static constexpr uint32_t kTlmmSdcc2Uhs     = makeSdcc2PinCtl(0, 4, 3, 2, 3, 2);
static constexpr uint32_t kTlmmSdcc2Off     = makeSdcc2PinCtl(0, 0, 1, 0, 1, 0);  // 0x0a00
static constexpr uint32_t kTlmmGpioCfg      = 0x00u;
static constexpr uint32_t kTlmmGpioInOut    = 0x04u;
static constexpr uint32_t kTlmmCdCfgInputPu = 0x00000003u;  // func=0, pull-up=3, 2mA, input

// GCC SDCC2 Clocks & Reset + GPLL4 (808 MHz parent for 202 MHz SDR104, verified from stock gcc-sun.ko)
static constexpr uint64_t kGccGpll4ModePhys = 0x00104000ULL;
static constexpr uint64_t kGccGpllVotePhys  = 0x00152000ULL;
static constexpr uint32_t kGccGpllVoteOff   = 0x020u;
static constexpr uint32_t kGccGpll4VoteBit  = 1u << 4;
static constexpr uint32_t kGccGpllLockBit   = 1u << 31;
static constexpr uint32_t kGccSdcc2Bcr      = 0x000u;
static constexpr uint32_t kGccSdcc2AppsCbcr = 0x004u;
static constexpr uint32_t kGccSdcc2AhbCbcr  = 0x014u;
static constexpr uint32_t kGccSdcc2CmdRcgr  = 0x01cu;
static constexpr uint32_t kGccSdcc2CfgRcgr  = 0x020u;
static constexpr uint32_t kGccSdcc2M        = 0x024u;
static constexpr uint32_t kGccSdcc2N        = 0x028u;
static constexpr uint32_t kGccSdcc2D        = 0x02cu;
static constexpr uint32_t kCbcrEnable       = 1u << 0;
static constexpr uint32_t kCbcrClkOff       = 1u << 31;
static constexpr uint32_t kRcgCmdUpdate     = 1u << 0;
static constexpr uint32_t kRcgCmdRootEn     = 1u << 1;

struct RcgConfig {
  uint32_t hz;
  uint32_t cfg;
  uint32_t m;
  uint32_t n;
  uint32_t d;
};

inline constexpr uint32_t makeRcgCfg(uint32_t mode, uint32_t srcSel, uint32_t hidDiv) {
  return ((mode & 3u) << 12) | ((srcSel & 7u) << 8) | (hidDiv & 0x1fu);
}

static constexpr RcgConfig kClk400kHz = {
    400000u, makeRcgCfg(2u, 0u, 23u), 1u, static_cast<uint32_t>(~(4u - 1u)) & 0xffu,
    static_cast<uint32_t>(~4u) & 0xffu,
};
static constexpr RcgConfig kClk25MHz  = {25000000u,  makeRcgCfg(0u, 6u, 23u), 0u, 0u, 0u};
static constexpr RcgConfig kClk37MHz  = {37500000u,  makeRcgCfg(0u, 6u, 15u), 0u, 0u, 0u};
static constexpr RcgConfig kClk50MHz  = {50000000u,  makeRcgCfg(0u, 6u, 11u), 0u, 0u, 0u};
static constexpr RcgConfig kClk100MHz = {100000000u, makeRcgCfg(0u, 6u, 5u),  0u, 0u, 0u};
static constexpr RcgConfig kClk150MHz = {150000000u, makeRcgCfg(0u, 6u, 3u),  0u, 0u, 0u};
static constexpr RcgConfig kClk200MHz = {200000000u, makeRcgCfg(0u, 6u, 2u),  0u, 0u, 0u};
static constexpr RcgConfig kClk202MHz = {202000000u, makeRcgCfg(0u, 5u, 7u),  0u, 0u, 0u};  // Verified from gcc-sun.ko gcc_parent_map_8: {src=4 (gcc_gpll4), cfg=5}, div=4 -> 202 MHz

inline constexpr uint64_t rcgEffectiveHz(const RcgConfig &c) {
  const uint32_t mode = (c.cfg >> 12) & 3u;
  const uint32_t srcSel = (c.cfg >> 8) & 7u;
  const uint32_t hid = c.cfg & 0x1fu;
  const uint64_t srcHz = (srcSel == 0u) ? 19200000ULL :
                         (srcSel == 6u) ? 300000000ULL :
                         (srcSel == 2u) ? 808000000ULL : 0ULL;
  if (!srcHz) return 0ULL;
  if (mode == 0u) return (srcHz * 2ULL) / (hid + 1ULL);
  if (mode == 2u) {
    const uint32_t nVal = ((~c.n) & 0xffu) + c.m;
    return nVal ? (srcHz * 2ULL * c.m) / (static_cast<uint64_t>(nVal) * (hid + 1ULL)) : 0ULL;
  }
  return 0ULL;
}

// Standard SDHCI & Qualcomm MSM v5 Vendor Registers
static constexpr uint32_t kRegBlockSize       = 0x04u;
static constexpr uint32_t kRegBlockCount      = 0x06u;
static constexpr uint32_t kRegArgument        = 0x08u;
static constexpr uint32_t kRegTransferMode    = 0x0cu;
static constexpr uint32_t kRegCommand         = 0x0eu;
static constexpr uint32_t kRegResponse0       = 0x10u;
static constexpr uint32_t kRegBuffer          = 0x20u;
static constexpr uint32_t kRegPresentState    = 0x24u;
static constexpr uint32_t kRegHostControl     = 0x28u;
static constexpr uint32_t kRegPowerControl    = 0x29u;
static constexpr uint32_t kRegClockControl    = 0x2cu;
static constexpr uint32_t kRegTimeoutControl  = 0x2eu;
static constexpr uint32_t kRegSoftwareReset   = 0x2fu;
static constexpr uint32_t kRegIntStatus       = 0x30u;
static constexpr uint32_t kRegIntEnable       = 0x34u;
static constexpr uint32_t kRegSignalEnable    = 0x38u;
static constexpr uint32_t kRegHostControl2    = 0x3eu;
static constexpr uint32_t kRegCapabilities    = 0x40u;
static constexpr uint32_t kRegAdmaErr         = 0x54u;
static constexpr uint32_t kRegAdmaAddrLo      = 0x58u;
static constexpr uint32_t kRegAdmaAddrHi      = 0x5cu;
static constexpr uint32_t kRegHostVersion     = 0xfeu;

static constexpr uint64_t kSmmuPhys           = 0x15000000ULL;
static constexpr uint64_t kSmmuSize           = 0x00100000ULL;
static constexpr uint16_t kSdcc2SmmuSid       = 0x540u;

struct __attribute__((packed)) Adma2Desc64 {
  uint16_t attr;
  uint16_t len;
  uint32_t addrLo;
  uint32_t addrHi;
};
static_assert(sizeof(Adma2Desc64) == 12, "SDHCI 64-bit ADMA2 descriptor must be 12 bytes");
static constexpr uint16_t kAdmaValid          = 1u << 0;
static constexpr uint16_t kAdmaEnd            = 1u << 1;
static constexpr uint16_t kAdmaTran           = 2u << 4;
static constexpr uint32_t kAdmaMaxDescBytes   = 0xf000u;  // 60 KiB per descriptor (120 blocks)
static constexpr uint16_t kXferDmaEn          = 1u << 0;
static constexpr uint8_t  kHostCtrlDmaMask    = 0x18u;
static constexpr uint8_t  kHostCtrlDmaAdma2   = 0x18u;  // 3<<3 = 64-bit ADMA2 (12-byte desc)
static constexpr uint16_t kHc2Hv4En           = 1u << 12;
static constexpr uint16_t kHc2Addr64En        = 1u << 13;

static constexpr uint32_t kPrsCmdInhibit      = 1u << 0;
static constexpr uint32_t kPrsDataInhibit     = 1u << 1;
static constexpr uint32_t kPrsSpaceAvail      = 1u << 10;
static constexpr uint32_t kPrsDataAvail       = 1u << 11;

static constexpr uint16_t kXferBlkCntEn       = 1u << 1;
static constexpr uint16_t kXferRead           = 1u << 4;
static constexpr uint16_t kXferMulti          = 1u << 5;

static constexpr uint16_t kCmdRespNone        = 0x00u;
static constexpr uint16_t kCmdRespLong        = 0x01u;
static constexpr uint16_t kCmdRespShort       = 0x02u;
static constexpr uint16_t kCmdRespShortBusy   = 0x03u;
static constexpr uint16_t kCmdCrc             = 0x08u;
static constexpr uint16_t kCmdIndex           = 0x10u;
static constexpr uint16_t kCmdData            = 0x20u;
static constexpr uint16_t kCmdAbort           = 0xc0u;

static constexpr uint8_t  kHostCtrl4Bit       = 1u << 1;
static constexpr uint8_t  kHostCtrlHiSpd      = 1u << 2;
static constexpr uint8_t  kPwrOn              = 0x01u;
static constexpr uint8_t  kPwr300V            = 0x0cu;
static constexpr uint16_t kClkIntEn           = 1u << 0;
static constexpr uint16_t kClkIntStable       = 1u << 1;
static constexpr uint16_t kClkCardEn          = 1u << 2;
static constexpr uint8_t  kResetAll           = 1u << 0;
static constexpr uint8_t  kResetCmd           = 1u << 1;
static constexpr uint8_t  kResetData          = 1u << 2;

static constexpr uint32_t kIntResponse        = 1u << 0;
static constexpr uint32_t kIntDataEnd         = 1u << 1;
static constexpr uint32_t kIntSpaceAvail      = 1u << 4;
static constexpr uint32_t kIntDataAvail       = 1u << 5;
static constexpr uint32_t kIntErrorMask       = 0xffff8000u;
static constexpr uint32_t kIntStatusEnableAll = 0x03ff00fbu;

static constexpr uint32_t kMsmDllConfig       = 0x200u;
static constexpr uint32_t kMsmDllStatus       = 0x208u;
static constexpr uint32_t kMsmVendorSpec      = 0x20cu;
static constexpr uint32_t kMsmVendorCaps0     = 0x21cu;
static constexpr uint32_t kMsmPwrctlStatus    = 0x240u;
static constexpr uint32_t kMsmPwrctlMask      = 0x244u;
static constexpr uint32_t kMsmPwrctlClear     = 0x248u;
static constexpr uint32_t kMsmPwrctlCtl       = 0x24cu;
static constexpr uint32_t kMsmVendorSpec3     = 0x250u;
static constexpr uint32_t kMsmDllConfig2      = 0x254u;
static constexpr uint32_t kMsmDllConfig3      = 0x258u;
static constexpr uint32_t kMsmDdrConfig       = 0x25cu;
static constexpr uint32_t kMsmVendorSpecFunc2 = 0x260u;  // TB378FC BH201 external feedback clock
static constexpr uint32_t kMsmExtFbClkEn      = 1u << 24;
static constexpr uint32_t kMsmCoreMciVersion  = 0x318u;
static constexpr uint32_t kMsmDllUsrCtl       = 0x388u;

// TB378FC stock DTB qcom,dll-hsr-list = <0x7442c 0x0 0x10 0x90106c0 0x80040868>
static constexpr uint32_t kMsmDllCfgVal       = 0x0007442cu;
static constexpr uint32_t kMsmDllCfg2Val      = 0x00000000u;
static constexpr uint32_t kMsmDllCfg3Val      = 0x00000010u;
static constexpr uint32_t kMsmDllUsrCtlVal    = 0x090106c0u;
static constexpr uint32_t kMsmDdrCfgVal       = 0x80040868u;
static constexpr uint32_t kMsmDllEn           = 1u << 16;
static constexpr uint32_t kMsmDllCkOutEn      = 1u << 18;
static constexpr uint32_t kMsmDllPdn          = 1u << 29;
static constexpr uint32_t kMsmDllRst          = 1u << 30;
static constexpr uint32_t kMsmDllLock         = 1u << 7;   // Verified from stock sdhci-msm.ko msm_init_cm_dll+0x478 (tbnz w0, #7)
static constexpr uint16_t kHc2Vdd180          = 1u << 3;
static constexpr uint16_t kHc2UhsMask         = 0x0007u;
static constexpr uint16_t kHc2UhsSdr50        = 0x0002u;
static constexpr uint16_t kHc2UhsSdr104       = 0x0003u;
static constexpr uint32_t kPrsDatLvlMask      = 0x00f00000u;

static constexpr uint8_t kSdTunePattern[64] = {
    0xff, 0x0f, 0xff, 0x00, 0xff, 0xcc, 0xc3, 0xcc,
    0xc3, 0x3c, 0xcc, 0xff, 0xfe, 0xff, 0xfe, 0xef,
    0xff, 0xdf, 0xff, 0xdd, 0xff, 0xfb, 0xff, 0xfb,
    0xbf, 0xff, 0x7f, 0xff, 0x77, 0xf7, 0xbd, 0xef,
    0xff, 0xf0, 0xff, 0xf0, 0x0f, 0xfc, 0xcc, 0x3c,
    0xcc, 0x33, 0xcc, 0xcf, 0xff, 0xef, 0xff, 0xee,
    0xff, 0xfd, 0xff, 0xfd, 0xdf, 0xff, 0xbf, 0xff,
    0xbb, 0xff, 0xf7, 0xff, 0xf7, 0x7f, 0x7b, 0xde,
};

static constexpr uint8_t kGreyPhaseTable[16] = {
    0, 1, 3, 2, 6, 7, 5, 4, 12, 13, 15, 14, 10, 11, 9, 8
};

static constexpr uint32_t kMsmVendorPorVal    = 0x00000a9cu;
static constexpr uint32_t kMsmClkPwrsave      = 1u << 1;
static constexpr uint32_t kMsmHcMclkSelMask   = 3u << 8;
static constexpr uint32_t kMsmHcMclkSelDflt   = 2u << 8;
static constexpr uint32_t kMsmIoPadPwrSwEn    = 1u << 15;
static constexpr uint32_t kMsmIoPadPwrSw      = 1u << 16;
static constexpr uint32_t kMsmHcSelectInEn    = 1u << 18;
static constexpr uint32_t kMsmHcSelectInMask  = 7u << 19;
static constexpr uint32_t kMsmCanVdd300       = 1u << 25;
static constexpr uint32_t kMsmPwrsaveDll      = 1u << 3;
static constexpr uint32_t kMsmPwrBusOff       = 1u << 0;
static constexpr uint32_t kMsmPwrBusOn        = 1u << 1;
static constexpr uint32_t kMsmPwrIoLow        = 1u << 2;
static constexpr uint32_t kMsmPwrIoHigh       = 1u << 3;
static constexpr uint32_t kMsmPwrIntMask      = 0x0fu;
static constexpr uint32_t kMsmPwrBusSuccess   = 1u << 0;
static constexpr uint32_t kMsmPwrIoSuccess    = 1u << 2;

// cmd-db Parser
static constexpr uint32_t kCmdDbMagic = 0x0c0330dbu;
struct CmdDbRscHdr {
  uint16_t slv_id, header_offset, data_offset, cnt, version, reserved[3];
};
struct CmdDbHeader {
  uint32_t version, magic;
  CmdDbRscHdr header[8];
  uint32_t checksum, reserved;
};
struct CmdDbEntry {
  uint8_t id[8];
  uint32_t priority[2];
  uint32_t addr;
  uint16_t len, offset;
};
static_assert(sizeof(CmdDbHeader) == 144, "CmdDbHeader size mismatch");
static_assert(sizeof(CmdDbEntry) == 24, "CmdDbEntry size mismatch");

inline uint32_t cmdDbLookup(const void *base, size_t size, const char *name) {
  if (!base || !name || size < sizeof(CmdDbHeader)) return 0;
  const auto *bytes = static_cast<const uint8_t *>(base);
  const auto *hdr = reinterpret_cast<const CmdDbHeader *>(bytes);
  if (hdr->magic != kCmdDbMagic) return 0;
  uint8_t key[8] = {};
  for (size_t i = 0; i < 8 && name[i] != '\0'; ++i) key[i] = static_cast<uint8_t>(name[i]);
  const size_t dataBase = sizeof(CmdDbHeader);
  for (size_t s = 0; s < 8; ++s) {
    const CmdDbRscHdr &rsc = hdr->header[s];
    if (rsc.slv_id == 0 || rsc.cnt == 0) continue;
    const size_t entOff = dataBase + rsc.header_offset;
    const size_t entEnd = entOff + static_cast<size_t>(rsc.cnt) * sizeof(CmdDbEntry);
    if (entEnd > size) continue;
    const auto *ents = reinterpret_cast<const CmdDbEntry *>(bytes + entOff);
    for (uint16_t j = 0; j < rsc.cnt; ++j) {
      bool eq = true;
      for (size_t k = 0; k < 8; ++k) {
        if (ents[j].id[k] != key[k]) { eq = false; break; }
      }
      if (eq) return ents[j].addr;
    }
  }
  return 0;
}

// SDHCI R2 CSD / CID Decoders
inline uint32_t r2Bits(const uint32_t r[4], uint32_t hi, uint32_t lo) {
  if (hi < lo || lo < 8 || hi > 127 || (hi - lo + 1) > 32) return 0;
  const uint32_t width = hi - lo + 1;
  const uint32_t shift = lo - 8;
  const uint32_t word = shift >> 5;
  const uint32_t bit = shift & 31u;
  uint64_t val = r[word] >> bit;
  if (bit + width > 32 && word + 1 < 4) val |= static_cast<uint64_t>(r[word + 1]) << (32 - bit);
  const uint64_t mask = (width == 32) ? 0xffffffffULL : ((1ULL << width) - 1ULL);
  return static_cast<uint32_t>(val & mask);
}

inline int decodeCsdSectors(const uint32_t r[4], uint64_t *sectorsOut) {
  if (!sectorsOut) return -1;
  const uint32_t csdStruct = r2Bits(r, 127, 126);
  if (csdStruct == 0) {
    const uint32_t readBlLen = r2Bits(r, 83, 80);
    const uint32_t cSize = r2Bits(r, 73, 62);
    const uint32_t cSizeMult = r2Bits(r, 49, 47);
    if (readBlLen < 9 || readBlLen > 11) return -1;
    *sectorsOut = ((static_cast<uint64_t>(cSize) + 1ULL) << (cSizeMult + 2u + readBlLen)) >> 9;
    return 0;
  }
  if (csdStruct == 1) {
    *sectorsOut = (static_cast<uint64_t>(r2Bits(r, 69, 48)) + 1ULL) * 1024ULL;
    return 1;
  }
  if (csdStruct == 2) {
    *sectorsOut = (static_cast<uint64_t>(r2Bits(r, 75, 48)) + 1ULL) * 1024ULL;
    return 2;
  }
  return -1;
}

inline void decodeCidProduct(const uint32_t r[4], uint8_t *midOut, char pnmOut[6]) {
  if (midOut) *midOut = static_cast<uint8_t>(r2Bits(r, 127, 120));
  if (pnmOut) {
    pnmOut[0] = static_cast<char>(r2Bits(r, 103, 96));
    pnmOut[1] = static_cast<char>(r2Bits(r, 95, 88));
    pnmOut[2] = static_cast<char>(r2Bits(r, 87, 80));
    pnmOut[3] = static_cast<char>(r2Bits(r, 79, 72));
    pnmOut[4] = static_cast<char>(r2Bits(r, 71, 64));
    pnmOut[5] = '\0';
    for (int i = 0; i < 5; ++i) {
      if (pnmOut[i] < 0x20 || pnmOut[i] > 0x7e) pnmOut[i] = '?';
    }
  }
}

enum class WriteStatus : uint8_t { kBusy, kReady, kError };

// SD card-status (R1) errors for write completion. CARD_IS_LOCKED is
// a state bit and WP_ERASE_SKIP refers to erase operations.
inline constexpr WriteStatus classifyWriteStatus(uint32_t r1) {
  constexpr uint32_t kWriteErrorMask =
      (1u << 31) | (1u << 30) | (1u << 29) | (1u << 28) | (1u << 27) | (1u << 26) |  // Address/length/erase sequence/WP
      (1u << 24) | (1u << 23) | (1u << 22) | (1u << 21) | (1u << 20) | (1u << 19) |  // Lock/unlock, CRC, illegal command, ECC, CC, error
      (1u << 16);                                                                  // CSD overwrite
  if (r1 & kWriteErrorMask) return WriteStatus::kError;
  constexpr uint32_t kReadyForData = 1u << 8;
  constexpr uint32_t kStateTran = 4u;
  return (r1 & kReadyForData) && (((r1 >> 9) & 0xfu) == kStateTran)
      ? WriteStatus::kReady : WriteStatus::kBusy;
}

// Pure C++ hotplug / eject / sleep state machine (shared by kernel EldenSdhcDisk and host UBSan/ASan tests).
// Eject & wake re-recognition flow adapted from miaoyu114514-coder/Y700-macOS (BSD-2-Clause-Patent),
// combined with Elden probeLatched zero-idle-power guard and unconditional wake hwQuiesced reset.
enum class PollAction : uint8_t {
  kNone = 0,
  kNotifyRemoved = 1,
  kProbeInsert = 2,
};

struct HotplugState {
  bool cardPresent = false;
  bool userEjected = false;
  bool probeLatched = false;
  bool suspended = false;
  bool hwQuiesced = false;
  bool wasPresentBeforeSleep = false;

  PollAction evaluatePoll(bool cdPresent) {
    if (suspended) return PollAction::kNone;
    if (!cdPresent) {
      userEjected = false;
      probeLatched = false;
      if (cardPresent) {
        cardPresent = false;
        return PollAction::kNotifyRemoved;
      }
      return PollAction::kNone;
    }
    if (!cardPresent && !userEjected && !probeLatched) {
      return PollAction::kProbeInsert;
    }
    return PollAction::kNone;
  }

  void onProbeResult(bool ok) {
    cardPresent = ok;
    probeLatched = !ok;
    if (ok) hwQuiesced = false;
  }

  void onUserEject() {
    userEjected = true;
    cardPresent = false;
    probeLatched = false;
  }

  bool onMidTransferRemoved() {
    const bool wasPresent = cardPresent;
    cardPresent = false;
    userEjected = false;
    probeLatched = false;
    hwQuiesced = false;
    return wasPresent;
  }

  void onSuspend() {
    if (!suspended) {
      suspended = true;
      wasPresentBeforeSleep = cardPresent;
      hwQuiesced = true;
    }
  }

  bool onResumeBegin(bool cdPresent, bool &notifyOfflineOut) {
    notifyOfflineOut = false;
    if (!suspended) return false;
    hwQuiesced = false;
    if (!wasPresentBeforeSleep) {
      if (!cdPresent) {
        userEjected = false;
        probeLatched = false;
      }
      suspended = false;
      return false;
    }
    wasPresentBeforeSleep = false;
    if (!cdPresent) {
      cardPresent = false;
      userEjected = false;
      probeLatched = false;
      suspended = false;
      notifyOfflineOut = true;
      return false;
    }
    return true;
  }

  bool onResumeFinish(bool reinitOk) {
    bool notifyOffline = false;
    if (reinitOk) {
      cardPresent = true;
      hwQuiesced = false;
    } else {
      cardPresent = false;
      probeLatched = true;
      notifyOffline = true;
    }
    suspended = false;
    return notifyOffline;
  }
};

#ifdef KERNEL

struct sm8750_rpmh_cmd { uint32_t addr; uint32_t data; uint32_t wait; };
extern "C" int sm8750_rpmh_write_batch(uint32_t state, const struct sm8750_rpmh_cmd *cmds, uint32_t count);

struct Controller {
  uint32_t mode = kModeDisabled;  // 1=RO, 2=RW
  IOLock *lock = nullptr;
  IOMemoryMap *gccMap = nullptr, *gpll4Map = nullptr, *gpllVoteMap = nullptr, *tlmmSdcc2Map = nullptr, *tlmmCdMap = nullptr, *sdhciMap = nullptr;
  uintptr_t gccBase = 0, gpll4Base = 0, gpllVoteBase = 0, tlmmSdcc2Base = 0, tlmmCdBase = 0, sdhciBase = 0;
  uint8_t *ioBuf = nullptr;
  IOBufferMemoryDescriptor *dmaBufDesc = nullptr, *dmaTblDesc = nullptr;
  uint8_t *dmaBuf = nullptr;
  Adma2Desc64 *dmaTbl = nullptr;
  uint64_t dmaTblPa = 0;
  bool admaEnabled = false, admaVerified = false;
  uint16_t lastTuneMask = 0;
  uint8_t lastBestPhase = 0;
  uint32_t vddAddr = 0, vddIoAddr = 0;

  HotplugState hp;
  bool hwMapped = false, clocksOn = false;
  bool sdhc = false, highSpeed = false;
  volatile uint32_t suspending = 0;
  uint32_t rca = 0, busClockHz = 0, busBits = 1;
  uint64_t totalSectors = 0, ioReads = 0, ioWrites = 0, ioErrors = 0;
  uint16_t hostVer = 0, mbrSig = 0;
  uint32_t mciVer = 0, cdIoLast = 0, lastErr = 0;
  uint8_t cidMid = 0;
  char cidPnm[6] = "SD";
  char productStr[32] = "Legion Y700 TF";
  const char *lastStep = "idle";

  static inline uint64_t nowMs() {
    uint64_t ns = 0;
    absolutetime_to_nanoseconds(mach_absolute_time(), &ns);
    return ns / 1000000ULL;
  }
  static inline uint32_t rd32(uintptr_t b, uint32_t o) {
    uint32_t v = *reinterpret_cast<volatile uint32_t *>(b + o);
    __asm__ volatile("dsb ld" ::: "memory");
    return v;
  }
  static inline uint16_t rd16(uintptr_t b, uint32_t o) {
    uint16_t v = *reinterpret_cast<volatile uint16_t *>(b + o);
    __asm__ volatile("dsb ld" ::: "memory");
    return v;
  }
  static inline uint8_t rd8(uintptr_t b, uint32_t o) {
    uint8_t v = *reinterpret_cast<volatile uint8_t *>(b + o);
    __asm__ volatile("dsb ld" ::: "memory");
    return v;
  }
  static inline void wr32(uintptr_t b, uint32_t o, uint32_t v) {
    __asm__ volatile("dsb st" ::: "memory");
    *reinterpret_cast<volatile uint32_t *>(b + o) = v;
    __asm__ volatile("dsb sy" ::: "memory");
  }
  static inline void wr16(uintptr_t b, uint32_t o, uint16_t v) {
    __asm__ volatile("dsb st" ::: "memory");
    *reinterpret_cast<volatile uint16_t *>(b + o) = v;
    __asm__ volatile("dsb sy" ::: "memory");
  }
  static inline void wr8(uintptr_t b, uint32_t o, uint8_t v) {
    __asm__ volatile("dsb st" ::: "memory");
    *reinterpret_cast<volatile uint8_t *>(b + o) = v;
    __asm__ volatile("dsb sy" ::: "memory");
  }

  static uintptr_t mapRegion(uint64_t phys, uint64_t bytes, IOMemoryMap **keep) {
    IODeviceMemory *m = IODeviceMemory::withRange(phys, bytes);
    if (!m) return 0;
    IOMemoryMap *map = m->map(kIOMapAnywhere | kIOMapInhibitCache);
    m->release();
    if (!map) return 0;
    if (keep) *keep = map;
    return static_cast<uintptr_t>(map->getVirtualAddress());
  }

  bool lookupRegulators() {
    IOMemoryMap *cmdMap = nullptr;
    uintptr_t va = mapRegion(kCmdDbPhys, kCmdDbSize, &cmdMap);
    if (!va) {
      IOLog("ZhiyuSdhc: failed to map cmd-db @ 0x%llx\n", kCmdDbPhys);
      return false;
    }
    const void *base = reinterpret_cast<const void *>(va);
    vddAddr = cmdDbLookup(base, static_cast<size_t>(kCmdDbSize), "ldob9");
    vddIoAddr = 0;  // TB378FC: NEVER touch ldob8 (shared with rear camera analog rail)
    if (cmdMap) cmdMap->release();
    IOLog("ZhiyuSdhc: cmd-db vmmc(ldob9)=0x%x (ldob8 untouched)\n", vddAddr);
    return vddAddr != 0;
  }

  bool setRail(uint32_t addr, uint32_t mv, bool enable) {
    if (!addr) return false;
    if (enable) {
      const sm8750_rpmh_cmd batch[3] = {
          {addr + kVrmRegVoltage, mv, 1u},
          {addr + kVrmRegMode, kVrmModeNpm, 1u},
          {addr + kVrmRegEnable, 1u, 1u},
      };
      const int kr = sm8750_rpmh_write_batch(kRpmhStateActive, batch, 3u);
      if (kr != 0) {
        IOLog("ZhiyuSdhc: rpmh on addr=0x%x kr=%d\n", addr, kr);
        return false;
      }
    } else {
      const sm8750_rpmh_cmd batch[1] = {{addr + kVrmRegEnable, 0u, 1u}};
      const int kr = sm8750_rpmh_write_batch(kRpmhStateActive, batch, 1u);
      if (kr != 0) {
        IOLog("ZhiyuSdhc: rpmh off addr=0x%x kr=%d\n", addr, kr);
        return false;
      }
    }
    return true;
  }

  void powerRailsOn() {
    setRail(vddAddr, kVddMv, true);
    IOSleep(100);  // TB378FC: allow BH201 level-shifter & card rail to stabilize (~100 ms)
    wr32(tlmmSdcc2Base, 0, kTlmmSdcc2On);
    IOSleep(5);
  }

  void powerRailsOff() {
    if (tlmmSdcc2Base) wr32(tlmmSdcc2Base, 0, kTlmmSdcc2Off);
    setRail(vddAddr, kVddMv, false);
    IOSleep(25);
  }

  bool readCardDetectRaw() {
    uint32_t io = rd32(tlmmCdBase, kTlmmGpioInOut);
    cdIoLast = io;
    return (io & 1u) != 0u;
  }

  bool gccEnableGpll4() {
    if (!gpll4Base || !gpllVoteBase) return false;
    uint32_t vote = rd32(gpllVoteBase, kGccGpllVoteOff);
    if ((vote & kGccGpll4VoteBit) == 0) {
      wr32(gpllVoteBase, kGccGpllVoteOff, vote | kGccGpll4VoteBit);
    }
    uint32_t pllMode = 0;
    for (int i = 0; i < 500; ++i) {
      pllMode = rd32(gpll4Base, 0);
      if (pllMode & kGccGpllLockBit) {
        uint32_t lval = rd32(gpll4Base, 0x04);
        uint32_t uctl = rd32(gpll4Base, 0x08);
        uint32_t uctlu = rd32(gpll4Base, 0x0c);
        IOLog("ZhiyuSdhc: GPLL4 LOCKED (mode=0x%08x L=0x%x uctl=0x%08x uctlu=0x%08x vote=0x%08x)\n",
              pllMode, lval, uctl, uctlu, rd32(gpllVoteBase, kGccGpllVoteOff));
        if ((uctl & 1u) == 0) {
          wr32(gpll4Base, 0x08, uctl | 1u);  // enable PLLOUT_MAIN
          IODelay(20);
        }
        return true;
      }
      IODelay(10);
    }
    IOLog("ZhiyuSdhc: GPLL4 lock timeout (mode=0x%08x vote=0x%08x)\n", pllMode, rd32(gpllVoteBase, kGccGpllVoteOff));
    return false;
  }

  bool gccSetAppsClock(const RcgConfig &cfg) {
    if (((cfg.cfg >> 8) & 7u) == 5u) {
      if (!gccEnableGpll4()) return false;
    }
    uint32_t cmd = rd32(gccBase, kGccSdcc2CmdRcgr);
    wr32(gccBase, kGccSdcc2CmdRcgr, cmd | kRcgCmdRootEn);
    if (((cfg.cfg >> 12) & 3u) == 2u) {
      wr32(gccBase, kGccSdcc2M, cfg.m);
      wr32(gccBase, kGccSdcc2N, cfg.n);
      wr32(gccBase, kGccSdcc2D, cfg.d);
    }
    wr32(gccBase, kGccSdcc2CfgRcgr, cfg.cfg);
    wr32(gccBase, kGccSdcc2CmdRcgr, cmd | kRcgCmdRootEn | kRcgCmdUpdate);
    bool ok = false;
    for (int i = 0; i < 1000; ++i) {
      if ((rd32(gccBase, kGccSdcc2CmdRcgr) & kRcgCmdUpdate) == 0) {
        busClockHz = cfg.hz;
        ok = true;
        break;
      }
      IODelay(10);
    }
    wr32(gccBase, kGccSdcc2CmdRcgr, rd32(gccBase, kGccSdcc2CmdRcgr) & ~kRcgCmdRootEn);
    if (!ok) IOLog("ZhiyuSdhc: GCC RCG update timeout (%u Hz)\n", cfg.hz);
    return ok;
  }

  bool gccWaitCbcr(uint32_t off, const char *label) {
    wr32(gccBase, off, rd32(gccBase, off) | kCbcrEnable);
    for (int i = 0; i < 1000; ++i) {
      if ((rd32(gccBase, off) & kCbcrClkOff) == 0) return true;
      IODelay(10);
    }
    IOLog("ZhiyuSdhc: GCC %s CBCR timeout (0x%x)\n", label, rd32(gccBase, off));
    return false;
  }

  void gccDisableClocks() {
    if (!gccBase || !clocksOn) return;
    wr32(gccBase, kGccSdcc2AppsCbcr, rd32(gccBase, kGccSdcc2AppsCbcr) & ~kCbcrEnable);
    wr32(gccBase, kGccSdcc2AhbCbcr, rd32(gccBase, kGccSdcc2AhbCbcr) & ~kCbcrEnable);
    clocksOn = false;
  }

  bool gccResetAndEnableClocks() {
    wr32(gccBase, kGccSdcc2Bcr, 1u);
    IODelay(100);
    wr32(gccBase, kGccSdcc2Bcr, 0u);
    IODelay(100);
    if (!gccWaitCbcr(kGccSdcc2AhbCbcr, "AHB")) return false;
    if (!gccSetAppsClock(kClk400kHz)) return false;
    if (!gccWaitCbcr(kGccSdcc2AppsCbcr, "APPS")) return false;
    clocksOn = true;
    return true;
  }

  uint32_t handlePwrCtl(bool waitForEvent) {
    uint32_t st = rd32(sdhciBase, kMsmPwrctlStatus) & kMsmPwrIntMask;
    if (st == 0 && waitForEvent) {
      for (int i = 0; i < 1000; ++i) {
        st = rd32(sdhciBase, kMsmPwrctlStatus) & kMsmPwrIntMask;
        if (st != 0) break;
        IODelay(10);
      }
    }
    if (!st) return 0;
    for (int i = 0; i < 50; ++i) {
      wr32(sdhciBase, kMsmPwrctlClear, st);
      if ((rd32(sdhciBase, kMsmPwrctlStatus) & st) == 0) break;
      IODelay(10);
    }
    uint32_t ack = 0;
    if (st & (kMsmPwrBusOn | kMsmPwrBusOff)) ack |= kMsmPwrBusSuccess;
    if (st & (kMsmPwrIoHigh | kMsmPwrIoLow)) ack |= kMsmPwrIoSuccess;
    if (ack) wr32(sdhciBase, kMsmPwrctlCtl, ack);
    if (st & kMsmPwrIoLow) {
      uint32_t vs = rd32(sdhciBase, kMsmVendorSpec);
      vs |= (kMsmIoPadPwrSwEn | kMsmIoPadPwrSw);
      wr32(sdhciBase, kMsmVendorSpec, vs);
    } else if (st & kMsmPwrIoHigh) {
      uint32_t vs = rd32(sdhciBase, kMsmVendorSpec);
      vs |= kMsmIoPadPwrSwEn;
      vs &= ~kMsmIoPadPwrSw;
      wr32(sdhciBase, kMsmVendorSpec, vs);
    }
    return st;
  }

  bool sdhciReset(uint8_t mask) {
    wr8(sdhciBase, kRegSoftwareReset, mask);
    for (int i = 0; i < 2000; ++i) {
      handlePwrCtl(false);
      if ((rd8(sdhciBase, kRegSoftwareReset) & mask) == 0) {
        if (mask & kResetAll) handlePwrCtl(false);
        return true;
      }
      IODelay(50);
    }
    IOLog("ZhiyuSdhc: SW reset 0x%x timeout\n", mask);
    return false;
  }

  bool sdhciSetBusClock(const RcgConfig &cfg) {
    wr16(sdhciBase, kRegClockControl, 0);
    IODelay(50);
    if (!gccSetAppsClock(cfg)) return false;
    wr16(sdhciBase, kRegClockControl, kClkIntEn);
    bool stable = false;
    for (int i = 0; i < 2000; ++i) {
      if (rd16(sdhciBase, kRegClockControl) & kClkIntStable) { stable = true; break; }
      IODelay(10);
    }
    if (!stable) {
      IOLog("ZhiyuSdhc: internal clock unstable (0x%x)\n", rd16(sdhciBase, kRegClockControl));
      return false;
    }
    wr16(sdhciBase, kRegClockControl, static_cast<uint16_t>(kClkIntEn | kClkCardEn));
    IODelay(200);
    return true;
  }

  bool sdhciInitHost() {
    wr32(sdhciBase, kMsmVendorSpec, kMsmVendorPorVal);
    uint32_t vs = rd32(sdhciBase, kMsmVendorSpec);
    vs &= ~(kMsmClkPwrsave | kMsmHcMclkSelMask | kMsmHcSelectInEn | kMsmHcSelectInMask | kMsmIoPadPwrSw);
    vs |= (kMsmHcMclkSelDflt | kMsmIoPadPwrSwEn);
    wr32(sdhciBase, kMsmVendorSpec, vs);

    uint32_t vs3 = rd32(sdhciBase, kMsmVendorSpec3);
    vs3 &= ~kMsmPwrsaveDll;
    wr32(sdhciBase, kMsmVendorSpec3, vs3);

    uint32_t caps = rd32(sdhciBase, kRegCapabilities);
    wr32(sdhciBase, kMsmVendorCaps0, caps | kMsmCanVdd300);
    wr32(sdhciBase, kMsmPwrctlMask, 0);
    handlePwrCtl(false);

    if (!sdhciReset(kResetAll)) return false;
    vs = rd32(sdhciBase, kMsmVendorSpec);
    vs &= ~(kMsmClkPwrsave | kMsmHcMclkSelMask | kMsmHcSelectInEn | kMsmHcSelectInMask | kMsmIoPadPwrSw);
    vs |= (kMsmHcMclkSelDflt | kMsmIoPadPwrSwEn);
    wr32(sdhciBase, kMsmVendorSpec, vs);
    uint32_t vsf2 = rd32(sdhciBase, kMsmVendorSpecFunc2);
    vsf2 |= kMsmExtFbClkEn;  // TB378FC BH201 external feedback clock (0x260 bit 24)
    wr32(sdhciBase, kMsmVendorSpecFunc2, vsf2);

    wr32(sdhciBase, kRegIntEnable, kIntStatusEnableAll);
    wr32(sdhciBase, kRegSignalEnable, 0);
    wr32(sdhciBase, kRegIntStatus, 0xffffffffu);
    wr8(sdhciBase, kRegTimeoutControl, 0x0eu);
    wr8(sdhciBase, kRegHostControl, 0);
    wr16(sdhciBase, kRegHostControl2, 0);

    wr8(sdhciBase, kRegPowerControl, static_cast<uint8_t>(kPwr300V | kPwrOn));
    uint32_t pwrSt = handlePwrCtl(true);
    hostVer = rd16(sdhciBase, kRegHostVersion);
    mciVer = rd32(sdhciBase, kMsmCoreMciVersion);
    IOLog("ZhiyuSdhc: host ver=0x%04x mci=0x%08x caps=0x%08x pwrAck=0x%x\n", hostVer, mciVer, caps, pwrSt);
    if (!sdhciSetBusClock(kClk400kHz)) return false;
    IOSleep(5);
    return true;
  }

  bool waitPresentClear(uint32_t mask, uint32_t timeoutMs) {
    const uint64_t deadline = nowMs() + timeoutMs;
    while (true) {
      if ((rd32(sdhciBase, kRegPresentState) & mask) == 0) return true;
      if (nowMs() >= deadline) return false;
      IODelay(10);
    }
  }

  bool sendCmd(uint8_t cmdIdx, uint32_t arg, uint16_t flags, uint32_t resp[4], bool quiet = false) {
    const bool waitBusy = (flags & 0x03u) == kCmdRespShortBusy;
    const uint32_t inhibit = waitBusy ? (kPrsCmdInhibit | kPrsDataInhibit) : kPrsCmdInhibit;
    if (!waitPresentClear(inhibit, 500)) {
      if (!quiet) IOLog("ZhiyuSdhc: CMD%u inhibit timeout\n", cmdIdx);
      sdhciReset(kResetCmd | kResetData);
      return false;
    }
    wr32(sdhciBase, kRegIntStatus, 0xffffffffu);
    wr32(sdhciBase, kRegArgument, arg);
    wr16(sdhciBase, kRegTransferMode, 0);
    wr16(sdhciBase, kRegCommand, static_cast<uint16_t>((uint16_t(cmdIdx) << 8) | (flags & 0xffu)));

    const uint64_t deadline = nowMs() + 500;
    uint32_t st = 0;
    while (true) {
      st = rd32(sdhciBase, kRegIntStatus);
      if (st & (kIntResponse | kIntErrorMask)) break;
      if (nowMs() >= deadline) {
        if (!quiet) IOLog("ZhiyuSdhc: CMD%u timeout (st=0x%x)\n", cmdIdx, st);
        sdhciReset(kResetCmd);
        return false;
      }
      IODelay(5);
    }
    if (st & kIntErrorMask) {
      if (!quiet) IOLog("ZhiyuSdhc: CMD%u err st=0x%x\n", cmdIdx, st);
      wr32(sdhciBase, kRegIntStatus, st);
      sdhciReset(kResetCmd | kResetData);
      return false;
    }
    wr32(sdhciBase, kRegIntStatus, kIntResponse);
    if (resp) {
      resp[0] = rd32(sdhciBase, kRegResponse0 + 0);
      resp[1] = rd32(sdhciBase, kRegResponse0 + 4);
      resp[2] = rd32(sdhciBase, kRegResponse0 + 8);
      resp[3] = rd32(sdhciBase, kRegResponse0 + 12);
    }
    if (waitBusy) {
      const uint64_t bdl = nowMs() + 2000;
      while (true) {
        st = rd32(sdhciBase, kRegIntStatus);
        if (st & kIntErrorMask) {
          wr32(sdhciBase, kRegIntStatus, st);
          sdhciReset(kResetCmd | kResetData);
          return false;
        }
        if (st & kIntDataEnd) { wr32(sdhciBase, kRegIntStatus, kIntDataEnd); break; }
        if (nowMs() >= bdl) { sdhciReset(kResetCmd | kResetData); return false; }
        IODelay(10);
      }
    }
    return true;
  }

  bool sendAppCmd(uint8_t acmdIdx, uint32_t arg, uint16_t flags, uint32_t rcaArg, uint32_t resp[4], bool quiet = false) {
    uint32_t r55[4] = {};
    if (!sendCmd(55, rcaArg, kCmdRespShort | kCmdCrc | kCmdIndex, r55, quiet)) return false;
    return sendCmd(acmdIdx, arg, flags, resp, quiet);
  }

  bool pioTransfer(uint8_t cmdIdx, uint32_t arg, bool isRead, uint16_t blkSize, uint16_t blkCount, uint8_t *buf) {
    if (!isRead && !allowWriteForMode(mode)) return false;
    if (!waitPresentClear(kPrsCmdInhibit | kPrsDataInhibit, 1000)) {
      sdhciReset(kResetCmd | kResetData);
      return false;
    }
    wr32(sdhciBase, kRegIntStatus, 0xffffffffu);
    wr16(sdhciBase, kRegBlockSize, blkSize);
    wr16(sdhciBase, kRegBlockCount, blkCount);
    wr32(sdhciBase, kRegArgument, arg);
    uint16_t xfer = isRead ? kXferRead : 0u;
    if (blkCount > 1) xfer |= (kXferMulti | kXferBlkCntEn);
    wr16(sdhciBase, kRegTransferMode, xfer);
    wr16(sdhciBase, kRegCommand, static_cast<uint16_t>((uint16_t(cmdIdx) << 8) | kCmdRespShort | kCmdCrc | kCmdIndex | kCmdData));

    const uint64_t cmdDl = nowMs() + 500;
    uint32_t st = 0;
    for (uint32_t spin = 0;; ++spin) {
      st = rd32(sdhciBase, kRegIntStatus);
      if (st & (kIntResponse | kIntErrorMask)) break;
      if (spin >= 256u) {
        if (nowMs() >= cmdDl) { sdhciReset(kResetCmd | kResetData); return false; }
        IODelay(1);
      }
    }
    if (st & kIntErrorMask) {
      if (ioErrors < 16) IOLog("ZhiyuSdhc: pio cmd=%u arg=0x%x cnt=%u cmd_err st=0x%x prs=0x%x\n", cmdIdx, arg, blkCount, st, rd32(sdhciBase, kRegPresentState));
      wr32(sdhciBase, kRegIntStatus, st);
      sdhciReset(kResetCmd | kResetData);
      return false;
    }
    wr32(sdhciBase, kRegIntStatus, kIntResponse);

    const uint32_t wordsPerBlock = blkSize / 4u;
    const uint32_t readyInt = isRead ? kIntDataAvail : kIntSpaceAvail;
    const uint32_t readyPrs = isRead ? kPrsDataAvail : kPrsSpaceAvail;
    volatile uint32_t *fifo = reinterpret_cast<volatile uint32_t *>(sdhciBase + kRegBuffer);

    for (uint16_t b = 0; b < blkCount; ++b) {
      const uint64_t blkDl = nowMs() + 1500;
      for (uint32_t spin = 0;; ++spin) {
        st = rd32(sdhciBase, kRegIntStatus);
        if (st & kIntErrorMask) {
          if (ioErrors < 16) IOLog("ZhiyuSdhc: pio cmd=%u arg=0x%x cnt=%u blk=%u data_err st=0x%x prs=0x%x\n", cmdIdx, arg, blkCount, b, st, rd32(sdhciBase, kRegPresentState));
          wr32(sdhciBase, kRegIntStatus, st);
          sdhciReset(kResetCmd | kResetData);
          if (blkCount > 1) sendCmd(12, 0, kCmdRespShortBusy | kCmdCrc | kCmdIndex | kCmdAbort, nullptr, true);
          return false;
        }
        if ((st & readyInt) || (rd32(sdhciBase, kRegPresentState) & readyPrs)) {
          wr32(sdhciBase, kRegIntStatus, readyInt);
          break;
        }
        if (spin >= 256u) {
          if (nowMs() >= blkDl) {
            sdhciReset(kResetCmd | kResetData);
            if (blkCount > 1) sendCmd(12, 0, kCmdRespShortBusy | kCmdCrc | kCmdIndex | kCmdAbort, nullptr, true);
            return false;
          }
          IODelay(1);
        }
      }
      uint8_t *dst = buf + static_cast<size_t>(b) * blkSize;
      const bool aligned4 = (reinterpret_cast<uintptr_t>(dst) & 3u) == 0u;
      if (isRead) {
        if (aligned4) {
          uint32_t *d32 = reinterpret_cast<uint32_t *>(dst);
          uint32_t w = 0;
          for (; w + 8u <= wordsPerBlock; w += 8u) {
            d32[w + 0] = *fifo; d32[w + 1] = *fifo; d32[w + 2] = *fifo; d32[w + 3] = *fifo;
            d32[w + 4] = *fifo; d32[w + 5] = *fifo; d32[w + 6] = *fifo; d32[w + 7] = *fifo;
          }
          for (; w < wordsPerBlock; ++w) d32[w] = *fifo;
        } else {
          for (uint32_t w = 0; w < wordsPerBlock; ++w) {
            uint32_t v = *fifo;
            dst[w * 4 + 0] = static_cast<uint8_t>(v & 0xffu);
            dst[w * 4 + 1] = static_cast<uint8_t>((v >> 8) & 0xffu);
            dst[w * 4 + 2] = static_cast<uint8_t>((v >> 16) & 0xffu);
            dst[w * 4 + 3] = static_cast<uint8_t>((v >> 24) & 0xffu);
          }
        }
      } else {
        if (aligned4) {
          const uint32_t *s32 = reinterpret_cast<const uint32_t *>(dst);
          uint32_t w = 0;
          for (; w + 8u <= wordsPerBlock; w += 8u) {
            *fifo = s32[w + 0]; *fifo = s32[w + 1]; *fifo = s32[w + 2]; *fifo = s32[w + 3];
            *fifo = s32[w + 4]; *fifo = s32[w + 5]; *fifo = s32[w + 6]; *fifo = s32[w + 7];
          }
          for (; w < wordsPerBlock; ++w) *fifo = s32[w];
        } else {
          for (uint32_t w = 0; w < wordsPerBlock; ++w) {
            uint32_t v = uint32_t(dst[w * 4 + 0]) | (uint32_t(dst[w * 4 + 1]) << 8) |
                         (uint32_t(dst[w * 4 + 2]) << 16) | (uint32_t(dst[w * 4 + 3]) << 24);
            *fifo = v;
          }
        }
      }
    }
    __asm__ volatile("dsb sy" ::: "memory");

    const uint64_t endDl = nowMs() + 2500;
    for (uint32_t spin = 0;; ++spin) {
      st = rd32(sdhciBase, kRegIntStatus);
      if (st & kIntErrorMask) {
        if (ioErrors < 16) IOLog("ZhiyuSdhc: pio cmd=%u arg=0x%x cnt=%u end_err st=0x%x prs=0x%x\n", cmdIdx, arg, blkCount, st, rd32(sdhciBase, kRegPresentState));
        wr32(sdhciBase, kRegIntStatus, st);
        sdhciReset(kResetCmd | kResetData);
        if (blkCount > 1) sendCmd(12, 0, kCmdRespShortBusy | kCmdCrc | kCmdIndex | kCmdAbort, nullptr, true);
        return false;
      }
      if (st & kIntDataEnd) { wr32(sdhciBase, kRegIntStatus, kIntDataEnd); break; }
      if (spin >= 256u) {
        if (nowMs() >= endDl) {
          sdhciReset(kResetCmd | kResetData);
          if (blkCount > 1) sendCmd(12, 0, kCmdRespShortBusy | kCmdCrc | kCmdIndex | kCmdAbort, nullptr, true);
          return false;
        }
        IODelay(1);
      }
    }

    if (blkCount > 1) {
      uint32_t r12[4] = {};
      if (!sendCmd(12, 0, kCmdRespShortBusy | kCmdCrc | kCmdIndex | kCmdAbort, r12)) return false;
      // CMD12 may report a write error that the next CMD13 no longer carries.
      if (!isRead && classifyWriteStatus(r12[0]) == WriteStatus::kError) return false;
    }

    if (!isRead) {
      const uint64_t wrDl = nowMs() + 3000;
      for (uint32_t poll = 0;; ++poll) {
        uint32_t r13[4] = {};
        if (!sendCmd(13, rca, kCmdRespShort | kCmdCrc | kCmdIndex, r13)) return false;
        const auto status = classifyWriteStatus(r13[0]);
        if (status == WriteStatus::kError) return false;
        if (status == WriteStatus::kReady) break;
        if (nowMs() >= wrDl) return false;
        IODelay(poll < 32u ? 2u : 10u);
      }
    }
    return true;
  }

  bool initSmmuAndAdma() {
    admaEnabled = false;
    admaVerified = false;
    // 1. Allocate 64-bit addressable scatter-gather DMA buffer (256 KiB) + 4 KiB descriptor table
    if (!dmaBufDesc) {
      dmaBufDesc = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(
          kernel_task, kIODirectionInOut,
          size_t(kMaxChunkBlocks) * kBlockSize, 0xffffffffffffULL);
    }
    if (!dmaTblDesc) {
      dmaTblDesc = IOBufferMemoryDescriptor::inTaskWithPhysicalMask(
          kernel_task, kIODirectionInOut | kIOMemoryPhysicallyContiguous,
          4096u, 0xffffffffffffULL);
    }
    if (!dmaBufDesc || !dmaTblDesc) {
      IOLog("ZhiyuSdhc: ADMA2-64 alloc failed (buf=%p tbl=%p), staying on PIO\n", dmaBufDesc, dmaTblDesc);
      return false;
    }
    if (dmaBufDesc->prepare(kIODirectionInOut) != kIOReturnSuccess ||
        dmaTblDesc->prepare(kIODirectionInOut) != kIOReturnSuccess) {
      IOLog("ZhiyuSdhc: ADMA2-64 prepare failed, staying on PIO\n");
      return false;
    }
    IOByteCount segLen = 0;
    uint64_t tpa = dmaTblDesc->getPhysicalSegment(0, &segLen);
    if (!tpa) {
      IOLog("ZhiyuSdhc: ADMA2-64 tbl PA invalid (0x%llx), staying on PIO\n", tpa);
      return false;
    }
    dmaBuf = static_cast<uint8_t *>(dmaBufDesc->getBytesNoCopy());
    dmaTbl = static_cast<Adma2Desc64 *>(dmaTblDesc->getBytesNoCopy());
    dmaTblPa = tpa;

    // 2. Route SDCC2 SMMU SID 0x540 to bypass context bank
    IOMemoryMap *smmuMap = nullptr;
    uintptr_t smmuBase = mapRegion(kSmmuPhys, kSmmuSize, &smmuMap);
    if (!smmuBase) {
      IOLog("ZhiyuSdhc: ADMA2 SMMU map failed, staying on PIO\n");
      return false;
    }
    auto smmuRd = [smmuBase](uint32_t off) -> uint32_t { return rd32(smmuBase, off); };
    auto smmuWr = [smmuBase](uint32_t off, uint32_t v) { wr32(smmuBase, off, v); };
    sm8750smmu::SmmuPlan p = sm8750smmu::planSmmuStream(kSdcc2SmmuSid, kSmmuSize, smmuRd);
    if (p.error) {
      IOLog("ZhiyuSdhc: ADMA2 SMMU plan failed (%s), staying on PIO\n", p.error);
      smmuMap->release();
      return false;
    }
    const uint64_t deadline = nowMs() + 100u;
    const char *err = sm8750smmu::applySmmuStream(
        p, kSdcc2SmmuSid, smmuRd, smmuWr, [deadline]() { return nowMs() >= deadline; });
    smmuMap->release();
    if (err) {
      IOLog("ZhiyuSdhc: ADMA2-64 SMMU apply failed (%s), staying on PIO\n", err);
      return false;
    }
    admaEnabled = true;
    IOLog("ZhiyuSdhc: ADMA2-64+SMMU ready! sid=0x%x bank=%u tblPA=0x%llx\n",
          kSdcc2SmmuSid, p.bank, dmaTblPa);
    return true;
  }

  static inline void cleanInvRange(const void *ptr, size_t len) {
    uintptr_t a = reinterpret_cast<uintptr_t>(ptr) & ~uintptr_t(63u);
    uintptr_t end = reinterpret_cast<uintptr_t>(ptr) + len;
    for (; a < end; a += 64u) {
      __asm__ volatile("dc civac, %0" :: "r"(a) : "memory");
    }
    __asm__ volatile("dsb sy" ::: "memory");
  }

  bool admaTransfer(uint8_t cmdIdx, uint32_t arg, bool isRead, uint16_t blkSize, uint16_t blkCount, uint8_t *buf) {
    if (!admaEnabled || !blkCount) return false;
    const uint32_t totalBytes = uint32_t(blkSize) * uint32_t(blkCount);
    if (totalBytes > kMaxChunkBlocks * kBlockSize) return false;

    if (!waitPresentClear(kPrsCmdInhibit | kPrsDataInhibit, 500)) {
      sdhciReset(kResetCmd | kResetData);
      return false;
    }
    if (!isRead && buf != dmaBuf) {
      memcpy(dmaBuf, buf, totalBytes);
    }

    // Build scatter-gather 64-bit ADMA2 descriptor chain (12 bytes/desc, max 340 descs/page)
    uint32_t off = 0;
    uint32_t idx = 0;
    while (off < totalBytes) {
      IOByteCount segLen = 0;
      const uint64_t pa = dmaBufDesc->getPhysicalSegment(off, &segLen);
      if (!pa || !segLen || idx >= 330u) return false;
      uint32_t rem = totalBytes - off;
      uint32_t take = (segLen > rem) ? rem : static_cast<uint32_t>(segLen);
      if (take > kAdmaMaxDescBytes) take = kAdmaMaxDescBytes;
      const bool last = (off + take >= totalBytes);
      dmaTbl[idx].attr = static_cast<uint16_t>(kAdmaValid | kAdmaTran | (last ? kAdmaEnd : 0u));
      dmaTbl[idx].len = static_cast<uint16_t>(take);
      dmaTbl[idx].addrLo = static_cast<uint32_t>(pa & 0xffffffffULL);
      dmaTbl[idx].addrHi = static_cast<uint32_t>(pa >> 32);
      off += take;
      ++idx;
    }
    if (isRead && !admaVerified) memset(dmaBuf, 0xa5, totalBytes);
    cleanInvRange(dmaTbl, size_t(idx) * sizeof(Adma2Desc64));
    cleanInvRange(dmaBuf, totalBytes);
    uint16_t hc2 = rd16(sdhciBase, kRegHostControl2);
    wr16(sdhciBase, kRegHostControl2, static_cast<uint16_t>(hc2 | kHc2Hv4En | kHc2Addr64En));
    uint8_t hc1 = rd8(sdhciBase, kRegHostControl);
    hc1 = static_cast<uint8_t>((hc1 & ~kHostCtrlDmaMask) | kHostCtrlDmaAdma2);
    wr8(sdhciBase, kRegHostControl, hc1);
    wr32(sdhciBase, kRegAdmaAddrLo, static_cast<uint32_t>(dmaTblPa & 0xffffffffULL));
    wr32(sdhciBase, kRegAdmaAddrHi, static_cast<uint32_t>(dmaTblPa >> 32));

    wr32(sdhciBase, kRegIntStatus, 0xffffffffu);
    wr16(sdhciBase, kRegBlockSize, static_cast<uint16_t>(blkSize | (7u << 12)));
    wr16(sdhciBase, kRegBlockCount, blkCount);
    wr32(sdhciBase, kRegArgument, arg);

    uint16_t modeReg = kXferBlkCntEn | kXferDmaEn;
    if (isRead) modeReg |= kXferRead;
    if (blkCount > 1) modeReg |= kXferMulti;
    wr16(sdhciBase, kRegTransferMode, modeReg);

    const uint16_t flags = kCmdRespShort | kCmdCrc | kCmdIndex | kCmdData;
    wr16(sdhciBase, kRegCommand, static_cast<uint16_t>((uint16_t(cmdIdx) << 8) | flags));

    // Wait for response
    const uint64_t cmdDl = nowMs() + 500;
    uint32_t st = 0;
    for (uint32_t spin = 0;; ++spin) {
      st = rd32(sdhciBase, kRegIntStatus);
      if (st & kIntErrorMask) {
        if (ioErrors < 16) IOLog("ZhiyuSdhc: adma cmd=%u err st=0x%x adma=0x%x\n", cmdIdx, st, rd32(sdhciBase, kRegAdmaErr));
        wr32(sdhciBase, kRegIntStatus, st);
        sdhciReset(kResetCmd | kResetData);
        if (blkCount > 1) sendCmd(12, 0, kCmdRespShortBusy | kCmdCrc | kCmdIndex | kCmdAbort, nullptr, true);
        return false;
      }
      if (st & kIntResponse) { wr32(sdhciBase, kRegIntStatus, kIntResponse); break; }
      if (spin >= 256u) {
        if (nowMs() >= cmdDl) { sdhciReset(kResetCmd | kResetData); return false; }
        IODelay(1);
      }
    }

    // Wait for DATA_END (DMA completion)
    const uint64_t endDl = nowMs() + 2500;
    for (uint32_t spin = 0;; ++spin) {
      st = rd32(sdhciBase, kRegIntStatus);
      if (st & kIntErrorMask) {
        if (ioErrors < 16) IOLog("ZhiyuSdhc: adma cmd=%u data_err st=0x%x adma=0x%x\n", cmdIdx, st, rd32(sdhciBase, kRegAdmaErr));
        wr32(sdhciBase, kRegIntStatus, st);
        sdhciReset(kResetCmd | kResetData);
        if (blkCount > 1) sendCmd(12, 0, kCmdRespShortBusy | kCmdCrc | kCmdIndex | kCmdAbort, nullptr, true);
        return false;
      }
      if (st & kIntDataEnd) { wr32(sdhciBase, kRegIntStatus, kIntDataEnd); break; }
      if (spin >= 256u) {
        if (nowMs() >= endDl) {
          if (ioErrors < 16) IOLog("ZhiyuSdhc: adma cmd=%u timeout st=0x%x adma=0x%x\n", cmdIdx, st, rd32(sdhciBase, kRegAdmaErr));
          sdhciReset(kResetCmd | kResetData);
          if (blkCount > 1) sendCmd(12, 0, kCmdRespShortBusy | kCmdCrc | kCmdIndex | kCmdAbort, nullptr, true);
          return false;
        }
        IODelay(1);
      }
    }
    if (isRead) {
      cleanInvRange(dmaBuf, totalBytes);
    } else __asm__ volatile("dsb sy" ::: "memory");

    if (blkCount > 1) {
      uint32_t r12[4] = {};
      if (!sendCmd(12, 0, kCmdRespShortBusy | kCmdCrc | kCmdIndex | kCmdAbort, r12)) return false;
      if (!isRead && classifyWriteStatus(r12[0]) == WriteStatus::kError) return false;
    }
    if (!isRead) {
      const uint64_t wrDl = nowMs() + 3000;
      for (uint32_t poll = 0;; ++poll) {
        uint32_t r13[4] = {};
        if (!sendCmd(13, rca, kCmdRespShort | kCmdCrc | kCmdIndex, r13)) return false;
        const auto status = classifyWriteStatus(r13[0]);
        if (status == WriteStatus::kError) return false;
        if (status == WriteStatus::kReady) break;
        if (nowMs() >= wrDl) return false;
        IODelay(poll < 32u ? 2u : 10u);
      }
    } else if (buf != dmaBuf) {
      memcpy(buf, dmaBuf, totalBytes);
    }
    return true;
  }

  bool transferBlocksLocked(uint64_t lba, uint32_t count, bool isRead, uint8_t *buf) {
    if (!count || count > kMaxChunkBlocks) return false;
    if (!isRead && !allowWriteForMode(mode)) return false;
    const uint32_t maxStep = kMaxChunkBlocks;
    uint32_t done = 0;
    while (done < count) {
      const uint32_t step = (count - done > maxStep) ? maxStep : (count - done);
      const uint32_t arg = sdhc ? static_cast<uint32_t>(lba + done) : static_cast<uint32_t>((lba + done) << 9);
      const uint8_t cmdIdx = isRead ? (step > 1 ? 18 : 17) : (step > 1 ? 25 : 24);
      bool ok = false;
      if (admaEnabled && admaVerified) {
        if (admaTransfer(cmdIdx, arg, isRead, kBlockSize, static_cast<uint16_t>(step), buf + size_t(done) * kBlockSize)) {
          ok = true;
        }
      }
      if (!ok) {
        for (int attempt = 0; attempt < 3; ++attempt) {
          if (pioTransfer(cmdIdx, arg, isRead, kBlockSize, static_cast<uint16_t>(step), buf + size_t(done) * kBlockSize)) {
            ok = true;
            break;
          }
          IODelay(1000);
        }
      }
      if (!ok) return false;
      done += step;
    }
    return true;
  }

  bool switchSignalVoltage18V() {
    uint32_t r11[4] = {};
    if (!sendCmd(11, 0, kCmdRespShort | kCmdCrc | kCmdIndex, r11, true)) {
      IOLog("ZhiyuSdhc: CMD11 rejected\n");
      return false;
    }
    // Stop SD clock and wait for DAT[3:0] to be driven low by card
    uint16_t clk = rd16(sdhciBase, kRegClockControl);
    wr16(sdhciBase, kRegClockControl, static_cast<uint16_t>(clk & ~kClkCardEn));
    IOSleep(2);
    uint32_t prsLow = rd32(sdhciBase, kRegPresentState) & kPrsDatLvlMask;
    if (prsLow != 0) {
      IOLog("ZhiyuSdhc: CMD11 DAT not low (prs=0x%x)\n", prsLow);
      return false;
    }
    // Switch host controller to 1.8V signaling + Qualcomm IO_PAD_PWR_SWITCH
    uint16_t hc2 = rd16(sdhciBase, kRegHostControl2);
    wr16(sdhciBase, kRegHostControl2, static_cast<uint16_t>(hc2 | kHc2Vdd180));
    handlePwrCtl(true);
    uint32_t vs = rd32(sdhciBase, kMsmVendorSpec);
    vs |= (kMsmIoPadPwrSwEn | kMsmIoPadPwrSw);
    wr32(sdhciBase, kMsmVendorSpec, vs);
    IOSleep(6);  // Matches stock sdhci_msm_start_signal_voltage_switch 5000..5500 us
    if ((rd16(sdhciBase, kRegHostControl2) & kHc2Vdd180) == 0) {
      IOLog("ZhiyuSdhc: HC2 VDD_180 did not stick\n");
      return false;
    }
    // Re-enable SD clock and verify DAT[3:0] go high
    wr16(sdhciBase, kRegClockControl, static_cast<uint16_t>(clk | kClkIntEn | kClkCardEn));
    IOSleep(2);
    uint32_t prsHigh = rd32(sdhciBase, kRegPresentState) & kPrsDatLvlMask;
    if (prsHigh != kPrsDatLvlMask) {
      IOLog("ZhiyuSdhc: CMD11 DAT not high after 1.8V (prs=0x%x)\n", prsHigh);
      return false;
    }
    if (tlmmSdcc2Base) wr32(tlmmSdcc2Base, 0, kTlmmSdcc2Uhs);
    IOLog("ZhiyuSdhc: CMD11 1.8V signal voltage switch OK\n");
    return true;
  }

  bool msmInitCmDll(uint32_t rateHz) {
    // Exact sequence from stock TB378FC sdhci-msm.ko msm_init_cm_dll:
    // 1. Disable CLK_PWRSAVE during DLL init
    uint32_t vs = rd32(sdhciBase, kMsmVendorSpec);
    uint32_t savedPwrsave = vs & kMsmClkPwrsave;
    wr32(sdhciBase, kMsmVendorSpec, vs & ~kMsmClkPwrsave);

    // 2. Disable DLL clock via DLL_CONFIG_2 bit 21 and clear CK_OUT_EN
    uint32_t cfg = rd32(sdhciBase, kMsmDllConfig) & ~kMsmDllCkOutEn;
    wr32(sdhciBase, kMsmDllConfig, cfg);
    uint32_t cfg2 = rd32(sdhciBase, kMsmDllConfig2) | (1u << 21);
    wr32(sdhciBase, kMsmDllConfig2, cfg2);

    // 3. Assert DLL_RST then DLL_PDN
    cfg = rd32(sdhciBase, kMsmDllConfig) | kMsmDllRst;
    wr32(sdhciBase, kMsmDllConfig, cfg);
    cfg |= kMsmDllPdn;
    wr32(sdhciBase, kMsmDllConfig, cfg);

    // 4. Program stock qcom,dll-hsr-list registers
    wr32(sdhciBase, kMsmDllConfig3, kMsmDllCfg3Val);
    wr32(sdhciBase, kMsmDllUsrCtl,  kMsmDllUsrCtlVal);
    wr32(sdhciBase, kMsmDdrConfig,  kMsmDdrCfgVal);

    // 5. Program MCLK_FREQ in DLL_CONFIG_2 bits [17:10] (exact formula from msm_init_cm_dll+0x1f8)
    // mclk_freq = ceil(rateHz * 4 / 19200000) (or *8 if CK_OUT_EN is set)
    const uint64_t scaled = static_cast<uint64_t>(rateHz) * 4ULL;
    const uint32_t mclkFreq = static_cast<uint32_t>((scaled + 19200000ULL - 1ULL) / 19200000ULL);
    cfg2 = rd32(sdhciBase, kMsmDllConfig2);
    cfg2 = (cfg2 & ~0x0003fc00u) | ((mclkFreq & 0xffu) << 10);
    wr32(sdhciBase, kMsmDllConfig2, cfg2);

    // 6. Write base DLL_CONFIG low 16 bits + wait 60 us
    cfg = rd32(sdhciBase, kMsmDllConfig) | (kMsmDllCfgVal & 0xffffu);
    wr32(sdhciBase, kMsmDllConfig, cfg);
    IODelay(60);

    // 7. Release RST, release PDN, pulse RST, then clear DLL_CLOCK_DISABLE (bit 21)
    cfg = rd32(sdhciBase, kMsmDllConfig) & ~kMsmDllRst;
    wr32(sdhciBase, kMsmDllConfig, cfg);
    cfg = rd32(sdhciBase, kMsmDllConfig) & ~kMsmDllPdn;
    wr32(sdhciBase, kMsmDllConfig, cfg);
    cfg = rd32(sdhciBase, kMsmDllConfig) | kMsmDllRst;
    wr32(sdhciBase, kMsmDllConfig, cfg);
    cfg = rd32(sdhciBase, kMsmDllConfig) & ~kMsmDllRst;
    wr32(sdhciBase, kMsmDllConfig, cfg);

    cfg2 = rd32(sdhciBase, kMsmDllConfig2) & ~(1u << 21);
    wr32(sdhciBase, kMsmDllConfig2, cfg2);

    // 8. Enable DLL_EN (bit 16), wait 50 us, enable CK_OUT_EN (bit 18)
    cfg = rd32(sdhciBase, kMsmDllConfig) | kMsmDllEn;
    wr32(sdhciBase, kMsmDllConfig, cfg);
    IODelay(50);
    cfg = rd32(sdhciBase, kMsmDllConfig) | kMsmDllCkOutEn;
    wr32(sdhciBase, kMsmDllConfig, cfg);

    bool locked = false;
    uint32_t st = 0;
    for (int i = 0; i < 5000; ++i) {
      st = rd32(sdhciBase, kMsmDllStatus);
      if (st & kMsmDllLock) { locked = true; break; }
      IODelay(10);
    }
    if (savedPwrsave) {
      wr32(sdhciBase, kMsmVendorSpec, rd32(sdhciBase, kMsmVendorSpec) | kMsmClkPwrsave);
    }
    if (!locked) {
      IOLog("ZhiyuSdhc: DLL lock timeout (st=0x%x cfg=0x%x cfg2=0x%x cfg3=0x%x usr=0x%x ddr=0x%x mclk=%u)\n",
            st, rd32(sdhciBase, kMsmDllConfig), rd32(sdhciBase, kMsmDllConfig2),
            rd32(sdhciBase, kMsmDllConfig3), rd32(sdhciBase, kMsmDllUsrCtl),
            rd32(sdhciBase, kMsmDdrConfig), mclkFreq);
      return false;
    }
    IOLog("ZhiyuSdhc: DLL LOCKED! (st=0x%x cfg=0x%x cfg2=0x%x mclk=%u)\n",
          st, rd32(sdhciBase, kMsmDllConfig), rd32(sdhciBase, kMsmDllConfig2), mclkFreq);
    vs = rd32(sdhciBase, kMsmVendorSpec);
    vs &= ~kMsmHcSelectInMask;
    vs |= kMsmHcSelectInEn | (4u << 19);  // HC_SELECT_IN = USING_DLL (4)
    wr32(sdhciBase, kMsmVendorSpec, vs);
    uint32_t vsf2 = rd32(sdhciBase, kMsmVendorSpecFunc2);
    vsf2 |= kMsmExtFbClkEn;
    wr32(sdhciBase, kMsmVendorSpecFunc2, vsf2);
    return true;
  }

  bool msmConfigCmDllPhase(uint8_t phase) {
    if (phase > 15u) return false;
    uint32_t cfg = rd32(sdhciBase, kMsmDllConfig);
    cfg = (cfg & ~0x000f0000u) | (0x9u << 16);  // Clear CK_OUT_EN while preserving DLL_EN
    wr32(sdhciBase, kMsmDllConfig, cfg);
    for (int i = 0; i < 50; ++i) {
      if ((rd32(sdhciBase, kMsmDllConfig) & kMsmDllCkOutEn) == 0) break;
      IODelay(5);
    }
    cfg = rd32(sdhciBase, kMsmDllConfig);
    cfg = (cfg & ~0x00f00000u) | (static_cast<uint32_t>(kGreyPhaseTable[phase]) << 20);
    wr32(sdhciBase, kMsmDllConfig, cfg);
    cfg |= kMsmDllCkOutEn;
    wr32(sdhciBase, kMsmDllConfig, cfg);
    for (int i = 0; i < 50; ++i) {
      if (rd32(sdhciBase, kMsmDllConfig) & kMsmDllCkOutEn) break;
      IODelay(5);
    }
    // Exact final step from stock sdhci-msm.ko msm_config_cm_dll_phase+0x184:
    // clear CDR_EXT_EN (bit 19) and set CDR_EN (bit 17) so CMD/DAT CDR locks to the phase.
    cfg = rd32(sdhciBase, kMsmDllConfig);
    cfg = (cfg & ~0x00080000u) | 0x00020000u;
    wr32(sdhciBase, kMsmDllConfig, cfg);
    return true;
  }

  bool runCmd19Tuning() {
    // Match stock sdhci_msm_execute_tuning: disable CLK_PWRSAVE during CMD19 sweep
    uint32_t vs = rd32(sdhciBase, kMsmVendorSpec);
    uint32_t savedPwrsave = vs & kMsmClkPwrsave;
    wr32(sdhciBase, kMsmVendorSpec, vs & ~kMsmClkPwrsave);
    uint16_t passMask = 0;
    alignas(4) uint8_t tuneBuf[64] = {};
    for (uint8_t p = 0; p < 16u; ++p) {
      msmConfigCmDllPhase(p);
      IODelay(10);
      bool ok = pioTransfer(19, 0, true, 64, 1, tuneBuf);
      if (ok && memcmp(tuneBuf, kSdTunePattern, 64) == 0) {
        passMask |= static_cast<uint16_t>(1u << p);
      } else {
        sdhciReset(kResetCmd | kResetData);
      }
    }
    if (!passMask) {
      if (savedPwrsave) wr32(sdhciBase, kMsmVendorSpec, rd32(sdhciBase, kMsmVendorSpec) | kMsmClkPwrsave);
      IOLog("ZhiyuSdhc: CMD19 tuning failed (no passing phases)\n");
      return false;
    }
    // Find longest circular run of passing phases and pick its center
    int bestStart = 0, bestLen = 0;
    for (int start = 0; start < 16; ++start) {
      int len = 0;
      while (len < 16 && (passMask & (1u << ((start + len) & 15)))) ++len;
      if (len > bestLen) { bestLen = len; bestStart = start; }
    }
    uint8_t bestPhase = static_cast<uint8_t>((bestStart + bestLen / 2) & 15);
    msmConfigCmDllPhase(bestPhase);
    sdhciReset(kResetCmd | kResetData);
    if (savedPwrsave) wr32(sdhciBase, kMsmVendorSpec, rd32(sdhciBase, kMsmVendorSpec) | kMsmClkPwrsave);
    IOLog("ZhiyuSdhc: CMD19 tuning PASS mask=0x%04x len=%d bestPhase=%u\n", passMask, bestLen, bestPhase);
    lastTuneMask = passMask;
    lastBestPhase = bestPhase;
    return bestLen >= 2;
  }

  bool initCardAtSpeedLocked(uint32_t targetMhz) {
    hp.cardPresent = false; hp.hwQuiesced = false; sdhc = false; highSpeed = false; rca = 0; totalSectors = 0;
    lastStep = "rails"; lastErr = 0;
    powerRailsOff();
    powerRailsOn();
    lastStep = "gcc";
    if (!gccResetAndEnableClocks()) return false;
    lastStep = "host";
    if (!sdhciInitHost()) return false;

    lastStep = "cmd0";
    if (!sendCmd(0, 0, kCmdRespNone, nullptr)) return false;
    IOSleep(2);

    lastStep = "cmd8";
    uint32_t r8[4] = {};
    const bool v2 = sendCmd(8, 0x000001aau, kCmdRespShort | kCmdCrc | kCmdIndex, r8, true) && ((r8[0] & 0xfffu) == 0x1aau);

    lastStep = "acmd41";
    const bool wantUhs = (targetMhz >= 100u) && v2;
    const uint32_t ocrArg = wantUhs ? 0x41ff8000u : (v2 ? 0x40ff8000u : 0x00ff8000u);
    uint32_t ocr = 0;
    const uint64_t ocrDl = nowMs() + 1500;
    while (true) {
      uint32_t r41[4] = {};
      if (!sendAppCmd(41, ocrArg, kCmdRespShort, 0, r41, true)) {
        if (nowMs() >= ocrDl) { lastErr = rd32(sdhciBase, kRegPresentState); return false; }
        IOSleep(10);
        continue;
      }
      ocr = r41[0];
      if (ocr & (1u << 31)) break;
      if (nowMs() >= ocrDl) { lastErr = ocr; return false; }
      IOSleep(10);
    }
    sdhc = (ocr & (1u << 30)) != 0;
    bool uhs18v = false;
    if (wantUhs && (ocr & (1u << 24))) {
      lastStep = "cmd11";
      uhs18v = switchSignalVoltage18V();
      if (!uhs18v) return false;
    }

    lastStep = "cmd2";
    uint32_t cid[4] = {};
    if (!sendCmd(2, 0, kCmdRespLong | kCmdCrc, cid)) return false;
    decodeCidProduct(cid, &cidMid, cidPnm);

    lastStep = "cmd3";
    uint32_t r3[4] = {};
    if (!sendCmd(3, 0, kCmdRespShort | kCmdCrc | kCmdIndex, r3)) return false;
    rca = r3[0] & 0xffff0000u;

    lastStep = "cmd9";
    uint32_t csd[4] = {};
    if (!sendCmd(9, rca, kCmdRespLong | kCmdCrc, csd)) return false;
    const int csdVer = decodeCsdSectors(csd, &totalSectors);
    if (csdVer < 0 || !totalSectors) { lastErr = csd[3]; return false; }

    lastStep = "cmd7";
    uint32_t r7[4] = {};
    if (!sendCmd(7, rca, kCmdRespShortBusy | kCmdCrc | kCmdIndex, r7)) return false;
    if (!sdhc) {
      lastStep = "cmd16";
      if (!sendCmd(16, kBlockSize, kCmdRespShort | kCmdCrc | kCmdIndex, nullptr)) return false;
    }

    lastStep = "clk25";
    if (!sdhciSetBusClock(kClk25MHz)) return false;

    alignas(4) uint8_t scr[8] = {};
    uint32_t r55[4] = {};
    const bool hasScr = sendCmd(55, rca, kCmdRespShort | kCmdCrc | kCmdIndex, r55) && pioTransfer(51, 0, true, 8, 1, scr);
    const uint8_t sdSpec = hasScr ? (scr[0] & 0x0fu) : 0u;
    const uint8_t busWidths = hasScr ? (scr[1] & 0x0fu) : 0x05u;

    bool fourBit = false;
    if (busWidths & 0x04u) {
      if (sendAppCmd(6, 2u, kCmdRespShort | kCmdCrc | kCmdIndex, rca, nullptr)) {
        wr8(sdhciBase, kRegHostControl, static_cast<uint8_t>(rd8(sdhciBase, kRegHostControl) | kHostCtrl4Bit));
        fourBit = true;
      }
    }

    bool hsOk = false;
    if (uhs18v && fourBit && sdSpec >= 2u && targetMhz >= 100u) {
      const bool trySdr104 = (targetMhz >= 200u);
      const uint32_t modeArg = trySdr104 ? 0x80fffff3u : 0x80fffff2u;
      alignas(4) uint8_t swStatus[64] = {};
      lastStep = "cmd6_uhs";
      if (pioTransfer(6, modeArg, true, 64, 1, swStatus) &&
          ((swStatus[16] & 0x0fu) == (trySdr104 ? 3u : 2u))) {
        uint16_t hc2 = rd16(sdhciBase, kRegHostControl2);
        hc2 = static_cast<uint16_t>((hc2 & ~kHc2UhsMask) | (trySdr104 ? kHc2UhsSdr104 : kHc2UhsSdr50));
        wr16(sdhciBase, kRegHostControl2, hc2);
        lastStep = (targetMhz >= 200u) ? "clk202" : ((targetMhz >= 150u) ? "clk150" : "clk100");
        const RcgConfig &targetClk = (targetMhz >= 200u) ? kClk202MHz : ((targetMhz >= 150u) ? kClk150MHz : kClk100MHz);
        if (sdhciSetBusClock(targetClk) &&
            msmInitCmDll(targetClk.hz) &&
            runCmd19Tuning()) {
          lastStep = "read0_uhs";
          const uint32_t probeBlocks = (totalSectors >= 16u) ? 16u : 1u;
          bool probeOk = false;
          // Try bestPhase first, then test CMD13 health and other passing phases if CMD17/18 times out
          uint32_t r13[4] = {};
          bool c13Ok = sendCmd(13, rca, kCmdRespShort | kCmdCrc | kCmdIndex, r13, true);
          for (int off = 0; off < 16 && !probeOk; ++off) {
            uint8_t cand = static_cast<uint8_t>((lastBestPhase + off) & 15);
            if (!(lastTuneMask & (1u << cand))) continue;
            if (off > 0) {
              msmConfigCmDllPhase(cand);
              sdhciReset(kResetCmd | kResetData);
              IODelay(50);
              uint32_t r13p[4] = {};
              if (!sendCmd(13, rca, kCmdRespShort | kCmdCrc | kCmdIndex, r13p, true)) continue;
            }
            if (admaEnabled) {
              probeOk = admaTransfer(18, 0, true, kBlockSize, static_cast<uint16_t>(probeBlocks), ioBuf);
            } else {
              probeOk = transferBlocksLocked(0, probeBlocks, true, ioBuf);
            }
            if (probeOk && off > 0) {
              IOLog("ZhiyuSdhc: UHS %u MHz recovered on phase=%u!\n", targetMhz, cand);
            }
          }
          (void)c13Ok;
          if (probeOk) {
            hsOk = true;
          }
        }
      }
      if (!hsOk) {
        IOLog("ZhiyuSdhc: UHS %u MHz failed at step=%s, will fallback\n", targetMhz, lastStep);
        return false;
      }
    }

    if (!hsOk) {
      lastStep = "read0";
      const uint32_t probeBlocks = (totalSectors >= 16u) ? 16u : 1u;
      if (!transferBlocksLocked(0, probeBlocks, true, ioBuf)) {
        // Fallback to 1-bit 25 MHz if 4-bit data lines failed
        if (fourBit && sendAppCmd(6, 0u, kCmdRespShort | kCmdCrc | kCmdIndex, rca, nullptr)) {
          wr8(sdhciBase, kRegHostControl, static_cast<uint8_t>(rd8(sdhciBase, kRegHostControl) & ~kHostCtrl4Bit));
          fourBit = false;
          if (transferBlocksLocked(0, 1, true, ioBuf)) goto read0_ok;
        }
        return false;
      }
    }
read0_ok:

    mbrSig = static_cast<uint16_t>(ioBuf[510]) | (static_cast<uint16_t>(ioBuf[511]) << 8);
    // One-time byte-for-byte self-check comparing ADMA2 hardware DMA read vs PIO read
    if (admaEnabled && totalSectors >= 16u) {
      uint8_t pioCmp[512] = {};
      uint8_t dmaCmp[512] = {};
      const bool pOk = pioTransfer(17, 0, true, kBlockSize, 1, pioCmp);
      const bool dOk = pOk && admaTransfer(17, 0, true, kBlockSize, 1, dmaCmp);
      const bool eq = dOk && (memcmp(pioCmp, dmaCmp, 512) == 0);
      if (eq) {
        admaVerified = true;
        memcpy(ioBuf, dmaCmp, 512);
        IOLog("ZhiyuSdhc: ADMA2 self-test PASSED (byte-identical to PIO)\n");
      } else {
        admaVerified = false;
        IOLog("ZhiyuSdhc: ADMA2 self-test FAILED (pOk=%d dOk=%d pio[0..3]=%02x%02x%02x%02x dma[0..3]=%02x%02x%02x%02x pioSig=%02x%02x dmaSig=%02x%02x), falling back to PIO\n",
              pOk ? 1 : 0, dOk ? 1 : 0,
              pioCmp[0], pioCmp[1], pioCmp[2], pioCmp[3],
              dmaCmp[0], dmaCmp[1], dmaCmp[2], dmaCmp[3],
              pioCmp[510], pioCmp[511], dmaCmp[510], dmaCmp[511]);
        wr8(sdhciBase, kRegHostControl, static_cast<uint8_t>(rd8(sdhciBase, kRegHostControl) & ~kHostCtrlDmaMask));
        wr16(sdhciBase, kRegHostControl2, static_cast<uint16_t>(rd16(sdhciBase, kRegHostControl2) & ~(kHc2Hv4En | kHc2Addr64En)));
        if (pOk) memcpy(ioBuf, pioCmp, 512);
        else pioTransfer(17, 0, true, kBlockSize, 1, ioBuf);
      }
    }
    busBits = fourBit ? 4u : 1u;
    highSpeed = hsOk;
    hp.cardPresent = true;
    hp.hwQuiesced = false;
    lastStep = "ok";
    lastErr = 0;
    snprintf(productStr, sizeof(productStr), "Xiaoxin GT13 TF %.5s", cidPnm);
    IOLog("ZhiyuSdhc: READY mode=%s%s mid=0x%02x pnm=%s %s sectors=%llu (%llu MiB) %u-bit %u.%u MHz%s mbr=0x%04x\n",
          allowWriteForMode(mode) ? "rw" : "ro", admaVerified ? " ADMA2" : " PIO",
          cidMid, cidPnm, sdhc ? "SDHC/XC" : "SDSC",
          totalSectors, (totalSectors * 512ULL) >> 20, busBits,
          busClockHz / 1000000u, (busClockHz % 1000000u) / 100000u,
          highSpeed ? (busClockHz >= 200000000u ? " SDR104" : (busClockHz >= 150000000u ? " SDR104-150" : " SDR50")) : "", mbrSig);
    return true;
  }

  bool initCardLocked() {
    if (initCardAtSpeedLocked(202u)) return true;
    if (initCardAtSpeedLocked(150u)) return true;
    if (initCardAtSpeedLocked(100u)) return true;
    return initCardAtSpeedLocked(25u);
  }

  void powerDownCardLocked() {
    if (hwMapped) {
      if (clocksOn) {
        wr16(sdhciBase, kRegClockControl, 0);
        wr8(sdhciBase, kRegPowerControl, 0);
        handlePwrCtl(false);
      }
      gccDisableClocks();
      powerRailsOff();
    }
    hp.hwQuiesced = false;
    hp.cardPresent = false;
    highSpeed = false;
    rca = 0;
    totalSectors = 0;
    busClockHz = 0;
  }

  void quiesceForSleepLocked() {
    if (!hwMapped || hp.hwQuiesced) return;
    if (clocksOn) {
      wr16(sdhciBase, kRegClockControl, 0);
      wr8(sdhciBase, kRegPowerControl, 0);
      handlePwrCtl(false);
    }
    gccDisableClocks();
    powerRailsOff();
    hp.hwQuiesced = true;
  }

  bool initHw(uint32_t runMode) {
    mode = runMode;
    lock = IOLockAlloc();
    ioBuf = static_cast<uint8_t *>(IOMallocAligned(size_t(kMaxChunkBlocks) * kBlockSize, 4096));
    if (!lock || !ioBuf) return false;
    memset(ioBuf, 0, size_t(kMaxChunkBlocks) * kBlockSize);
    if (!lookupRegulators()) return false;
    gccBase = mapRegion(kGccSdcc2Phys, kGccSdcc2Size, &gccMap);
    gpll4Base = mapRegion(kGccGpll4ModePhys, kTlmmPageSize, &gpll4Map);
    gpllVoteBase = mapRegion(kGccGpllVotePhys, kTlmmPageSize, &gpllVoteMap);
    tlmmSdcc2Base = mapRegion(kTlmmSdcc2Phys, kTlmmPageSize, &tlmmSdcc2Map);
    tlmmCdBase = mapRegion(kTlmmCdGpioPhys, kTlmmPageSize, &tlmmCdMap);
    sdhciBase = mapRegion(kSdhciPhys, kSdhciSize, &sdhciMap);
    if (!gccBase || !tlmmSdcc2Base || !tlmmCdBase || !sdhciBase) {
      IOLog("ZhiyuSdhc: MMIO map failed\n");
      return false;
    }
    wr32(tlmmCdBase, kTlmmGpioCfg, kTlmmCdCfgInputPu);
    IODelay(200);
    hwMapped = true;
    initSmmuAndAdma();
    const bool cd = readCardDetectRaw();
    IOLog("ZhiyuSdhc: TB378FC SDCC2 ready (mode=%s, gpio55_cd=%d, io=0x%x)\n",
          allowWriteForMode(mode) ? "rw" : "ro", cd ? 1 : 0, cdIoLast);
    if (cd) {
      IOLockLock(lock);
      bool ok = initCardLocked();
      if (!ok) {
        IOLog("ZhiyuSdhc: initial probe failed (step=%s err=0x%x), retrying after 120ms...\n", lastStep, lastErr);
        powerDownCardLocked();
        IOSleep(120);
        ok = initCardLocked();
      }
      if (!ok) {
        IOLog("ZhiyuSdhc: initial card probe failed after retry at step=%s err=0x%x\n", lastStep, lastErr);
        powerDownCardLocked();
      }
      IOLockUnlock(lock);
    }
    return true;
  }

  void teardown() {
    if (lock) {
      IOLockLock(lock);
      powerDownCardLocked();
      IOLockUnlock(lock);
    }
    if (sdhciMap) { sdhciMap->release(); sdhciMap = nullptr; sdhciBase = 0; }
    if (tlmmCdMap) { tlmmCdMap->release(); tlmmCdMap = nullptr; tlmmCdBase = 0; }
    if (tlmmSdcc2Map) { tlmmSdcc2Map->release(); tlmmSdcc2Map = nullptr; tlmmSdcc2Base = 0; }
    if (gpllVoteMap) { gpllVoteMap->release(); gpllVoteMap = nullptr; gpllVoteBase = 0; }
    if (gpll4Map) { gpll4Map->release(); gpll4Map = nullptr; gpll4Base = 0; }
    if (gccMap) { gccMap->release(); gccMap = nullptr; gccBase = 0; }
    if (dmaTblDesc) { dmaTblDesc->release(); dmaTblDesc = nullptr; dmaTbl = nullptr; dmaTblPa = 0; }
    if (dmaBufDesc) { dmaBufDesc->release(); dmaBufDesc = nullptr; dmaBuf = nullptr; }
    if (ioBuf) { IOFreeAligned(ioBuf, size_t(kMaxChunkBlocks) * kBlockSize); ioBuf = nullptr; }
    if (lock) { IOLockFree(lock); lock = nullptr; }
    hwMapped = false;
  }
};

#endif  // KERNEL
}  // namespace elden_sdhc

#endif  // ELDEN_SDHC_H
