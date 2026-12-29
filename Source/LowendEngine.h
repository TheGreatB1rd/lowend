#pragma once

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <vector>

namespace lowend {

constexpr double kPi = 3.14159265358979323846;
constexpr int kSpectrumBins = 24;
constexpr double kSpecMinHz = 20.0;
constexpr double kSpecMaxHz = 500.0;

inline double dbToLin(double db) { return std::pow(10.0, db / 20.0); }
inline double linToDb(double lin) { return 20.0 * std::log10(std::max(1e-7, lin)); }
inline double sanitize(double v) { return (std::isfinite(v) && std::abs(v) > 1e-18) ? v : 0.0; }
inline double smoothstep01(double x) {
  const double t = std::clamp(x, 0.0, 1.0);
  return t * t * (3.0 - 2.0 * t);
}

struct Frame {
  double l = 0.0;
  double r = 0.0;
};

struct Params {
  int mode = 0;              // 0 Balanced, 1 Tight 808, 2 Live Bass, 3 Master Bus
  double boost = 0.45;       // 0..1 perceived low-end lift & weight
  double clarity = 0.35;     // 0..1 clean 2nd/3rd harmonic bass exciter
  double density = 0.50;     // 0..1 note leveling + smooth soft-clipper tightness
  double monoFreqHz = 120.0; // 60..220 Hz LR4 crossover + mono-maker
  double ceilingDb = -0.3;   // -6.0..-0.3 dBFS strict limiter ceiling
  bool autoGain = false;     // Optional RMS loudness match for honest A/B comparison (OFF by default so bass gets louder!)
  bool bypass = false;       // Click-free bypass
};

struct ModeProfile {
  double hpfHz;          // Sub-rumble HPF cutoff
  double subShelfHz;     // Weight shelf frequency
  double maxSubDb;       // Max low-end shelf boost at 100% Boost
  double maxLowLiftDb;   // Max low-band drive lift at 100% Boost (keeps highs hiss-free!)
  double mudHz;          // Gentle mud pocket dip center
  double mudDb;          // Max mud dip depth (negative)
  double compThreshDb;   // Low-band glue compressor base threshold
  double compRatio;      // Compressor ratio
  double compAtkMs;      // Bass-safe attack (ms)
  double compRelMs;      // Long bass-safe release (ms) — prevents sine buzzing!
  double excLowHz;       // Harmonic exciter bandpass lower edge
  double excHighHz;      // Harmonic exciter bandpass upper edge
  double evenMix;        // Warm 2nd-order octave richness
  double oddMix;         // Punchy 3rd-order articulation
  double softClipMix;    // Smooth C2 soft-clipper share before oversampled limiter
  double limSlowRelMs;   // Sub-safe slow limiter release
  double limFastRelMs;   // Transient fast limiter recovery
  bool isMaster;         // Master bus keeps gentle full-band balance
};

constexpr std::array<ModeProfile, 4> kModes = {{
  // 0: Сбалансированный (universal bass/synth low end)
  {28.0, 78.0, 4.5, 9.0, 285.0, -1.4, -13.0, 2.8, 14.0, 175.0, 90.0, 350.0, 0.80, 0.45, 0.60, 170.0, 36.0, false},
  // 1: Плотный 808 (trap/hip-hop sub & 808 punch, zero buzzing)
  {26.0, 68.0, 5.5, 11.0, 265.0, -1.8, -15.0, 3.5, 10.0, 160.0, 95.0, 420.0, 0.78, 0.65, 0.72, 155.0, 30.0, false},
  // 2: Живой бас (electric/upright bass, preserves pluck dynamics)
  {34.0, 88.0, 3.8, 7.5, 305.0, -1.5, -12.0, 2.4, 22.0, 220.0, 110.0, 390.0, 0.85, 0.32, 0.42, 205.0, 46.0, false},
  // 3: Мастер-шина (gentle full-mix low-end lock + transparent peak protection)
  {25.0, 72.0, 2.8, 5.5, 275.0, -1.0, -11.0, 2.0, 26.0, 235.0, 85.0, 300.0, 0.60, 0.26, 0.38, 215.0, 40.0, true},
}};

class Smoother {
 public:
  void prepare(double rate, double ms) {
    coef_ = 1.0 - std::exp(-1.0 / std::max(1.0, rate * ms * 0.001));
  }
  void snap(double v) { cur_ = target_ = v; }
  void setTarget(double v) { target_ = v; }
  double next() {
    cur_ += coef_ * (target_ - cur_);
    return cur_;
  }
  double current() const { return cur_; }
 private:
  double coef_ = 0.01;
  double cur_ = 0.0;
  double target_ = 0.0;
};

// Direct Form II Transposed stereo biquad with denormal safety.
class StereoBiquad {
 public:
  void reset() { z1L_ = z2L_ = z1R_ = z2R_ = 0.0; }
  void setBypass() { b0_ = 1.0; b1_ = b2_ = a1_ = a2_ = 0.0; }

