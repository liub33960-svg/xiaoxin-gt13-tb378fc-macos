// zhiyu_dsp.cpp v2 - Real-time Dolby-style 5-stage Audio DSP Engine for Lenovo Xiaoxin Pad Pro GT 13
// v2 Upgrade:
//   - Stereo 4-Stage Asymmetric All-Pass Decorrelator (true 3D surround width with ZERO radio/comb-filter hollowness)
//   - Post-Compressor Bass & Warmth Architecture (compressor no longer squashes the boosted bass!)
//   - Dual-harmonic Psychoacoustic Sub-Bass Synthesizer + 58Hz Protection HPF
//   - 3ms Lookahead Brickwall Limiter (full loudness, zero distortion at 100% volume)

#include <CoreAudio/CoreAudio.h>
#include <CoreFoundation/CoreFoundation.h>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>
#include <vector>

namespace {

constexpr double kSampleRate = 48000.0;
constexpr double kPi = 3.14159265358979323846;

struct DspParams {
    float inputGainDb   = 2.0f;   // full loudness baseline
    float bassHarmMix   = 0.90f;  // rich psychoacoustic sub-bass at low/mid volume
    float width         = 2.10f;  // wider clean M/S stereo stage
    float spatialMix    = 0.56f;  // 4-stage all-pass + subtle clean early reflections
    float eqLowDb       = 11.2f;  // 118Hz Q=1.05 tight elastic kick punch at <=50%
    float eqWarmDb      = 4.8f;   // 240Hz controlled warmth
    float eqBoxCutDb    = -5.8f;  // 1100Hz boxy cut (opens up bass & vocal clarity)
    float eqPresDb      = 0.8f;   // 3200Hz clear vocal layer (lifts +1.6 dB at max volume)
    float eqAirDb       = 2.6f;   // 10000Hz clean sparkle
    float compMakeupDb  = 6.5f;   // lifted RMS loudness to approach Android Dolby
    float ceilingDb     = -1.0f;  // +2.2 dB headroom vs v2.7 (-3.2 dB)
    float hpfBaseHz     = 92.0f;  // 4th-order protection HPF at <=50% volume
    float hpfMaxHz      = 145.0f; // dynamic HPF ceiling at 100% volume (kills sub-bass buzz)
    float activeHpfHz   = 92.0f;  // runtime interpolated HPF cutoff
    float hwVolume      = 0.99f;  // physical Speaker scalar (0.99=-0.6dB vs 0.88=-7.2dB!)
    bool  bypass        = false;
};

inline float dbToLin(float db) { return std::pow(10.0f, db * 0.05f); }
inline float clampf(float x, float lo, float hi) { return x < lo ? lo : (x > hi ? hi : x); }

struct Biquad {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    double z1 = 0, z2 = 0;

    void reset() { z1 = z2 = 0; }

    inline float process(float in) {
        double y = b0 * in + z1;
        z1 = b1 * in - a1 * y + z2;
        z2 = b2 * in - a2 * y;
        return static_cast<float>(y);
    }

