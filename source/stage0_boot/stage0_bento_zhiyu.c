/* SPDX-License-Identifier: BSD-2-Clause-Patent */
/*
 * stage0_bento_zhiyu.c - Ultra-crisp Crextio Warm-Gold Bento Dual-Boot Menu (Stage 0)
 * for Lenovo Xiaoxin Pad Pro GT 13 (TB378FC / SM8750P).
 *
 * Blits pre-rendered 1752x1095 RGB565 Retina UI frames (2x2 -> 3504x2190 XRGB8888)
 * with live charcoal+gold capsule countdown progress bar.
 * Pure .text, ZERO relocations, read-only SPMI v7 button polling.
 */

#include <stdint.h>
#include <stddef.h>

typedef uint8_t  u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;

#define FB_WIDTH   3504u
#define FB_HEIGHT  2190u
#define SRC_W      1752u
#define SRC_H      1095u
#define STAGE0_META_BYTES 208u

struct stage0_meta {
    char magic[16];            /*   0: "ZHIYU-BENTO-V1\0\0" */
    u64  stage0_offset;        /*  16: _start offset from arm64 Image base */
    u32  orig_code1;           /*  24: Android kernel original code1 branch */
    u32  reserved_pad;         /*  28: 0 */
    u64  macos_offset;         /*  32: 2 MiB-aligned zhiyu-xnu-shim offset */
    u64  spmi_core;            /*  40: 0x0c400000 */
    u64  spmi_cnfg;            /*  48: 0x0c42d000 */
    u64  spmi_obsv;            /*  56: 0x0c440000 */
    u64  fb_base;              /*  64: 0xfc800000 */
    u64  img_mac_offset;       /*  72: RGB565 frame (macOS selected) offset from Image base */
    u64  img_and_offset;       /*  80: RGB565 frame (Android selected) offset from Image base */
    u16  pon_ppid;             /*  88: 0x013 */
    u16  gpio_ppid;            /*  90: 0x18d */
    u8   pon_power_bit;        /*  92: 0x80 */
    u8   pon_vol_down_bit;     /*  93: 0x40 */
    u8   gpio_vol_up_bit;      /*  94: 0x01 */
    u8   default_os;           /*  95: 1 = macOS, 0 = Android */
    char charger_args[64];     /*  96 */
    char recovery_args[48];    /* 160 */
};

typedef char meta_sz_chk[(sizeof(struct stage0_meta) == STAGE0_META_BYTES) ? 1 : -1];
typedef char meta_o16[(__builtin_offsetof(struct stage0_meta, stage0_offset) == 16u) ? 1 : -1];
typedef char meta_o24[(__builtin_offsetof(struct stage0_meta, orig_code1) == 24u) ? 1 : -1];
typedef char meta_o32[(__builtin_offsetof(struct stage0_meta, macos_offset) == 32u) ? 1 : -1];

__asm__(
    ".section .text,\"ax\",%progbits\n"
    ".p2align 2\n"
    "_start:\n"
    "   mov  x19, x0\n"
    "   mov  x20, x1\n"
    "   mov  x21, x2\n"
    "   mov  x22, x3\n"
    "   mov  x23, sp\n"
    "   mrs  x24, daif\n"
    "   msr  daifset, #15\n"
    "   adr  x25, _start\n"
    "   adr  x26, stage0_meta\n"
    "   ldr  x9, [x26, #16]\n"
    "   sub  x25, x25, x9\n"     /* x25 = arm64 Image base */
    "   adr  x9, stage0_stack_end\n"
    "   mov  sp, x9\n"
    "   mov  x0, x19\n"
    "   mov  x1, x26\n"
    "   mov  x2, x25\n"          /* pass image_base as 3rd arg */
    "   bl   stage0_main\n"      /* 0 = Android, 1 = macOS */
    "   cbz  w0, .L_android\n"
    ".L_macos:\n"
    "   ldr  x9, [x26, #32]\n"
    "   add  x9, x25, x9\n"
    "   b    .L_jump\n"
    ".L_android:\n"
    "   ldr  w8, [x26, #24]\n"
    "   cbz  w8, .L_macos\n"
    "   sbfx x8, x8, #0, #26\n"
    "   add  x9, x25, #4\n"
    "   add  x9, x9, x8, lsl #2\n"
    ".L_jump:\n"
    "   mov  sp, x23\n"
    "   mov  x0, x19\n"
    "   mov  x1, x20\n"
    "   mov  x2, x21\n"
    "   mov  x3, x22\n"
    "   msr  daif, x24\n"
    "   isb\n"
    "   br   x9\n"
    ".p2align 4\n"
    "stage0_meta:\n"
    "   .ascii \"ZHIYU-BENTO-V1\\0\\0\"\n"
    "   .space 192, 0\n"
    ".p2align 4\n"
    "stage0_stack:\n"
    "   .space 4096, 0\n"
    "stage0_stack_end:\n"
    ".previous\n"
);