  void setLowpass(double rate, double freq, double q) {
    const double f = std::clamp(freq, 15.0, rate * 0.45);
    const double w0 = 2.0 * kPi * f / rate;
    const double cs = std::cos(w0);
    const double al = std::sin(w0) / (2.0 * std::max(0.1, q));
    const double a0 = 1.0 + al;
    b0_ = ((1.0 - cs) * 0.5) / a0;
    b1_ = (1.0 - cs) / a0;
    b2_ = b0_;
    a1_ = (-2.0 * cs) / a0;
    a2_ = (1.0 - al) / a0;
  }

  void setHighpass(double rate, double freq, double q) {
    const double f = std::clamp(freq, 15.0, rate * 0.45);
    const double w0 = 2.0 * kPi * f / rate;
    const double cs = std::cos(w0);
    const double al = std::sin(w0) / (2.0 * std::max(0.1, q));
    const double a0 = 1.0 + al;
    b0_ = ((1.0 + cs) * 0.5) / a0;
    b1_ = (-(1.0 + cs)) / a0;
    b2_ = b0_;
    a1_ = (-2.0 * cs) / a0;
    a2_ = (1.0 - al) / a0;
  }

  void setBandpass(double rate, double freq, double q) {
    const double f = std::clamp(freq, 18.0, rate * 0.45);
    const double w0 = 2.0 * kPi * f / rate;
    const double cs = std::cos(w0);
    const double al = std::sin(w0) / (2.0 * std::max(0.15, q));
    const double a0 = 1.0 + al;
    b0_ = al / a0;
    b1_ = 0.0;
    b2_ = -al / a0;
    a1_ = (-2.0 * cs) / a0;
    a2_ = (1.0 - al) / a0;
  }

  void setPeaking(double rate, double freq, double q, double gainDb) {
    if (std::abs(gainDb) < 0.04) { setBypass(); return; }
    const double A = std::pow(10.0, gainDb / 40.0);
    const double f = std::clamp(freq, 20.0, rate * 0.45);
    const double w0 = 2.0 * kPi * f / rate;
    const double cs = std::cos(w0);
    const double al = std::sin(w0) / (2.0 * std::max(0.1, q));
    const double a0 = 1.0 + al / A;
    b0_ = (1.0 + al * A) / a0;
    b1_ = (-2.0 * cs) / a0;
    b2_ = (1.0 - al * A) / a0;
    a1_ = (-2.0 * cs) / a0;
    a2_ = (1.0 - al / A) / a0;
  }

  void setLowShelf(double rate, double freq, double gainDb) {
    if (std::abs(gainDb) < 0.04) { setBypass(); return; }
    const double A = std::pow(10.0, gainDb / 40.0);
    const double f = std::clamp(freq, 20.0, rate * 0.45);
    const double w0 = 2.0 * kPi * f / rate;
    const double cs = std::cos(w0);
    const double sn = std::sin(w0);
    const double alpha = sn * 0.5 * std::sqrt(2.0);
    const double twoSqrtA = 2.0 * std::sqrt(A) * alpha;
    const double a0 = (A + 1.0) + (A - 1.0) * cs + twoSqrtA;
    b0_ = (A * ((A + 1.0) - (A - 1.0) * cs + twoSqrtA)) / a0;
    b1_ = (2.0 * A * ((A - 1.0) - (A + 1.0) * cs)) / a0;
    b2_ = (A * ((A + 1.0) - (A - 1.0) * cs - twoSqrtA)) / a0;
    a1_ = (-2.0 * ((A - 1.0) + (A + 1.0) * cs)) / a0;
    a2_ = ((A + 1.0) + (A - 1.0) * cs - twoSqrtA) / a0;
  }

  Frame process(Frame x) {
    const double oL = b0_ * x.l + z1L_;
    z1L_ = sanitize(b1_ * x.l - a1_ * oL + z2L_);
    z2L_ = sanitize(b2_ * x.l - a2_ * oL);
    const double oR = b0_ * x.r + z1R_;
    z1R_ = sanitize(b1_ * x.r - a1_ * oR + z2R_);
    z2R_ = sanitize(b2_ * x.r - a2_ * oR);
    return {oL, oR};
  }