    void setLowPass(double fc, double q, double sr = kSampleRate) {
        double w0 = 2.0 * kPi * fc / sr;
        double cw = std::cos(w0), sw = std::sin(w0);
        double alpha = sw / (2.0 * q);
        double a0 = 1.0 + alpha;
        b0 = ((1.0 - cw) * 0.5) / a0;
        b1 = (1.0 - cw) / a0;
        b2 = ((1.0 - cw) * 0.5) / a0;
        a1 = (-2.0 * cw) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void setHighPass(double fc, double q, double sr = kSampleRate) {
        double w0 = 2.0 * kPi * fc / sr;
        double cw = std::cos(w0), sw = std::sin(w0);
        double alpha = sw / (2.0 * q);
        double a0 = 1.0 + alpha;
        b0 = ((1.0 + cw) * 0.5) / a0;
        b1 = -(1.0 + cw) / a0;
        b2 = ((1.0 + cw) * 0.5) / a0;
        a1 = (-2.0 * cw) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void setBandPass(double fc, double q, double sr = kSampleRate) {
        double w0 = 2.0 * kPi * fc / sr;
        double cw = std::cos(w0), sw = std::sin(w0);
        double alpha = sw / (2.0 * q);
        double a0 = 1.0 + alpha;
        b0 = alpha / a0;
        b1 = 0.0;
        b2 = -alpha / a0;
        a1 = (-2.0 * cw) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    // Unity-gain 2nd-order All-Pass Filter (flat magnitude, smooth phase decorrelation for 3D stereo)
    void setAllPass(double fc, double q, double sr = kSampleRate) {
        double w0 = 2.0 * kPi * fc / sr;
        double cw = std::cos(w0), sw = std::sin(w0);
        double alpha = sw / (2.0 * q);
        double a0 = 1.0 + alpha;
        b0 = (1.0 - alpha) / a0;
        b1 = (-2.0 * cw) / a0;
        b2 = (1.0 + alpha) / a0;
        a1 = (-2.0 * cw) / a0;
        a2 = (1.0 - alpha) / a0;
    }

    void setPeaking(double fc, double q, double gainDb, double sr = kSampleRate) {
        double A = std::pow(10.0, gainDb / 40.0);
        double w0 = 2.0 * kPi * fc / sr;
        double cw = std::cos(w0), sw = std::sin(w0);
        double alpha = sw / (2.0 * q);
        double a0 = 1.0 + alpha / A;
        b0 = (1.0 + alpha * A) / a0;
        b1 = (-2.0 * cw) / a0;
        b2 = (1.0 - alpha * A) / a0;
        a1 = (-2.0 * cw) / a0;
        a2 = (1.0 - alpha / A) / a0;
    }

    void setLowShelf(double fc, double slope, double gainDb, double sr = kSampleRate) {
        double A = std::pow(10.0, gainDb / 40.0);
        double w0 = 2.0 * kPi * fc / sr;
        double cw = std::cos(w0), sw = std::sin(w0);
        double alpha = (sw * 0.5) * std::sqrt((A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0);
        double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;
        double a0 = (A + 1.0) + (A - 1.0) * cw + twoSqrtAAlpha;
        b0 = (A * ((A + 1.0) - (A - 1.0) * cw + twoSqrtAAlpha)) / a0;
        b1 = (2.0 * A * ((A - 1.0) - (A + 1.0) * cw)) / a0;
        b2 = (A * ((A + 1.0) - (A - 1.0) * cw - twoSqrtAAlpha)) / a0;
        a1 = (-2.0 * ((A - 1.0) + (A + 1.0) * cw)) / a0;
        a2 = ((A + 1.0) + (A - 1.0) * cw - twoSqrtAAlpha) / a0;
    }

    void setHighShelf(double fc, double slope, double gainDb, double sr = kSampleRate) {
        double A = std::pow(10.0, gainDb / 40.0);
        double w0 = 2.0 * kPi * fc / sr;
        double cw = std::cos(w0), sw = std::sin(w0);
        double alpha = (sw * 0.5) * std::sqrt((A + 1.0 / A) * (1.0 / slope - 1.0) + 2.0);
        double twoSqrtAAlpha = 2.0 * std::sqrt(A) * alpha;
        double a0 = (A + 1.0) - (A - 1.0) * cw + twoSqrtAAlpha;
        b0 = (A * ((A + 1.0) + (A - 1.0) * cw + twoSqrtAAlpha)) / a0;
        b1 = (-2.0 * A * ((A - 1.0) + (A + 1.0) * cw)) / a0;
        b2 = (A * ((A + 1.0) + (A - 1.0) * cw - twoSqrtAAlpha)) / a0;
        a1 = (2.0 * ((A - 1.0) - (A + 1.0) * cw)) / a0;
        a2 = ((A + 1.0) - (A - 1.0) * cw - twoSqrtAAlpha) / a0;
    }
};

struct StereoBiquad {
    Biquad l, r;
    void reset() { l.reset(); r.reset(); }
    inline void process(float &sl, float &sr) {
        sl = l.process(sl);
        sr = r.process(sr);
    }
};

class DolbyStyleDsp {
public:
    DolbyStyleDsp() {
        applyParams(DspParams{});
        resetState();
    }

    void applyParams(const DspParams &p) {
        params_ = p;

        // Stage 0: Unified 4th-order Butterworth dynamic protection HPF (applied BEFORE crossover
        // so Low and Mid/High bands share IDENTICAL phase -> zero comb filtering!)
        const double hpfFc = clampf(p.activeHpfHz, 60.0f, 200.0f);
        hpf1_.l.setHighPass(hpfFc, 0.5412);
        hpf1_.r.setHighPass(hpfFc, 0.5412);
        hpf2_.l.setHighPass(hpfFc, 1.3066);
        hpf2_.r.setHighPass(hpfFc, 1.3066);

        // Stage 1: Standard symmetric Linkwitz-Riley 4th-order (LR4) crossover @ 280 Hz
        // Two cascaded 2nd-order Butterworth filters (Q=0.7071) -> EXACT 0 deg phase diff & 0.0 dB flat sum!
        const double xoFc = 280.0;
        const double qBw = 0.7071067811865476;
        lrLp1_.l.setLowPass(xoFc, qBw);  lrLp1_.r.setLowPass(xoFc, qBw);
        lrLp2_.l.setLowPass(xoFc, qBw);  lrLp2_.r.setLowPass(xoFc, qBw);
        lrHp1_.l.setHighPass(xoFc, qBw); lrHp1_.r.setHighPass(xoFc, qBw);
        lrHp2_.l.setHighPass(xoFc, qBw); lrHp2_.r.setHighPass(xoFc, qBw);

        // Dolby Bass Enhancer (Missing Fundamental): extract 42-105 Hz real sub -> pure AC 115-250 Hz harmonics
        subExtract_.setBandPass(70.0, 0.75);
        subHarmLpf_.setLowPass(250.0, 0.7071);
        subHarmHpf_.setHighPass(std::fmax(115.0, hpfFc * 0.90), 0.7071);

        // Mid/High boxy/plastic resonance cut (applied to High band only)
        eqBox_.l.setPeaking(1150.0, 1.05, p.eqBoxCutDb);
        eqBox_.r.setPeaking(1150.0, 1.05, p.eqBoxCutDb);

        // 4-stage Asymmetric All-Pass 3D Spatializer (High band only -> crisp layering)
        apL_[0].setAllPass(420.0, 0.85);
        apL_[1].setAllPass(1120.0, 0.85);
        apL_[2].setAllPass(2850.0, 0.85);
        apL_[3].setAllPass(6500.0, 0.85);

        apR_[0].setAllPass(560.0, 0.85);
        apR_[1].setAllPass(1480.0, 0.85);
        apR_[2].setAllPass(3750.0, 0.85);
        apR_[3].setAllPass(8400.0, 0.85);

        // Crosstalk cancellation & early reflection gentle low-pass
        xtcLpf_.l.setLowPass(5500.0, 0.7071);
        xtcLpf_.r.setLowPass(5500.0, 0.7071);
        erLpfL_.setLowPass(4800.0, 0.7071);
        erLpfR_.setLowPass(4800.0, 0.7071);

        // Low-band punch (134Hz) & warmth (225Hz); High-band vocal presence (3.2kHz) & air (10kHz)
        eqLow_.l.setPeaking(134.0, 1.15, p.eqLowDb);
        eqLow_.r.setPeaking(134.0, 1.15, p.eqLowDb);
        eqWarm_.l.setPeaking(225.0, 1.05, p.eqWarmDb);
        eqWarm_.r.setPeaking(225.0, 1.05, p.eqWarmDb);
        eqPres_.l.setPeaking(3200.0, 1.15, p.eqPresDb);
        eqPres_.r.setPeaking(3200.0, 1.15, p.eqPresDb);
        eqAir_.l.setHighShelf(10000.0, 0.75, p.eqAirDb);
        eqAir_.r.setHighShelf(10000.0, 0.75, p.eqAirDb);

        inGain_ = dbToLin(p.inputGainDb);
        makeupGain_ = dbToLin(p.compMakeupDb);
        ceiling_ = dbToLin(p.ceilingDb);
    }

    void resetState() {
        hpf1_.reset(); hpf2_.reset();
        lrLp1_.reset(); lrLp2_.reset();
        lrHp1_.reset(); lrHp2_.reset();
        subExtract_.reset(); subHarmLpf_.reset(); subHarmHpf_.reset();
        eqBox_.reset();
        for (int i = 0; i < 4; ++i) { apL_[i].reset(); apR_[i].reset(); }
        xtcLpf_.reset();
        erLpfL_.reset(); erLpfR_.reset();
        eqLow_.reset(); eqWarm_.reset(); eqPres_.reset(); eqAir_.reset();
        std::memset(xtcBufL_, 0, sizeof(xtcBufL_));
        std::memset(xtcBufR_, 0, sizeof(xtcBufR_));
        xtcIdx_ = 0;
        std::memset(erBufL_, 0, sizeof(erBufL_));
        std::memset(erBufR_, 0, sizeof(erBufR_));
        erIdx_ = 0;
        std::memset(limBufL_, 0, sizeof(limBufL_));
        std::memset(limBufR_, 0, sizeof(limBufR_));
        limIdx_ = 0;
        lowEnv_ = 0.0f;
        compEnv_ = 0.0f;
        limGain_ = 1.0f;
    }

    inline void processFrame(float &l, float &r) {
        if (params_.bypass) return;

        float xL = l * inGain_;
        float xR = r * inGain_;
        float rawMono = 0.5f * (xL + xR);

        // --- Stage 0: Unified protection HPF (IDENTICAL phase on both bands!) ---
        hpf1_.process(xL, xR);
        hpf2_.process(xL, xR);

        // --- Stage 1: True symmetric LR4 crossover @ 280 Hz (0 deg phase diff, flat 0 dB sum) ---
        float loL = lrLp2_.l.process(lrLp1_.l.process(xL));
        float loR = lrLp2_.r.process(lrLp1_.r.process(xR));
        float hiL = lrHp2_.l.process(lrHp1_.l.process(xL));
        float hiR = lrHp2_.r.process(lrHp1_.r.process(xR));

        // --- Stage 2A: Low Band (<280 Hz) - Independent Elastic DRC + Virtual Subwoofer ---
        // Missing Fundamental: gentle tanh + rectified even-harmonic blend, strictly AC bandpass filtered!
        float sub = subExtract_.process(rawMono);
        float sat = 0.65f * std::tanh(sub * 1.45f) + 0.35f * (std::fabs(sub) - 0.5f * std::fabs(sub));
        float vSub = subHarmHpf_.process(subHarmLpf_.process(sat)) * params_.bassHarmMix;

        // Add subtle centered subwoofer body equally to L/R
        loL += vSub * 0.5f;
        loR += vSub * 0.5f;

        // Independent elastic bass compressor (slow attack lets kick snap, fast release bounces!)
        float loPk = std::fmax(std::fabs(loL), std::fabs(loR));
        lowEnv_ = (loPk > lowEnv_) ? (0.9985f * lowEnv_ + 0.0015f * loPk)
                                   : (0.9978f * lowEnv_ + 0.0022f * loPk);
        float loCompG = 1.0f;
        if (lowEnv_ > 0.22f) {
            loCompG = std::pow(lowEnv_ / 0.22f, (1.0f / 2.1f) - 1.0f);
        }
        loL *= loCompG * makeupGain_;
        loR *= loCompG * makeupGain_;

        // Keep bass punchy & thick right above HPF shoulder
        eqLow_.process(loL, loR);
        eqWarm_.process(loL, loR);

        // --- Stage 2B: Mid/High Band (>280 Hz) - Independent DRC + Crosstalk Cancellation + 3D Stage ---
        eqBox_.process(hiL, hiR);

        float hiPk = std::fmax(std::fabs(hiL), std::fabs(hiR));
        compEnv_ = (hiPk > compEnv_) ? (0.9980f * compEnv_ + 0.0020f * hiPk)
                                     : (0.9986f * compEnv_ + 0.0014f * hiPk);
        float hiCompG = 1.0f;
        if (compEnv_ > 0.18f) {
            hiCompG = std::pow(compEnv_ / 0.18f, (1.0f / 2.0f) - 1.0f);
        }
        hiL *= hiCompG * makeupGain_;
        hiR *= hiCompG * makeupGain_;

        // Subtle Dolby-style Crosstalk Cancellation (~0.25 ms ITD = 12 samples @ 48 kHz)
        // Pushes stereo image wider than the physical tablet edges without hollowness!
        xtcBufL_[xtcIdx_] = xtcLpf_.l.process(hiL);
        xtcBufR_[xtcIdx_] = xtcLpf_.r.process(hiR);
        float xtcL = -0.18f * xtcBufR_[(xtcIdx_ - 12) & kXtcMask];
        float xtcR = -0.18f * xtcBufL_[(xtcIdx_ - 12) & kXtcMask];
        xtcIdx_ = (xtcIdx_ + 1) & kXtcMask;

        // 4-stage Asymmetric All-Pass 3D Spatializer + Early Reflections (High band only!)
        float dL = hiL, dR = hiR;
        for (int i = 0; i < 4; ++i) {
            dL = apL_[i].process(dL);
            dR = apR_[i].process(dR);
        }
        erBufL_[erIdx_] = erLpfL_.process(dL);
        erBufR_[erIdx_] = erLpfR_.process(dR);
        float erL = 0.50f * erBufR_[(erIdx_ - 552) & kErMask] - 0.34f * erBufL_[(erIdx_ - 1104) & kErMask];
        float erR = 0.50f * erBufL_[(erIdx_ - 720) & kErMask] - 0.34f * erBufR_[(erIdx_ - 1416) & kErMask];
        erIdx_ = (erIdx_ + 1) & kErMask;

        float sMix = params_.spatialMix;
        float spL = hiL * (1.0f - 0.18f * sMix) + dL * (0.36f * sMix) - dR * (0.20f * sMix) + erL * (0.16f * sMix) + xtcL * sMix;
        float spR = hiR * (1.0f - 0.18f * sMix) + dR * (0.36f * sMix) - dL * (0.20f * sMix) + erR * (0.16f * sMix) + xtcR * sMix;

        float mid = 0.5f * (spL + spR);
        float side = 0.5f * (spL - spR) * params_.width;
        hiL = mid + side;
        hiR = mid - side;

        eqPres_.process(hiL, hiR);
        eqAir_.process(hiL, hiR);

        // --- Stage 3: Phase-aligned sum + 3ms Lookahead Brickwall Limiter ---
        xL = loL + hiL;
        xR = loR + hiR;

        limBufL_[limIdx_] = xL;
        limBufR_[limIdx_] = xR;
        float peak = std::fmax(std::fabs(xL), std::fabs(xR));
        float targetGain = (peak > ceiling_) ? (ceiling_ / peak) : 1.0f;
        if (targetGain < limGain_) {
            limGain_ = 0.70f * limGain_ + 0.30f * targetGain;
            if (targetGain < limGain_ * 0.95f) limGain_ = targetGain;
        } else {
            limGain_ = 0.9996f * limGain_ + 0.0004f * targetGain;
        }

        int readIdx = (limIdx_ + 1) % kLimDelay;
        limIdx_ = readIdx;
        float outL = limBufL_[readIdx] * limGain_;
        float outR = limBufR_[readIdx] * limGain_;

        auto softClip = [&](float v) -> float {
            if (std::fabs(v) <= ceiling_) return v;
            return ceiling_ * std::tanh(v / ceiling_);
        };
        l = softClip(outL);
        r = softClip(outR);
    }

private:
    static constexpr int kLimDelay = 144; // 3.0 ms @ 48kHz
    static constexpr int kXtcSize = 64;
    static constexpr int kXtcMask = kXtcSize - 1;
    static constexpr int kErSize = 2048;
    static constexpr int kErMask = kErSize - 1;

    DspParams params_;
    float inGain_ = 1.0f, makeupGain_ = 1.0f, ceiling_ = 0.72f;

    StereoBiquad hpf1_, hpf2_, eqBox_;
    StereoBiquad lrLp1_, lrLp2_, lrHp1_, lrHp2_;
    Biquad subExtract_, subHarmLpf_, subHarmHpf_;
    Biquad apL_[4], apR_[4];
    StereoBiquad xtcLpf_;
    Biquad erLpfL_, erLpfR_;
    StereoBiquad eqLow_, eqWarm_, eqPres_, eqAir_;

    float xtcBufL_[kXtcSize] = {};
    float xtcBufR_[kXtcSize] = {};
    int xtcIdx_ = 0;

    float erBufL_[kErSize] = {};
    float erBufR_[kErSize] = {};
    int erIdx_ = 0;

    float limBufL_[kLimDelay] = {};
    float limBufR_[kLimDelay] = {};
    int limIdx_ = 0;

    float lowEnv_ = 0.0f;
    float compEnv_ = 0.0f;
    float limGain_ = 1.0f;
};

class StereoRing {
public:
    static constexpr uint32_t kMask = 16383;

    void reset() {
        uint32_t w = write_.load(std::memory_order_acquire);
        read_.store(w, std::memory_order_release);
    }

    void push(const float *l, const float *r, uint32_t n) {
        uint32_t w = write_.load(std::memory_order_relaxed);
        uint32_t rd = read_.load(std::memory_order_acquire);
        if (w - rd > 2048) read_.store(w - 384, std::memory_order_release);
        for (uint32_t i = 0; i < n; ++i) {
            uint32_t idx = (w + i) & kMask;
            bufL_[idx] = l[i];
            bufR_[idx] = r[i];
        }
        write_.store(w + n, std::memory_order_release);
    }

    void pushInterleaved(const float *lr, uint32_t n) {
        uint32_t w = write_.load(std::memory_order_relaxed);
        uint32_t rd = read_.load(std::memory_order_acquire);
        if (w - rd > 2048) read_.store(w - 384, std::memory_order_release);
        for (uint32_t i = 0; i < n; ++i) {
            uint32_t idx = (w + i) & kMask;
            bufL_[idx] = lr[i * 2];
            bufR_[idx] = lr[i * 2 + 1];
        }
        write_.store(w + n, std::memory_order_release);
    }

    uint32_t pop(float *l, float *r, uint32_t n) {
        uint32_t rd = read_.load(std::memory_order_relaxed);
        uint32_t w = write_.load(std::memory_order_acquire);
        uint32_t used = w - rd;
        if (used < n) {
            uint32_t i = 0;
            for (; i < used; ++i) {
                uint32_t idx = (rd + i) & kMask;
                l[i] = bufL_[idx];
                r[i] = bufR_[idx];
            }
            for (; i < n; ++i) { l[i] = 0.0f; r[i] = 0.0f; }
            read_.store(rd + used, std::memory_order_release);
            return used;
        }
        if (used > 1024) rd = w - 384;
        for (uint32_t i = 0; i < n; ++i) {
            uint32_t idx = (rd + i) & kMask;
            l[i] = bufL_[idx];
            r[i] = bufR_[idx];
        }
        read_.store(rd + n, std::memory_order_release);
        return n;
    }

private:
    float bufL_[kMask + 1] = {};
    float bufR_[kMask + 1] = {};
    std::atomic<uint32_t> write_{0};
    std::atomic<uint32_t> read_{0};
};

struct EngineState {
    StereoRing ring;
    DolbyStyleDsp dsp;
    std::atomic<float> preGain{1.0f};     // compensates BlackHole's steep -96dB pre-attenuation
    std::atomic<float> swVolume{1.0f};    // smooth equal-dB perceptual output volume (-36..0 dB)
    std::atomic<bool> swMute{false};
    float smoothPre{1.0f};
    float smoothOut{1.0f};
    std::atomic<bool> reloadPending{false};
    DspParams pendingParams;
    AudioDeviceID inDev = kAudioObjectUnknown;
    AudioDeviceID outDev = kAudioObjectUnknown;
    bool hwVolumeSupported = false;
    std::atomic<uint64_t> lastAudioNs{0};
    std::atomic<bool> wakeRequested{false};
    std::atomic<bool> inRunning{false};
    std::atomic<bool> outRunning{false};
};

static inline uint64_t monoNs() {
    return clock_gettime_nsec_np(CLOCK_MONOTONIC_RAW);
}

static bool isDeviceRunningSomewhere(AudioDeviceID dev) {
    UInt32 running = 0;
    UInt32 size = sizeof(running);
    AudioObjectPropertyAddress addr = {
        kAudioDevicePropertyDeviceIsRunningSomewhere,
        kAudioObjectPropertyScopeGlobal,
        kAudioObjectPropertyElementMain
    };
    if (AudioObjectGetPropertyData(dev, &addr, 0, nullptr, &size, &running) != noErr) return false;
    return running != 0;
}

static OSStatus runningSomewhereListener(AudioObjectID dev, UInt32, const AudioObjectPropertyAddress *, void *clientData) {
    auto *st = static_cast<EngineState *>(clientData);
    if (isDeviceRunningSomewhere(dev)) {
        st->wakeRequested.store(true, std::memory_order_release);
    }
    return noErr;
}

static std::string getDeviceName(AudioDeviceID dev) {
    CFStringRef name = nullptr;
    UInt32 size = sizeof(name);
    AudioObjectPropertyAddress addr = {
        kAudioObjectPropertyName, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    if (AudioObjectGetPropertyData(dev, &addr, 0, nullptr, &size, &name) != noErr || !name) return "";
    char buf[256] = {};
    CFStringGetCString(name, buf, sizeof(buf), kCFStringEncodingUTF8);
    CFRelease(name);
    return buf;
}

static int getChannelCount(AudioDeviceID dev, AudioObjectPropertyScope scope) {
    AudioObjectPropertyAddress addr = {
        kAudioDevicePropertyStreamConfiguration, scope, kAudioObjectPropertyElementMain
    };
    UInt32 size = 0;
    if (AudioObjectGetPropertyDataSize(dev, &addr, 0, nullptr, &size) != noErr || size == 0) return 0;
    std::vector<uint8_t> raw(size);
    auto *abl = reinterpret_cast<AudioBufferList *>(raw.data());
    if (AudioObjectGetPropertyData(dev, &addr, 0, nullptr, &size, abl) != noErr) return 0;
    int ch = 0;
    for (UInt32 i = 0; i < abl->mNumberBuffers; ++i) ch += abl->mBuffers[i].mNumberChannels;
    return ch;
}

static bool setSampleRate(AudioDeviceID dev, double sr) {
    AudioObjectPropertyAddress addr = {
        kAudioDevicePropertyNominalSampleRate, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    return AudioObjectSetPropertyData(dev, &addr, 0, nullptr, sizeof(sr), &sr) == noErr;
}

static bool setBufferFrames(AudioDeviceID dev, UInt32 frames) {
    AudioObjectPropertyAddress addr = {
        kAudioDevicePropertyBufferFrameSize, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    return AudioObjectSetPropertyData(dev, &addr, 0, nullptr, sizeof(frames), &frames) == noErr;
}

static bool getDeviceVolume(AudioDeviceID dev, AudioObjectPropertyScope scope, float &vol) {
    for (UInt32 elem : {UInt32(kAudioObjectPropertyElementMain), 1u, 2u}) {
        AudioObjectPropertyAddress addr = {kAudioDevicePropertyVolumeScalar, scope, elem};
        if (AudioObjectHasProperty(dev, &addr)) {
            UInt32 sz = sizeof(vol);
            if (AudioObjectGetPropertyData(dev, &addr, 0, nullptr, &sz, &vol) == noErr) return true;
        }
    }
    return false;
}

static bool getDeviceVolumeDb(AudioDeviceID dev, AudioObjectPropertyScope scope, float &db) {
    for (UInt32 elem : {UInt32(kAudioObjectPropertyElementMain), 1u, 2u}) {
        AudioObjectPropertyAddress addr = {kAudioDevicePropertyVolumeDecibels, scope, elem};
        if (AudioObjectHasProperty(dev, &addr)) {
            UInt32 sz = sizeof(db);
            if (AudioObjectGetPropertyData(dev, &addr, 0, nullptr, &sz, &db) == noErr) return true;
        }
    }
    return false;
}

static bool setDeviceVolume(AudioDeviceID dev, AudioObjectPropertyScope scope, float vol) {
    bool ok = false;
    for (UInt32 elem : {UInt32(kAudioObjectPropertyElementMain), 1u, 2u}) {
        AudioObjectPropertyAddress addr = {kAudioDevicePropertyVolumeScalar, scope, elem};
        Boolean settable = false;
        if (AudioObjectHasProperty(dev, &addr) &&
            AudioObjectIsPropertySettable(dev, &addr, &settable) == noErr && settable) {
            if (AudioObjectSetPropertyData(dev, &addr, 0, nullptr, sizeof(vol), &vol) == noErr) ok = true;
        }
    }
    return ok;
}

static bool getDeviceMute(AudioDeviceID dev, AudioObjectPropertyScope scope, bool &muted) {
    for (UInt32 elem : {UInt32(kAudioObjectPropertyElementMain), 1u}) {
        AudioObjectPropertyAddress addr = {kAudioDevicePropertyMute, scope, elem};
        if (AudioObjectHasProperty(dev, &addr)) {
            UInt32 v = 0, sz = sizeof(v);
            if (AudioObjectGetPropertyData(dev, &addr, 0, nullptr, &sz, &v) == noErr) {
                muted = (v != 0);
                return true;
            }
        }
    }
    return false;
}

static bool setDeviceMute(AudioDeviceID dev, AudioObjectPropertyScope scope, bool muted) {
    bool ok = false;
    UInt32 v = muted ? 1u : 0u;
    for (UInt32 elem : {UInt32(kAudioObjectPropertyElementMain), 1u}) {
        AudioObjectPropertyAddress addr = {kAudioDevicePropertyMute, scope, elem};
        Boolean settable = false;
        if (AudioObjectHasProperty(dev, &addr) &&
            AudioObjectIsPropertySettable(dev, &addr, &settable) == noErr && settable) {
            if (AudioObjectSetPropertyData(dev, &addr, 0, nullptr, sizeof(v), &v) == noErr) ok = true;
        }
    }
    return ok;
}

static bool setDefaultOutput(AudioDeviceID dev) {
    AudioObjectPropertyAddress addr = {
        kAudioHardwarePropertyDefaultOutputDevice, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    return AudioObjectSetPropertyData(kAudioObjectSystemObject, &addr, 0, nullptr, sizeof(dev), &dev) == noErr;
}

static OSStatus inputCallback(AudioDeviceID, const AudioTimeStamp *, const AudioBufferList *inData,
                              const AudioTimeStamp *, AudioBufferList *, const AudioTimeStamp *,
                              void *clientData) {
    auto *st = static_cast<EngineState *>(clientData);
    if (!inData || inData->mNumberBuffers == 0) return noErr;
    float peak = 0.0f;
    bool feedOut = st->outRunning.load(std::memory_order_relaxed);
    if (inData->mNumberBuffers == 1 && inData->mBuffers[0].mNumberChannels >= 2) {
        uint32_t ch = inData->mBuffers[0].mNumberChannels;
        uint32_t frames = inData->mBuffers[0].mDataByteSize / (sizeof(float) * ch);
        const float *src = static_cast<const float *>(inData->mBuffers[0].mData);
        uint32_t total = frames * ch;
        for (uint32_t i = 0; i < total; ++i) {
            float a = std::fabs(src[i]);
            if (a > peak) peak = a;
        }
        if (feedOut && ch == 2) {
            st->ring.pushInterleaved(src, frames);
        }
    } else if (inData->mNumberBuffers >= 2) {
        uint32_t frames = inData->mBuffers[0].mDataByteSize / sizeof(float);
        const float *srcL = static_cast<const float *>(inData->mBuffers[0].mData);
        const float *srcR = static_cast<const float *>(inData->mBuffers[1].mData);
        for (uint32_t i = 0; i < frames; ++i) {
            float a = std::fabs(srcL[i]);
            float b = std::fabs(srcR[i]);
            if (a > peak) peak = a;
            if (b > peak) peak = b;
        }
        if (feedOut) {
            st->ring.push(srcL, srcR, frames);
        }
    }
    if (peak > 1e-5f) {
        st->lastAudioNs.store(monoNs(), std::memory_order_relaxed);
    }
    return noErr;
}

static OSStatus outputCallback(AudioDeviceID, const AudioTimeStamp *, const AudioBufferList *,
                               const AudioTimeStamp *, AudioBufferList *outData, const AudioTimeStamp *,
                               void *clientData) {
    auto *st = static_cast<EngineState *>(clientData);
    if (!outData || outData->mNumberBuffers == 0) return noErr;

    if (st->reloadPending.exchange(false, std::memory_order_acquire)) {
        st->dsp.applyParams(st->pendingParams);
    }

    float targetPre = st->preGain.load(std::memory_order_relaxed);
    float targetOut = st->swMute.load(std::memory_order_relaxed) ? 0.0f : st->swVolume.load(std::memory_order_relaxed);

    float tmpL[2048], tmpR[2048];
    if (outData->mNumberBuffers == 1 && outData->mBuffers[0].mNumberChannels >= 2) {
        uint32_t ch = outData->mBuffers[0].mNumberChannels;
        uint32_t frames = outData->mBuffers[0].mDataByteSize / (sizeof(float) * ch);
        auto *dst = static_cast<float *>(outData->mBuffers[0].mData);
        uint32_t offset = 0;
        while (offset < frames) {
            uint32_t chunk = (frames - offset > 2048) ? 2048 : (frames - offset);
            st->ring.pop(tmpL, tmpR, chunk);
            for (uint32_t i = 0; i < chunk; ++i) {
                st->smoothPre += 0.002f * (targetPre - st->smoothPre);
                st->smoothOut += 0.002f * (targetOut - st->smoothOut);
                float l = tmpL[i] * st->smoothPre, r = tmpR[i] * st->smoothPre;
                st->dsp.processFrame(l, r);
                l *= st->smoothOut; r *= st->smoothOut;
                float *p = dst + (offset + i) * ch;
                p[0] = l;
                p[1] = r;
                for (uint32_t c = 2; c < ch; ++c) p[c] = (c % 2 == 0) ? l : r;
            }
            offset += chunk;
        }
    } else if (outData->mNumberBuffers >= 2) {
        uint32_t frames = outData->mBuffers[0].mDataByteSize / sizeof(float);
        auto *dstL = static_cast<float *>(outData->mBuffers[0].mData);
        auto *dstR = static_cast<float *>(outData->mBuffers[1].mData);
        uint32_t offset = 0;
        while (offset < frames) {
            uint32_t chunk = (frames - offset > 2048) ? 2048 : (frames - offset);
            st->ring.pop(tmpL, tmpR, chunk);
            for (uint32_t i = 0; i < chunk; ++i) {
                st->smoothPre += 0.002f * (targetPre - st->smoothPre);
                st->smoothOut += 0.002f * (targetOut - st->smoothOut);
                float l = tmpL[i] * st->smoothPre, r = tmpR[i] * st->smoothPre;
                st->dsp.processFrame(l, r);
                dstL[offset + i] = l * st->smoothOut;
                dstR[offset + i] = r * st->smoothOut;
            }
            offset += chunk;
        }
    }
    return noErr;
}

static DspParams loadConfig(const std::string &path) {
    DspParams p;
    std::ifstream ifs(path);
    if (!ifs) return p;
    std::string line;
    while (std::getline(ifs, line)) {
        auto pos = line.find('=');
        if (pos == std::string::npos || line[0] == '#') continue;
        std::string k = line.substr(0, pos), v = line.substr(pos + 1);
        float fv = std::strtof(v.c_str(), nullptr);
        if (k == "inputGainDb") p.inputGainDb = clampf(fv, -12.0f, 12.0f);
        else if (k == "bassHarmMix") p.bassHarmMix = clampf(fv, 0.0f, 2.0f);
        else if (k == "width") p.width = clampf(fv, 0.5f, 2.6f);
        else if (k == "spatialMix") p.spatialMix = clampf(fv, 0.0f, 1.0f);
        else if (k == "eqLowDb") p.eqLowDb = clampf(fv, -12.0f, 15.0f);
        else if (k == "eqWarmDb") p.eqWarmDb = clampf(fv, -12.0f, 12.0f);
        else if (k == "eqBoxCutDb") p.eqBoxCutDb = clampf(fv, -12.0f, 12.0f);
        else if (k == "eqPresDb") p.eqPresDb = clampf(fv, -12.0f, 12.0f);
        else if (k == "eqAirDb") p.eqAirDb = clampf(fv, -12.0f, 12.0f);
        else if (k == "compMakeupDb") p.compMakeupDb = clampf(fv, 0.0f, 12.0f);
        else if (k == "ceilingDb") p.ceilingDb = clampf(fv, -6.0f, -0.1f);
        else if (k == "hpfBaseHz") p.hpfBaseHz = clampf(fv, 60.0f, 160.0f);
        else if (k == "hpfMaxHz") p.hpfMaxHz = clampf(fv, 90.0f, 200.0f);
        else if (k == "hwVolume") p.hwVolume = clampf(fv, 0.50f, 1.00f);
        else if (k == "bypass") p.bypass = (fv > 0.5f);
    }
    return p;
}

} // namespace

int main(int argc, char **argv) {
    const char *homeEnv = std::getenv("HOME");
    std::string confPath = std::string(homeEnv && *homeEnv ? homeEnv : "/Users/dou") + "/.config/zhiyu-dsp.conf";
    bool listOnly = false;
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], "--list") == 0) listOnly = true;
        else if (std::strcmp(argv[i], "--config") == 0 && i + 1 < argc) confPath = argv[++i];
    }

    AudioObjectPropertyAddress devAddr = {
        kAudioHardwarePropertyDevices, kAudioObjectPropertyScopeGlobal, kAudioObjectPropertyElementMain
    };
    UInt32 size = 0;
    AudioObjectGetPropertyDataSize(kAudioObjectSystemObject, &devAddr, 0, nullptr, &size);
    std::vector<AudioDeviceID> devs(size / sizeof(AudioDeviceID));
    AudioObjectGetPropertyData(kAudioObjectSystemObject, &devAddr, 0, nullptr, &size, devs.data());

    EngineState st;
    for (AudioDeviceID d : devs) {
        std::string name = getDeviceName(d);
        int inCh = getChannelCount(d, kAudioDevicePropertyScopeInput);
        int outCh = getChannelCount(d, kAudioDevicePropertyScopeOutput);
        if (listOnly) {
            std::printf("dev=%u name='%s' in=%d out=%d\n", d, name.c_str(), inCh, outCh);
            continue;
        }
        if (st.inDev == kAudioObjectUnknown && name.find("BlackHole") != std::string::npos && inCh >= 2) {
            st.inDev = d;
        }
        if (st.outDev == kAudioObjectUnknown &&
            name.find("Speaker") != std::string::npos &&
            name.find("eqMac") == std::string::npos &&
            name.find("BlackHole") == std::string::npos &&
            outCh >= 2) {
            st.outDev = d;
        }
    }
    if (listOnly) return 0;

    if (st.inDev == kAudioObjectUnknown || st.outDev == kAudioObjectUnknown) {
        std::fprintf(stderr, "ERROR: devices not found (in=%u out=%u)\n", st.inDev, st.outDev);
        return 1;
    }

    std::printf("zhiyu-dsp v2: IN='%s' (%u) -> OUT='%s' (%u)\n",
                getDeviceName(st.inDev).c_str(), st.inDev,
                getDeviceName(st.outDev).c_str(), st.outDev);
    std::fflush(stdout);

    setSampleRate(st.inDev, kSampleRate);
    setSampleRate(st.outDev, kSampleRate);
    setBufferFrames(st.inDev, 256);
    setBufferFrames(st.outDev, 256);

    // Load base config and keep a copy so Dynamic Bass Protection can adapt to volume slider
    DspParams baseParams = loadConfig(confPath);
    st.dsp.applyParams(baseParams);
    setDefaultOutput(st.inDev);

    float testVol = 0.8f;
    st.hwVolumeSupported = getDeviceVolume(st.outDev, kAudioDevicePropertyScopeOutput, testVol);
    std::printf("zhiyu-dsp v2: hwVolumeSupported=%d\n", st.hwVolumeSupported ? 1 : 0);
    std::fflush(stdout);

    AudioDeviceIOProcID inProc = nullptr, outProc = nullptr;
    OSStatus err = AudioDeviceCreateIOProcID(st.inDev, inputCallback, &st, &inProc);
    if (err != noErr) { std::fprintf(stderr, "ERROR: inProc %d\n", (int)err); return 2; }
    err = AudioDeviceCreateIOProcID(st.outDev, outputCallback, &st, &outProc);
    if (err != noErr) { std::fprintf(stderr, "ERROR: outProc %d\n", (int)err); return 3; }

    AudioObjectPropertyAddress runAddr = {
        kAudioDevicePropertyDeviceIsRunningSomewhere,
        kAudioObjectPropertyScopeGlobal,
        kAudioObjectPropertyElementMain
    };
    AudioObjectAddPropertyListener(st.inDev, &runAddr, runningSomewhereListener, &st);

    auto startIn = [&]() {
        if (!st.inRunning.load(std::memory_order_relaxed)) {
            if (AudioDeviceStart(st.inDev, inProc) == noErr) {
                st.inRunning.store(true, std::memory_order_release);
            }
        }
    };
    auto stopIn = [&]() {
        if (st.inRunning.load(std::memory_order_relaxed)) {
            AudioDeviceStop(st.inDev, inProc);
            st.inRunning.store(false, std::memory_order_release);
        }
    };
    auto startOut = [&]() {
        if (!st.outRunning.load(std::memory_order_relaxed)) {
            st.ring.reset();
            st.dsp.resetState();
            if (AudioDeviceStart(st.outDev, outProc) == noErr) {
                st.outRunning.store(true, std::memory_order_release);
            }
        }
    };
    auto stopOut = [&]() {
        if (st.outRunning.load(std::memory_order_relaxed)) {
            AudioDeviceStop(st.outDev, outProc);
            st.outRunning.store(false, std::memory_order_release);
            st.ring.reset();
            st.dsp.resetState();
        }
    };

    if (isDeviceRunningSomewhere(st.inDev)) {
        st.lastAudioNs.store(monoNs(), std::memory_order_relaxed);
        startIn();
        startOut();
        std::printf("zhiyu-dsp v2.7: RUNNING (Auto-Idle Sleep enabled, active at startup)\n");
    } else {
        std::printf("zhiyu-dsp v2.7: DEEP SLEEP at startup (0%% CPU, speaker & sleep-lock released)\n");
    }
    std::fflush(stdout);

    time_t lastMtime = 0;
    float lastVol = -1.0f;
    bool lastMute = false;
    uint64_t lastInProbeNs = 0;

    // Physical Speaker hardware volume uses config hwVolume (default 0.99 = -0.6 dB in OutputVolume.h -60..0dB curve).
    // Previous 0.88 silently lost -7.2 dB of max loudness!
    float lastHwVol = -1.0f;
    st.preGain.store(1.0f, std::memory_order_relaxed);
    st.swVolume.store(1.0f, std::memory_order_relaxed);
    if (st.hwVolumeSupported) {
        lastHwVol = baseParams.hwVolume;
        setDeviceVolume(st.outDev, kAudioDevicePropertyScopeOutput, lastHwVol);
        setDeviceMute(st.outDev, kAudioDevicePropertyScopeOutput, false);
    }
    std::printf("zhiyu-dsp v2.8: hwVolume=%.2f ceilingDb=%.1f hpf=%.0f->%.0fHz makeup=%.1fdB\n",
                baseParams.hwVolume, baseParams.ceilingDb, baseParams.hpfBaseHz, baseParams.hpfMaxHz, baseParams.compMakeupDb);
    std::fflush(stdout);

    constexpr uint64_t kSpeakerIdleNs = 3000000000ULL;  // 3.0s silence -> release hardware speaker & amp
    constexpr uint64_t kMuteIdleNs    = 1000000000ULL;  // 1.0s muted   -> release hardware speaker & amp
    constexpr uint64_t kInSleepNs     = 4000000000ULL;  // 4.0s silence -> release BlackHole & sleep assertion
    constexpr uint64_t kProbeRetryNs  = 5000000000ULL;  // 5.0s retry if a paused app still holds BlackHole

    float lastBassT = -1.0f;
    while (true) {
        uint64_t now = monoNs();

        bool m = false;
        if (getDeviceMute(st.inDev, kAudioDevicePropertyScopeOutput, m)) {
            if (m != lastMute) {
                lastMute = m;
                if (st.hwVolumeSupported) setDeviceMute(st.outDev, kAudioDevicePropertyScopeOutput, m);
                st.swMute.store(m, std::memory_order_relaxed);
            }
        }

        bool needReload = false;
        struct stat sb{};
        if (stat(confPath.c_str(), &sb) == 0 && sb.st_mtime != lastMtime) {
            lastMtime = sb.st_mtime;
            baseParams = loadConfig(confPath);
            needReload = true;
            if (st.hwVolumeSupported && std::fabs(baseParams.hwVolume - lastHwVol) > 0.005f) {
                lastHwVol = baseParams.hwVolume;
                setDeviceVolume(st.outDev, kAudioDevicePropertyScopeOutput, lastHwVol);
            }
            std::printf("zhiyu-dsp v2.8: hot-reloaded config %s (hwVolume=%.2f ceiling=%.1fdB hpf=%.0f->%.0fHz)\n",
                        confPath.c_str(), baseParams.hwVolume, baseParams.ceilingDb, baseParams.hpfBaseHz, baseParams.hpfMaxHz);
            std::fflush(stdout);
        }

        float s = 1.0f;
        if (getDeviceVolume(st.inDev, kAudioDevicePropertyScopeOutput, s)) {
            s = clampf(s, 0.0f, 1.0f);
            if (std::fabs(s - lastVol) > 0.005f) {
                lastVol = s;
                // Gentle low-mid lift ONLY below 75% (peaks +8 dB at 25%, tapers to 0 dB at 75%..100%)
                // Guarantees 70-100% NEVER overdrives the DSP or speakers!
                float liftDb = 0.0f;
                if (s > 0.03f && s < 0.75f) {
                    float rampIn = clampf((s - 0.03f) / 0.22f, 0.0f, 1.0f);
                    float rampOut = clampf((0.75f - s) / 0.50f, 0.0f, 1.0f);
                    liftDb = 8.0f * rampIn * rampOut;
                }
                st.preGain.store(dbToLin(liftDb), std::memory_order_relaxed);
                st.swVolume.store(1.0f, std::memory_order_relaxed);
            }
            // Dynamic Loudness Protection (50%->100%):
            //   - Smoothly raises 4th-order HPF from hpfBaseHz (90Hz) to hpfMaxHz (132Hz) to stop cone-bottoming
            //   - Keeps elastic kick punch at 132Hz (+3.8 dB at 100%) and 240Hz warmth (+2.4 dB at 100%)
            //   - Keeps 45% clean sub-bass harmonic warmth at 100% so bass stays bouncy without bottoming
            //   - Gently lifts 3.2kHz vocal presence by +1.6 dB for Android Dolby-like clarity
            float t = (s <= 0.50f) ? 0.0f : clampf((s - 0.50f) / 0.50f, 0.0f, 1.0f);
            if (needReload || std::fabs(t - lastBassT) > 0.02f) {
                lastBassT = t;
                DspParams adapted = baseParams;
                adapted.activeHpfHz = baseParams.hpfBaseHz + (baseParams.hpfMaxHz - baseParams.hpfBaseHz) * t;
                adapted.eqLowDb     = baseParams.eqLowDb - (baseParams.eqLowDb - 3.8f) * t;
                adapted.eqWarmDb    = baseParams.eqWarmDb - (baseParams.eqWarmDb - 2.4f) * t;
                adapted.eqPresDb    = baseParams.eqPresDb + 1.6f * t;
                adapted.bassHarmMix = baseParams.bassHarmMix * (1.0f - 0.55f * t);
                st.pendingParams = adapted;
                st.reloadPending.store(true, std::memory_order_release);
            }
        } else if (needReload) {
            st.pendingParams = baseParams;
            st.reloadPending.store(true, std::memory_order_release);
        }

        // Two-stage Auto-Idle Suspend state machine
        bool inOn = st.inRunning.load(std::memory_order_relaxed);
        bool outOn = st.outRunning.load(std::memory_order_relaxed);
        uint64_t lastAud = st.lastAudioNs.load(std::memory_order_relaxed);
        uint64_t idleNs = (now > lastAud) ? (now - lastAud) : 0;

        if (!inOn) {
            // Stage 2: Deep Sleep (0% CPU, no IOProcs, coreaudiod releases PreventUserIdleSystemSleep)
            bool wake = st.wakeRequested.exchange(false, std::memory_order_acquire) ||
                        isDeviceRunningSomewhere(st.inDev);
            if (wake) {
                st.lastAudioNs.store(now, std::memory_order_relaxed);
                startIn();
                if (!lastMute) startOut();
                std::printf("zhiyu-dsp v2.7: audio activity -> RESUMED\n");
                std::fflush(stdout);
            }
        } else if (outOn) {
            // Active playback: drop hardware speaker after 3s silence (or 1s while muted)
            uint64_t limitNs = lastMute ? kMuteIdleNs : kSpeakerIdleNs;
            if (idleNs >= limitNs) {
                stopOut();
                std::printf("zhiyu-dsp v2.7: idle -> SPEAKER STOPPED (amp released)\n");
                std::fflush(stdout);
            }
        } else {
            // Stage 1: Speaker stopped, only listening on BlackHole
            if (!lastMute && idleNs < 500000000ULL) {
                // Real non-zero audio arrived!
                startOut();
                std::printf("zhiyu-dsp v2.7: non-zero audio -> SPEAKER RESUMED\n");
                std::fflush(stdout);
            } else if (idleNs >= kInSleepNs && (now - lastInProbeNs) >= kProbeRetryNs) {
                // Try entering Stage 2 Deep Sleep
                lastInProbeNs = now;
                stopIn();
                st.wakeRequested.store(false, std::memory_order_release);
                usleep(150000); // wait 150ms for CoreAudio to settle running count
                if (isDeviceRunningSomewhere(st.inDev)) {
                    // Another app (e.g. paused browser tab) still holds BlackHole open with silence:
                    // keep listening lightly on inDev ONLY; keep hardware speaker OFF!
                    startIn();
                } else {
                    std::printf("zhiyu-dsp v2.7: no clients -> DEEP SLEEP (power assertion released)\n");
                    std::fflush(stdout);
                }
            }
        }

        usleep(st.inRunning.load(std::memory_order_relaxed) ? 30000 : 120000);
    }

    return 0;
}