/* ---- MMIO & Timer ---- */
static inline u32 rd32(u64 addr) {
    u32 v;
    __asm__ volatile("ldr %w0, [%1]" : "=r"(v) : "r"(addr) : "memory");
    __asm__ volatile("dsb ld" ::: "memory");
    return v;
}

static inline void wr32(u64 addr, u32 v) {
    __asm__ volatile("dsb st" ::: "memory");
    __asm__ volatile("str %w0, [%1]" : : "r"(v), "r"(addr) : "memory");
}

static inline u64 ticks_now(void) {
    u64 v;
    __asm__ volatile("isb\n\tmrs %0, cntvct_el0" : "=r"(v));
    return v;
}

static inline u64 ticks_freq(void) {
    u64 v;
    __asm__ volatile("mrs %0, cntfrq_el0" : "=r"(v));
    return v ? v : 19200000ULL;
}

static void wait_us(u32 us) {
    u64 span = (ticks_freq() / 1000000ULL) * (u64)us + 1ULL;
    u64 t0 = ticks_now();
    while ((ticks_now() - t0) < span) __asm__ volatile("yield");
}

/* ---- SPMI v7 Read-Only Observer ---- */
#define PMIC_ARB_VERSION        0x0000UL
#define PMIC_ARB_FEATURES       0x0004UL
#define PMIC_ARB_MAX_PERIPHS_V7 1024u
#define PMIC_ARB_TIMEOUT_US     1000u
#define PMIC_ARB_CMD            0x00UL
#define PMIC_ARB_STATUS         0x08UL
#define PMIC_ARB_RDATA0         0x18UL
#define PMIC_ARB_STATUS_DONE    0x01u
#define PMIC_ARB_STATUS_ERRORS  0x0Eu
#define SPMI_CMD_EXT_READL      1u
#define PMIC_INT_RT_STS         0x10u

static int spmi_ready(const struct stage0_meta *m) {
    if (!m->spmi_core || !m->spmi_cnfg || !m->spmi_obsv) return 0;
    u32 ver = rd32(m->spmi_core + PMIC_ARB_VERSION);
    u32 cnt = rd32(m->spmi_core + PMIC_ARB_FEATURES) & 0x7FFu;
    return (ver >> 28) == 7u && cnt > 0u && cnt <= PMIC_ARB_MAX_PERIPHS_V7;
}

static int spmi_find(const struct stage0_meta *m, u16 ppid) {
    int apid = -1;
    u32 best_owner = 0xFFu;
    if (!ppid) return -1;
    u32 cnt = rd32(m->spmi_core + PMIC_ARB_FEATURES) & 0x7FFu;
    for (u32 i = 0u; i < cnt; ++i) {
        u32 e = rd32(m->spmi_core + 0x2000UL + 4UL * i);
        if (!e || ((e >> 8) & 0xFFFu) != ppid) continue;
        u32 own = rd32(m->spmi_cnfg + 4UL * i) & 0x7u;
        if (apid < 0 || (own == 0u && best_owner != 0u)) {
            apid = (int)i;
            best_owner = own;
        }
    }
    return apid;
}

static int spmi_read8(const struct stage0_meta *m, int apid, u8 reg, u8 *out) {
    if (apid < 0) return -1;
    u64 ch = m->spmi_obsv + 0x20UL * (u32)apid;
    wr32(ch + PMIC_ARB_CMD, (SPMI_CMD_EXT_READL << 27) | ((u32)reg << 4));
    __asm__ volatile("dsb sy" ::: "memory");
    u32 left = PMIC_ARB_TIMEOUT_US;
    for (;;) {
        u32 st = rd32(ch + PMIC_ARB_STATUS);
        if (st & PMIC_ARB_STATUS_DONE) {
            if (st & PMIC_ARB_STATUS_ERRORS) return -1;
            *out = (u8)(rd32(ch + PMIC_ARB_RDATA0) & 0xFFu);
            return 0;
        }
        if (!left--) return -2;
        wait_us(1u);
    }
}