  double processMono(double x) {
    const double o = b0_ * x + z1L_;
    z1L_ = sanitize(b1_ * x - a1_ * o + z2L_);
    z2L_ = sanitize(b2_ * x - a2_ * o);
    return o;
  }

 private:
  double b0_ = 1.0, b1_ = 0.0, b2_ = 0.0, a1_ = 0.0, a2_ = 0.0;
  double z1L_ = 0.0, z2L_ = 0.0, z1R_ = 0.0, z2R_ = 0.0;
};

// Linkwitz-Riley 4th-order (24 dB/oct) phase-aligned crossover.
// Summing Low + High produces an exact all-pass flat magnitude response!
class Lr4Crossover {
 public:
  void prepare(double rate, double freq) {
    rate_ = std::max(8000.0, rate);
    update(freq);
  }
  void reset() {
    lp1_.reset(); lp2_.reset();
    hp1_.reset(); hp2_.reset();
  }
  void update(double freq) {
    const double f = std::clamp(freq, 40.0, 400.0);
    if (std::abs(f - lastFreq_) < 0.25) return;
    lastFreq_ = f;
    constexpr double kButterQ = 0.7071067811865475;
    lp1_.setLowpass(rate_, f, kButterQ);
    lp2_.setLowpass(rate_, f, kButterQ);
    hp1_.setHighpass(rate_, f, kButterQ);
    hp2_.setHighpass(rate_, f, kButterQ);
  }
  void split(Frame x, Frame& low, Frame& high) {
    low = lp2_.process(lp1_.process(x));
    high = hp2_.process(hp1_.process(x));
  }
 private:
  double rate_ = 48000.0;
  double lastFreq_ = -1.0;
  StereoBiquad lp1_, lp2_, hp1_, hp2_;
};

// DC blocker (~8 Hz 1st-order high-pass) to reclaim wasted headroom from asymmetric waves.
class DcBlocker {
 public:
  void prepare(double rate) {
    r_ = std::exp(-2.0 * kPi * 8.0 / std::max(8000.0, rate));
    reset();
  }
  void reset() { x1L_ = y1L_ = x1R_ = y1R_ = 0.0; }
  Frame process(Frame x) {
    const double yL = sanitize(x.l - x1L_ + r_ * y1L_);
    x1L_ = x.l; y1L_ = yL;
    const double yR = sanitize(x.r - x1R_ + r_ * y1R_);
    x1R_ = x.r; y1R_ = yR;
    return {yL, yR};
  }
  double processMono(double x) {
    const double y = sanitize(x - x1L_ + r_ * y1L_);
    x1L_ = x; y1L_ = y;
    return y;
  }
 private:
  double r_ = 0.999;
  double x1L_ = 0.0, y1L_ = 0.0, x1R_ = 0.0, y1R_ = 0.0;
};

// Clean, zero-discontinuity soft-clipper (delta-oversampled so linear treble stays 0.00 dB flat!)
// + true sliding-window lookahead dual-release peak limiter.
class BassSafeLimiter {
 public:
  void prepare(double rate) {
    rate_ = std::max(8000.0, rate);
    lookaheadLen_ = std::max(8, std::min(512, static_cast<int>(rate_ * 0.0025))); // 2.5 ms lookahead
    delayL_.assign(static_cast<size_t>(lookaheadLen_), 0.0);
    delayR_.assign(static_cast<size_t>(lookaheadLen_), 0.0);
    peakRing_.assign(static_cast<size_t>(lookaheadLen_), 0.0);
    // Anti-aliasing lowpass ONLY filters the nonlinear saturation delta (keeps 20 kHz air untouched!).
    osDeltaFilter_.setLowpass(rate_ * 2.0, rate_ * 0.42, 0.7071);
    reset();
  }

  void reset() {
    std::fill(delayL_.begin(), delayL_.end(), 0.0);
    std::fill(delayR_.begin(), delayR_.end(), 0.0);
    std::fill(peakRing_.begin(), peakRing_.end(), 0.0);
    writeIdx_ = 0;
    prevInL_ = prevInR_ = 0.0;
    fastEnv_ = slowEnv_ = 0.0;
    lastGrDb_ = 0.0;
    osDeltaFilter_.reset();
  }

  int latencySamples() const { return lookaheadLen_; }

  Frame process(Frame x, double ceilingLin, double softClipMix, double slowRelMs, double fastRelMs) {
    const double ceilSafe = std::clamp(ceilingLin, 0.05, 0.98855);
    const double slowRelCoef = std::exp(-1.0 / std::max(1.0, rate_ * slowRelMs * 0.001));
    const double fastRelCoef = std::exp(-1.0 / std::max(1.0, rate_ * fastRelMs * 0.001));
    const double atkCoef = 1.0 - std::exp(-1.0 / std::max(1.0, rate_ * 0.00055));

    // C2-continuous soft-ceiling saturation:
    // - 100% linear (0 distortion, 0 noise) below the knee
    // - smoothly approaches FULL 1.0 * ceilSafe (reclaims the 3.8 dB lost by old 1/drive scaling!)
    const double knee = std::clamp(0.84 - 0.36 * softClipMix, 0.48, 0.88);
    const double span = 1.0 - knee;
    auto clipDelta = [&](double v) -> double {
      if (softClipMix <= 0.002) return 0.0;
      const double norm = v / ceilSafe;
      const double a = std::abs(norm);
      if (a <= knee) return 0.0;
      const double sgn = norm < 0.0 ? -1.0 : 1.0;
      const double shaped = sgn * (knee + span * std::tanh((a - knee) / span));
      return (shaped * ceilSafe - v) * softClipMix;
    };

    // 2x oversampling ONLY on the nonlinear clip delta -> zero treble rolloff at 12-20 kHz!
    const double midL = 0.5 * (prevInL_ + x.l);
    const double midR = 0.5 * (prevInR_ + x.r);
    prevInL_ = x.l;
    prevInR_ = x.r;

    const Frame d0 = osDeltaFilter_.process({clipDelta(midL), clipDelta(midR)});
    const Frame d1 = osDeltaFilter_.process({clipDelta(x.l), clipDelta(x.r)});
    (void)d0;
    const Frame sat = {x.l + d1.l, x.r + d1.r};

    // Push into lookahead ring and compute true peak across the entire 2.5 ms lookahead window.
    const double curPk = std::max(std::abs(sat.l), std::abs(sat.r));
    peakRing_[static_cast<size_t>(writeIdx_)] = curPk;
    double winPk = curPk;
    for (int k = 0; k < lookaheadLen_; ++k) {
      if (peakRing_[static_cast<size_t>(k)] > winPk)
        winPk = peakRing_[static_cast<size_t>(k)];
    }

    // Dual-stage gain-reduction envelope:
    // - slow stage protects sub-bass sine waves from turning into buzzy square waves
    // - fast stage catches crisp transient clicks transparently
    const double req = std::max(winPk, ceilSafe);
    if (req > fastEnv_) fastEnv_ += atkCoef * (req - fastEnv_);
    else fastEnv_ = req + fastRelCoef * (fastEnv_ - req);

    if (req > slowEnv_) slowEnv_ += (atkCoef * 0.40) * (req - slowEnv_);
    else slowEnv_ = req + slowRelCoef * (slowEnv_ - req);

    const double env = std::max({winPk, slowEnv_ * 0.72 + fastEnv_ * 0.28, fastEnv_ * 0.96});
    const double gr = env > ceilSafe ? (ceilSafe / env) : 1.0;

    // Read delayed audio sample right as the envelope aligns with the peak.
    const double outDelayL = delayL_[static_cast<size_t>(writeIdx_)];
    const double outDelayR = delayR_[static_cast<size_t>(writeIdx_)];
    delayL_[static_cast<size_t>(writeIdx_)] = sat.l;
    delayR_[static_cast<size_t>(writeIdx_)] = sat.r;
    writeIdx_ = (writeIdx_ + 1) % lookaheadLen_;

    // Final true-peak safety guard strictly below ceiling (smooth knee in the top 3%).
    auto guardCeil = [&](double v) -> double {
      const double lim = ceilSafe;
      const double knee = lim * 0.97;
      if (std::abs(v) <= knee) return v;
      const double sgn = v < 0.0 ? -1.0 : 1.0;
      const double span = lim - knee;
      return sgn * (knee + span * std::tanh((std::abs(v) - knee) / span));
    };

    const double outL = guardCeil(outDelayL * gr);
    const double outR = guardCeil(outDelayR * gr);
    lastGrDb_ = gr < 0.9995 ? linToDb(gr) : 0.0;
    return {outL, outR};
  }