#define KEY_PWR  1u
#define KEY_VOLU 2u
#define KEY_VOLD 4u

static u32 poll_keys(const struct stage0_meta *m, int pon_apid, int gpio_apid) {
    u32 k = 0u;
    u8 v = 0u;
    if (pon_apid >= 0 && spmi_read8(m, pon_apid, PMIC_INT_RT_STS, &v) == 0) {
        if (v & m->pon_power_bit)    k |= KEY_PWR;
        if (v & m->pon_vol_down_bit) k |= KEY_VOLD;
    }
    if (gpio_apid >= 0 && spmi_read8(m, gpio_apid, PMIC_INT_RT_STS, &v) == 0) {
        if (!(v & m->gpio_vol_up_bit)) k |= KEY_VOLU;
    }
    return k;
}

/* ---- Minimal FDT /chosen/bootargs check ---- */
static u32 be32(const u8 *p) {
    return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | (u32)p[3];
}

static int str_has(const char *hay, u32 hlen, const char *ndl) {
    if (!ndl[0]) return 0;
    u32 nlen = 0u;
    while (ndl[nlen]) ++nlen;
    if (nlen > hlen) return 0;
    for (u32 i = 0u; i + nlen <= hlen; ++i) {
        u32 j = 0u;
        while (j < nlen && hay[i + j] == ndl[j]) ++j;
        if (j == nlen) return 1;
    }
    return 0;
}

static int fdt_wants_android(const u8 *fdt, const struct stage0_meta *m) {
    if (!fdt || be32(fdt) != 0xd00dfeedU) return 0;
    u32 tsz = be32(fdt + 4u);
    if (tsz < 40u || tsz > 4u * 1024u * 1024u) return 0;
    u32 os = be32(fdt + 8u), ostr = be32(fdt + 12u), ssz = be32(fdt + 36u);
    if (os + ssz > tsz || ostr >= tsz) return 0;
    u32 p = os, end = os + ssz;
    int depth = 0, in_ch = 0;
    while (p + 4u <= end) {
        u32 tok = be32(fdt + p); p += 4u;
        if (tok == 1u) {
            const char *nm = (const char *)(fdt + p);
            u32 ln = 0u;
            while (p + ln < end && nm[ln]) ++ln;
            if (depth == 1 && ln == 6u && nm[0]=='c' && nm[1]=='h' && nm[2]=='o' &&
                nm[3]=='s' && nm[4]=='e' && nm[5]=='n') in_ch = 1;
            ++depth;
            p = (p + ln + 4u) & ~3u;
        } else if (tok == 2u) {
            if (depth == 2 && in_ch) in_ch = 0;
            if (depth > 0) --depth;
        } else if (tok == 3u) {
            if (p + 8u > end) break;
            u32 pl = be32(fdt + p), no = be32(fdt + p + 4u);
            p += 8u;
            if (p + pl > end) break;
            if (in_ch && ostr + no + 9u <= tsz) {
                const char *pn = (const char *)(fdt + ostr + no);
                if (pn[0]=='b' && pn[1]=='o' && pn[2]=='o' && pn[3]=='t' &&
                    pn[4]=='a' && pn[5]=='r' && pn[6]=='g' && pn[7]=='s' && pn[8]=='\0') {
                    const char *val = (const char *)(fdt + p);
                    if (str_has(val, pl, m->charger_args) || str_has(val, pl, m->recovery_args))
                        return 1;
                }
            }
            p = (p + pl + 3u) & ~3u;
        } else if (tok == 9u) {
            break;
        } else if (tok != 4u) {
            break;
        }
    }
    return 0;
}

/* Partial 2x2 RGB565 -> XRGB8888 Blitter: only redraws the cards region for instant switch */
static void blit_rgb565_2x_rect(volatile u32 *fb, const u16 *src, u32 sx0, u32 sy0, u32 sx1, u32 sy1) {
    for (u32 y = sy0; y < sy1; ++y) {
        const u16 *srow = src + (u64)y * SRC_W;
        volatile u64 *drow0 = (volatile u64 *)(fb + (u64)(y * 2u) * FB_WIDTH);
        volatile u64 *drow1 = (volatile u64 *)(fb + (u64)(y * 2u + 1u) * FB_WIDTH);
        for (u32 x = sx0; x < sx1; ++x) {
            u32 px = srow[x];
            u32 r = ((px >> 11) & 0x1Fu); r = (r << 3) | (r >> 2);
            u32 g = ((px >>  5) & 0x3Fu); g = (g << 2) | (g >> 4);
            u32 b = (px & 0x1Fu);         b = (b << 3) | (b >> 2);
            u32 c = (r << 16) | (g << 8) | b;
            u64 pair = ((u64)c << 32) | (u64)c;
            drow0[x] = pair;
            drow1[x] = pair;
        }
    }
}