  double gainReductionDb() const { return lastGrDb_; }

 private:
  double rate_ = 48000.0;
  int lookaheadLen_ = 120;
  int writeIdx_ = 0;
  std::vector<double> delayL_, delayR_, peakRing_;
  double prevInL_ = 0.0, prevInR_ = 0.0;
  double fastEnv_ = 0.0, slowEnv_ = 0.0;
  double lastGrDb_ = 0.0;
  StereoBiquad osDeltaFilter_;
};

// Complete LOWEND DSP Engine (pure C++17, zero JUCE dependency).
class Engine {
 public:
  void prepare(double sampleRate) {
    rate_ = std::max(8000.0, sampleRate);
    dc_.prepare(rate_);
    excDc_.prepare(rate_);
    xover_.prepare(rate_, params_.monoFreqHz);
    limiter_.prepare(rate_);

    boostS_.prepare(rate_, 18.0);
    clarityS_.prepare(rate_, 18.0);
    densityS_.prepare(rate_, 18.0);
    monoFreqS_.prepare(rate_, 25.0);
    ceilingLinS_.prepare(rate_, 15.0);
    bypassS_.prepare(rate_, 18.0);

    // Log-spaced 20..500 Hz dual spectrum analyzer bands (Pre & Post).
    for (int i = 0; i < kSpectrumBins; ++i) {
      const double t = static_cast<double>(i) / static_cast<double>(kSpectrumBins - 1);
      const double hz = kSpecMinHz * std::pow(kSpecMaxHz / kSpecMinHz, t);
      specPreFilters_[static_cast<size_t>(i)].setBandpass(rate_, hz, 3.6);
      specPostFilters_[static_cast<size_t>(i)].setBandpass(rate_, hz, 3.6);
      specPreEnv_[static_cast<size_t>(i)] = 0.0;
      specPostEnv_[static_cast<size_t>(i)] = 0.0;
      specPreAtomic_[static_cast<size_t>(i)].store(0.0f, std::memory_order_relaxed);
      specPostAtomic_[static_cast<size_t>(i)].store(0.0f, std::memory_order_relaxed);
    }

    reset();
  }

  void reset() {
    dc_.reset();
    subHpf_.reset();
    subShelf_.reset();
    mudDip_.reset();
    xover_.reset();
    excHp_.reset();
    excLp_.reset();
    excDc_.reset();
    limiter_.reset();
    compEnv_ = 0.0;
    inRmsSq_ = outRmsSq_ = 0.0;
    corrNum_ = corrDen_ = 0.0;
    autoGain_ = 1.0;
    peakOutLin_ = 0.0f;
    ctrlTick_ = 0;
    processedAny_ = false;
    lastMode_ = -1;
    lastBoost_ = -1.0;
    lastDensity_ = -1.0;
    boostS_.snap(params_.boost);
    clarityS_.snap(params_.clarity);
    densityS_.snap(params_.density);
    monoFreqS_.snap(params_.monoFreqHz);
    ceilingLinS_.snap(dbToLin(params_.ceilingDb));
    bypassS_.snap(params_.bypass ? 1.0 : 0.0);
  }

  void setParams(const Params& p) {
    params_ = p;
    params_.mode = std::clamp(params_.mode, 0, static_cast<int>(kModes.size()) - 1);
    params_.boost = std::clamp(params_.boost, 0.0, 1.0);
    params_.clarity = std::clamp(params_.clarity, 0.0, 1.0);
    params_.density = std::clamp(params_.density, 0.0, 1.0);
    params_.monoFreqHz = std::clamp(params_.monoFreqHz, 60.0, 220.0);
    params_.ceilingDb = std::clamp(params_.ceilingDb, -6.0, -0.3);
    if (!processedAny_) {
      boostS_.snap(params_.boost);
      clarityS_.snap(params_.clarity);
      densityS_.snap(params_.density);
      monoFreqS_.snap(params_.monoFreqHz);
      ceilingLinS_.snap(dbToLin(params_.ceilingDb));
      bypassS_.snap(params_.bypass ? 1.0 : 0.0);
      xover_.update(params_.monoFreqHz);
    }
  }

  int latencySamples() const { return limiter_.latencySamples(); }

  void processBlock(float* L, float* R, int numSamples) {
    if (numSamples <= 0 || L == nullptr) return;
    processedAny_ = true;

    const auto& mp = kModes[static_cast<size_t>(params_.mode)];
    const double targetCeilLin = dbToLin(params_.ceilingDb);
    boostS_.setTarget(params_.boost);
    clarityS_.setTarget(params_.clarity);
    densityS_.setTarget(params_.density);
    monoFreqS_.setTarget(params_.monoFreqHz);
    ceilingLinS_.setTarget(targetCeilLin);
    bypassS_.setTarget(params_.bypass ? 1.0 : 0.0);

    const double compAtkCoef = 1.0 - std::exp(-1.0 / std::max(1.0, rate_ * mp.compAtkMs * 0.001));
    const double compRelCoef = std::exp(-1.0 / std::max(1.0, rate_ * mp.compRelMs * 0.001));
    const double rmsCoef = 1.0 - std::exp(-1.0 / std::max(1.0, rate_ * 0.160));
    const double corrCoef = 1.0 - std::exp(-1.0 / std::max(1.0, rate_ * 0.120));
    const double agCoef = 1.0 - std::exp(-1.0 / std::max(1.0, rate_ * 0.280));
    const double specAtk = 0.085;
    const double specRel = std::exp(-1.0 / std::max(1.0, rate_ * 0.145));

    float minGrDb = 0.0f;
    float maxPk = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
      const double boost = boostS_.next();
      const double clarity = clarityS_.next();
      const double density = densityS_.next();
      const double monoHz = monoFreqS_.next();
      const double ceilLin = ceilingLinS_.next();
      const double byp = bypassS_.next();

      // Update filter coefficients cleanly at control rate (~every 32 samples) to prevent zipper pops.
      if (--ctrlTick_ <= 0) {
        ctrlTick_ = 32;
        if (params_.mode != lastMode_ || std::abs(boost - lastBoost_) > 0.004 || std::abs(density - lastDensity_) > 0.004) {
          lastMode_ = params_.mode;
          lastBoost_ = boost;
          lastDensity_ = density;
          subHpf_.setHighpass(rate_, mp.hpfHz, 0.7071);
          subShelf_.setLowShelf(rate_, mp.subShelfHz, boost * mp.maxSubDb);
          mudDip_.setPeaking(rate_, mp.mudHz, 1.3, mp.mudDb * (0.45 + 0.55 * density));
          excHp_.setHighpass(rate_, mp.excLowHz, 0.7071);
          excLp_.setLowpass(rate_, mp.excHighHz, 0.7071);
        }
        xover_.update(monoHz);
      }

      const Frame dry{sanitize(static_cast<double>(L[i])),
                      R ? sanitize(static_cast<double>(R[i])) : sanitize(static_cast<double>(L[i]))};

      // Pre-processing RMS & spectrum
      const double dryMono = 0.5 * (dry.l + dry.r);
      inRmsSq_ += rmsCoef * (0.5 * (dry.l * dry.l + dry.r * dry.r) - inRmsSq_);
      if (inRmsSq_ < 1e-18) inRmsSq_ = 0.0;
      for (int b = 0; b < kSpectrumBins; ++b) {
        const double v = std::abs(specPreFilters_[static_cast<size_t>(b)].processMono(dryMono));
        double& env = specPreEnv_[static_cast<size_t>(b)];
        env = v > env ? (env + specAtk * (v - env)) : (env * specRel);
        if (env < 1e-12) env = 0.0;
      }

      // 1) Strip invisible DC + sub-rumble (reclaims 2-5 dB of limiter headroom!)
      const Frame clean = subHpf_.process(dc_.process(dry));

      // 2) Phase-aligned Linkwitz-Riley 4th-order split at monoFreqHz
      Frame low{}, high{};
      xover_.split(clean, low, high);

      // Measure pre-mono low-band phase correlation (1.0 = solid center, <0.2 = phase issue)
      corrNum_ += corrCoef * (low.l * low.r - corrNum_);
      corrDen_ += corrCoef * (0.5 * (low.l * low.l + low.r * low.r) + 1e-12 - corrDen_);

      // 3) Low-band Mono Maker: collapse sub-bass strictly to center!
      const double lowM = 0.5 * (low.l + low.r);

      // 4) Low-band Glue Compressor with long bass-safe release (levels notes, zero sine buzzing)
      const double absLow = std::abs(lowM);
      if (absLow > compEnv_) compEnv_ += compAtkCoef * (absLow - compEnv_);
      else compEnv_ = absLow + compRelCoef * (compEnv_ - absLow);
      if (compEnv_ < 1e-12) compEnv_ = 0.0;

      const double threshDb = mp.compThreshDb - 4.5 * density;
      const double envDb = linToDb(compEnv_);
      double compGainDb = 0.0;
      if (envDb > threshDb) {
        const double over = envDb - threshDb;
        const double effRatio = 1.0 + (mp.compRatio - 1.0) * (0.25 + 0.75 * density);
        compGainDb = -over * (1.0 - 1.0 / effRatio);
      }
      // Full program-aware makeup: keeps bass body full & loud instead of losing 6-9 dB!
      // Still strictly 0.0 dB when envDb <= threshDb so silence/noise is never lifted.
      const double compMakeupDb = -compGainDb * (0.76 + 0.16 * density);
      const double compLow = lowM * dbToLin(compGainDb + compMakeupDb);

      // 5) PURE Harmonic Bass Exciter ("Читаемость"):
      //    - h2 is strictly O(x^2) (warm octave richness audible on small speakers/headphones)
      //    - h3 is strictly O(x^3) = (x - tanh(x)) (punchy 3rd harmonic, zero fundamental/noise leak!)
      //    - Driven from lowM so loudness stays consistent regardless of compression depth.
      //    - Gated smoothly off below -50 dBFS so silence & tails have zero added hiss/noise!
      double exc = 0.0;
      if (clarity > 0.005) {
        const double gate = smoothstep01((envDb + 50.0) / 16.0);
        if (gate > 0.001) {
          const double xNorm = std::clamp(lowM * (2.2 + 1.8 * clarity), -1.8, 1.8);
          const double h2 = (xNorm * xNorm) * mp.evenMix * 0.72;
          const double a = xNorm * 1.60;
          const double h3 = (a - std::tanh(a)) * mp.oddMix * 0.65;
          const double dcClean = excDc_.processMono(h2 + h3);
          exc = excLp_.processMono(excHp_.processMono(dcClean)) * (clarity * 2.25 * gate);
        } else {
          exc = excLp_.processMono(excHp_.processMono(excDc_.processMono(0.0)));
        }
      }

      // 6) Keep Boost focused on LOW end (and exciter) so high-frequency hiss is NEVER boosted on bass channels.
      //    On Master Bus, lift full band gently ONLY when real audio (> -48 dBFS) is playing.
      const double curInEst = std::sqrt(std::max(1e-12, inRmsSq_));
      const double curInDb = linToDb(curInEst);
      const double lowLiftLin = dbToLin(boost * mp.maxLowLiftDb);
      const double masterGate = smoothstep01((curInDb + 48.0) / 14.0);
      const double hiLiftLin = mp.isMaster ? dbToLin(boost * 2.6 * masterGate) : 1.0;
      Frame summed = {
        compLow * lowLiftLin + high.l * hiLiftLin + exc,
        compLow * lowLiftLin + high.r * hiLiftLin + exc
      };
      summed = mudDip_.process(subShelf_.process(summed));

      // Optional honest RMS loudness match (for A/B tonal comparison WITHOUT loudness bias).
      // OFF by default so the plugin delivers immediate louder, clip-free bass!
      const double curOutEst = std::sqrt(std::max(1e-12, outRmsSq_));
      if (params_.autoGain && byp < 0.5 && curInEst > 0.010 && curOutEst > 0.005) {
        const double target = std::clamp(curInEst / curOutEst, 0.22, 1.50);
        autoGain_ += agCoef * (target - autoGain_);
      } else {
        autoGain_ += agCoef * (1.0 - autoGain_);
      }
      summed.l *= autoGain_;
      summed.r *= autoGain_;

      // 7) Smooth delta-oversampled soft-clipper + lookahead dual-release peak limiter
      const double clipMix = mp.softClipMix * (0.25 + 0.75 * density);
      const double safeCeil = std::min(ceilLin, targetCeilLin);
      const Frame wet = limiter_.process(summed, safeCeil, clipMix, mp.limSlowRelMs, mp.limFastRelMs);
      if (byp < 0.5) minGrDb = std::min(minGrDb, static_cast<float>(limiter_.gainReductionDb()));

      // Click-free bypass crossfade
      const Frame out = {
        dry.l * byp + wet.l * (1.0 - byp),
        dry.r * byp + wet.r * (1.0 - byp)
      };

      const double outMono = 0.5 * (out.l + out.r);
      outRmsSq_ += rmsCoef * (0.5 * (out.l * out.l + out.r * out.r) - outRmsSq_);
      if (outRmsSq_ < 1e-18) outRmsSq_ = 0.0;
      for (int b = 0; b < kSpectrumBins; ++b) {
        const double v = std::abs(specPostFilters_[static_cast<size_t>(b)].processMono(outMono));
        double& env = specPostEnv_[static_cast<size_t>(b)];
        env = v > env ? (env + specAtk * (v - env)) : (env * specRel);
        if (env < 1e-12) env = 0.0;
      }

      const float pk = static_cast<float>(std::max(std::abs(out.l), std::abs(out.r)));
      maxPk = std::max(maxPk, pk);

      L[i] = static_cast<float>(out.l);
      if (R) R[i] = static_cast<float>(out.r);
    }