/* ---- Ultra-fast 2x2 RGB565 -> XRGB8888 Blitter (uses 64-bit stores for 2x speed!) ---- */
static void blit_rgb565_2x(volatile u32 *fb, const u16 *src) {
    blit_rgb565_2x_rect(fb, src, 0u, 0u, SRC_W, SRC_H);
}

static void fill_rect(volatile u32 *fb, u32 x, u32 y, u32 w, u32 h, u32 color) {
    for (u32 r = 0u; r < h; ++r) {
        volatile u32 *dst = fb + (u64)(y + r) * FB_WIDTH + x;
        for (u32 c = 0u; c < w; ++c) dst[c] = color;
    }
}

static void fill_rrect(volatile u32 *fb, u32 x, u32 y, u32 w, u32 h, u32 rad, u32 color) {
    if (rad * 2u > w) rad = w / 2u;
    if (rad * 2u > h) rad = h / 2u;
    u32 r2 = rad * rad;
    for (u32 dy = 0u; dy < h; ++dy) {
        u32 inset = 0u;
        if (dy < rad) {
            u32 oy = rad - dy;
            while (inset < rad && (rad - inset) * (rad - inset) + oy * oy > r2) ++inset;
        } else if (dy >= h - rad) {
            u32 oy = dy - (h - rad) + 1u;
            while (inset < rad && (rad - inset) * (rad - inset) + oy * oy > r2) ++inset;
        }
        fill_rect(fb, x + inset, y + dy, w - 2u * inset, 1u, color);
    }
}

/* Single-pass zero-flicker anti-seam countdown digit (1..5), 32x48 px centered at (1736, 1326) */
static inline u32 rgb565_to_xrgb(u32 px) {
    u32 r = ((px >> 11) & 0x1Fu); r = (r << 3) | (r >> 2);
    u32 g = ((px >>  5) & 0x3Fu); g = (g << 2) | (g >> 4);
    u32 b = (px & 0x1Fu);         b = (b << 3) | (b >> 2);
    return (r << 16) | (g << 8) | b;
}

static int digit_pixel(u32 d, u32 x, u32 y) {
    /* Sleek 32x48 rounded geometric digits, stroke thickness = 5 px */
    const u32 W = 32u, H = 48u, T = 5u, M = 21u;
    int top = (y < T) && (x >= 2u && x < W - 2u);
    int mid = (y >= M && y < M + T) && (x >= 2u && x < W - 2u);
    int bot = (y >= H - T) && (x >= 2u && x < W - 2u);
    int tl  = (x < T) && (y >= 2u && y < M + T - 1u);
    int tr  = (x >= W - T) && (y >= 2u && y < M + T - 1u);
    int bl  = (x < T) && (y >= M + 1u && y < H - 2u);
    int br  = (x >= W - T) && (y >= M + 1u && y < H - 2u);
    if (d == 1u) return (x >= 14u && x < 19u) || (y >= 3u && y < 8u && x >= 9u && x < 15u);
    if (d == 2u) return top || tr || mid || bl || bot;
    if (d == 3u) return top || tr || mid || br || bot;
    if (d == 4u) return tl || mid || tr || br;
    if (d == 5u) return top || tl || mid || br || bot;
    return 0;
}

static void draw_countdown_digit(volatile u32 *fb, const u16 *bg_src, int sel, u32 sec) {
    if (sec < 1u) sec = 1u;
    if (sec > 5u) sec = 5u;
    const u32 bx = (FB_WIDTH - 32u) / 2u;
    const u32 by = 1392u;
    const u32 fg = sel ? 0x002563EBu : 0x00D97706u;
    for (u32 dy = 0u; dy < 48u; ++dy) {
        u32 py = by + dy;
        volatile u32 *dst = fb + (u64)py * FB_WIDTH + bx;
        const u16 *srow = bg_src + (u64)(py >> 1) * SRC_W;
        for (u32 dx = 0u; dx < 32u; ++dx) {
            u32 px = bx + dx;
            dst[dx] = digit_pixel(sec, dx, dy) ? fg : rgb565_to_xrgb(srow[px >> 1]);
        }
    }
}