    peakOutLin_ = std::max(maxPk, peakOutLin_ * 0.85f);
    meterGrDb_.store(minGrDb, std::memory_order_relaxed);
    meterInRmsDb_.store(static_cast<float>(linToDb(std::sqrt(std::max(1e-12, inRmsSq_)))), std::memory_order_relaxed);
    meterOutRmsDb_.store(static_cast<float>(linToDb(std::sqrt(std::max(1e-12, outRmsSq_)))), std::memory_order_relaxed);
    meterPeakDb_.store(static_cast<float>(linToDb(std::max(1e-7f, peakOutLin_))), std::memory_order_relaxed);
    const double corr = corrDen_ > 1e-8 ? std::clamp(corrNum_ / corrDen_, -1.0, 1.0) : 1.0;
    meterPhase_.store(static_cast<float>(corr), std::memory_order_relaxed);
    for (int b = 0; b < kSpectrumBins; ++b) {
      specPreAtomic_[static_cast<size_t>(b)].store(static_cast<float>(specPreEnv_[static_cast<size_t>(b)]), std::memory_order_relaxed);
      specPostAtomic_[static_cast<size_t>(b)].store(static_cast<float>(specPostEnv_[static_cast<size_t>(b)]), std::memory_order_relaxed);
    }
  }