static int check_el1_mmu_off(void) {
    u64 el, sctlr;
    __asm__ volatile("mrs %0, CurrentEL" : "=r"(el));
    if (el != 4ULL) return 0;
    __asm__ volatile("mrs %0, sctlr_el1" : "=r"(sctlr));
    return (sctlr & 1ULL) == 0ULL;
}

static __attribute__((used, noinline))
int stage0_main(const void *fdt, const struct stage0_meta *m, u64 img_base) {
    if (!check_el1_mmu_off()) return 0;
    if (fdt_wants_android((const u8 *)fdt, m)) return 0;
    if (!spmi_ready(m)) return (int)m->default_os;

    int pon_apid  = spmi_find(m, m->pon_ppid);
    int gpio_apid = spmi_find(m, m->gpio_ppid);
    int sel = m->default_os ? 1 : 0;

    volatile u32 *fb = (volatile u32 *)(m->fb_base);
    if (!fb || !m->img_mac_offset || !m->img_and_offset) return sel;

    const u16 *img_mac = (const u16 *)(img_base + m->img_mac_offset);
    const u16 *img_and = (const u16 *)(img_base + m->img_and_offset);

    /* Centered compact rounded box (1440x648 px, ~12% of screen) — NEVER full-screen refresh! */
    const u32 box_sx0 = 516u, box_sy0 = 416u, box_sx1 = 1236u, box_sy1 = 740u;
    fill_rrect(fb, box_sx0 * 2u - 4u, box_sy0 * 2u - 4u,
               (box_sx1 - box_sx0) * 2u + 8u, (box_sy1 - box_sy0) * 2u + 8u, 36u, 0x00CBD5E1u);
    blit_rgb565_2x_rect(fb, sel ? img_mac : img_and, box_sx0, box_sy0, box_sx1, box_sy1);

    u64 frq = ticks_freq();
    u64 t_start = ticks_now();
    u64 max_deadline = t_start + frq * 18ULL;
    u32 countdown_ms = 5000u;
    u64 t_deadline = t_start + (frq * countdown_ms) / 1000ULL;

    u32 prev_keys = poll_keys(m, pon_apid, gpio_apid);
    int pwr_armed = !(prev_keys & KEY_PWR);
    u32 last_sec = 0u;

    while (1) {
        u64 now = ticks_now();
        if (now >= t_deadline || now >= max_deadline) break;

        u32 rem_ms = (u32)(((t_deadline - now) * 1000ULL) / frq);
        u32 sec = (rem_ms + 999u) / 1000u;
        if (sec > 5u) sec = 5u;
        if (sec != last_sec) {
            last_sec = sec;
            draw_countdown_digit(fb, sel ? img_mac : img_and, sel, sec);
        }

        u32 cur_keys = poll_keys(m, pon_apid, gpio_apid);
        if (!(cur_keys & KEY_PWR)) pwr_armed = 1;

        u32 vol_edge = (cur_keys & (KEY_VOLU | KEY_VOLD)) & ~prev_keys;
        if (vol_edge) {
            wait_us(15000u);
            if (poll_keys(m, pon_apid, gpio_apid) & (KEY_VOLU | KEY_VOLD)) {
                sel = !sel;
                /* Exact minimal bounding box of the two cards + glow (6.87% of screen -> instant switch!) */
                blit_rgb565_2x_rect(fb, sel ? img_mac : img_and, 536u, 436u, 1200u, 692u);
                t_deadline = ticks_now() + (frq * countdown_ms) / 1000ULL;
                if (t_deadline > max_deadline) t_deadline = max_deadline;
                last_sec = 0u;
            }
        }

        if (pwr_armed && (cur_keys & KEY_PWR) && !(prev_keys & KEY_PWR)) {
            wait_us(15000u);
            if (poll_keys(m, pon_apid, gpio_apid) & KEY_PWR) break;
        }

        prev_keys = cur_keys;
        wait_us(20000u);
    }

    /* Clear only the centered menu box before handing off to OS (no full-screen flash) */
    fill_rect(fb, box_sx0 * 2u - 4u, box_sy0 * 2u - 4u,
              (box_sx1 - box_sx0) * 2u + 8u, (box_sy1 - box_sy0) * 2u + 8u, 0x00000000u);
    return sel;
}