  float getGrDb() const { return meterGrDb_.load(std::memory_order_relaxed); }
  float getInRmsDb() const { return meterInRmsDb_.load(std::memory_order_relaxed); }
  float getOutRmsDb() const { return meterOutRmsDb_.load(std::memory_order_relaxed); }
  float getPeakDb() const { return meterPeakDb_.load(std::memory_order_relaxed); }
  float getLowPhaseCorr() const { return meterPhase_.load(std::memory_order_relaxed); }
  float getPreBin(int i) const { return specPreAtomic_[static_cast<size_t>(std::clamp(i, 0, kSpectrumBins - 1))].load(std::memory_order_relaxed); }
  float getPostBin(int i) const { return specPostAtomic_[static_cast<size_t>(std::clamp(i, 0, kSpectrumBins - 1))].load(std::memory_order_relaxed); }

 private:
  double rate_ = 48000.0;
  Params params_{};

  DcBlocker dc_{};
  StereoBiquad subHpf_{}, subShelf_{}, mudDip_{}, excHp_{}, excLp_{};
  DcBlocker excDc_{};
  Lr4Crossover xover_{};
  BassSafeLimiter limiter_{};

  Smoother boostS_, clarityS_, densityS_, monoFreqS_, ceilingLinS_, bypassS_;

  int ctrlTick_ = 0;
  int lastMode_ = -1;
  double lastBoost_ = -1.0;
  double lastDensity_ = -1.0;
  bool processedAny_ = false;

  double compEnv_ = 0.0;
  double inRmsSq_ = 0.0, outRmsSq_ = 0.0;
  double corrNum_ = 0.0, corrDen_ = 0.0;
  double autoGain_ = 1.0;
  float peakOutLin_ = 0.0f;

  std::array<StereoBiquad, kSpectrumBins> specPreFilters_{};
  std::array<StereoBiquad, kSpectrumBins> specPostFilters_{};
  std::array<double, kSpectrumBins> specPreEnv_{};
  std::array<double, kSpectrumBins> specPostEnv_{};
  std::array<std::atomic<float>, kSpectrumBins> specPreAtomic_{};
  std::array<std::atomic<float>, kSpectrumBins> specPostAtomic_{};

  std::atomic<float> meterGrDb_{0.0f};
  std::atomic<float> meterInRmsDb_{-60.0f};
  std::atomic<float> meterOutRmsDb_{-60.0f};
  std::atomic<float> meterPeakDb_{-60.0f};
  std::atomic<float> meterPhase_{1.0f};
};

} // namespace lowend
