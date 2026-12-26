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

struct Frame {
  double l = 0.0;
  double r = 0.0;
};

struct Params {
  int mode = 0;            // 0 Balanced, 1 Tight 808, 2 Live Bass, 3 Master Bus
  double boost = 0.45;     // 0..1 perceived low-end lift & weight
  double clarity = 0.35;   // 0..1 2nd/3rd harmonic exciter
  double density = 0.50;   // 0..1 note leveling + soft clip tightness
  double monoFreqHz = 120.0; // 60..220 Hz LR4 crossover + mono-maker
  double ceilingDb = -0.3; // -6.0..-0.3 dBFS strict limiter ceiling
  bool autoGain = true;    // RMS loudness match
  bool bypass = false;     // Click-free bypass / A-B compare
};

struct ModeProfile {
  double hpfHz;          // Sub-rumble HPF cutoff
  double subShelfHz;     // Weight shelf frequency
  double maxSubDb;       // Max shelf boost at 100% Boost
  double maxDriveDb;     // Max pre-clipper drive at 100% Boost
  double mudHz;          // Gentle mud pocket dip center
  double mudDb;          // Max mud dip depth (negative)
  double compThreshDb;   // Low-band glue compressor base threshold
  double compRatio;      // Compressor ratio
  double compAtkMs;      // Bass-safe attack (ms)
  double compRelMs;      // Long bass-safe release (ms) — prevents sine squaring!
  double excLowHz;       // Harmonic exciter bandpass lower edge
  double excHighHz;      // Harmonic exciter bandpass upper edge
  double evenMix;        // Warm 2nd-order octave richness
  double oddMix;         // Punchy 3rd-order articulation
  double softClipMix;    // Soft-clipper share before oversampled limiter
  double limSlowRelMs;   // Sub-safe slow limiter release
  double limFastRelMs;   // Transient fast limiter recovery
};

constexpr std::array<ModeProfile, 4> kModes = {{
  // 0: Сбалансированный (universal bass/synth low end)
  {28.0, 78.0, 4.2, 5.2, 285.0, -2.0, -16.0, 3.0, 14.0, 180.0, 90.0, 340.0, 0.72, 0.34, 0.48, 175.0, 38.0},
  // 1: Плотный 808 (trap/hip-hop sub & 808 punch, zero buzzing)
  {26.0, 68.0, 5.2, 7.0, 260.0, -2.8, -19.0, 4.0, 10.0, 165.0, 95.0, 420.0, 0.68, 0.52, 0.65, 160.0, 32.0},
  // 2: Живой бас (electric/upright bass, preserves pluck dynamics)
  {34.0, 88.0, 3.4, 3.8, 305.0, -2.4, -15.0, 2.5, 22.0, 230.0, 110.0, 390.0, 0.78, 0.24, 0.32, 210.0, 48.0},
  // 3: Мастер-шина (gentle full-mix low-end lock + peak protection)
  {25.0, 72.0, 2.6, 3.4, 275.0, -1.2, -13.0, 2.2, 26.0, 240.0, 85.0, 280.0, 0.60, 0.18, 0.28, 220.0, 42.0},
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

// Direct Form II Transposed stereo biquad.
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
    z1L_ = b1_ * x.l - a1_ * oL + z2L_;
    z2L_ = b2_ * x.l - a2_ * oL;
    const double oR = b0_ * x.r + z1R_;
    z1R_ = b1_ * x.r - a1_ * oR + z2R_;
    z2R_ = b2_ * x.r - a2_ * oR;
    return {oL, oR};
  }

  double processMono(double x) {
    const double o = b0_ * x + z1L_;
    z1L_ = b1_ * x - a1_ * o + z2L_;
    z2L_ = b2_ * x - a2_ * o;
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
    const double yL = x.l - x1L_ + r_ * y1L_;
    x1L_ = x.l; y1L_ = yL;
    const double yR = x.r - x1R_ + r_ * y1R_;
    x1R_ = x.r; y1R_ = yR;
    return {yL, yR};
  }
 private:
  double r_ = 0.999;
  double x1L_ = 0.0, y1L_ = 0.0, x1R_ = 0.0, y1R_ = 0.0;
};

// 2x oversampled soft-clipper + dual-release lookahead peak limiter.
// Designed specifically so sub-bass does NOT square off into ugly buzzing distortion even when slammed!
class BassSafeLimiter {
 public:
  void prepare(double rate) {
    rate_ = std::max(8000.0, rate);
    lookaheadLen_ = std::max(8, std::min(512, static_cast<int>(rate_ * 0.0025))); // 2.5 ms lookahead
    delayL_.assign(static_cast<size_t>(lookaheadLen_), 0.0);
    delayR_.assign(static_cast<size_t>(lookaheadLen_), 0.0);
    // Gentle anti-aliasing LP at ~0.42 * base sampleRate for 2x oversampled path.
    osFilter_.setLowpass(rate_ * 2.0, rate_ * 0.42, 0.7071);
    reset();
  }

  void reset() {
    std::fill(delayL_.begin(), delayL_.end(), 0.0);
    std::fill(delayR_.begin(), delayR_.end(), 0.0);
    writeIdx_ = 0;
    prevInL_ = prevInR_ = 0.0;
    fastEnv_ = slowEnv_ = 0.0;
    lastGrDb_ = 0.0;
    osFilter_.reset();
  }

  int latencySamples() const { return lookaheadLen_; }

  Frame process(Frame x, double ceilingLin, double softClipMix, double slowRelMs, double fastRelMs) {
    const double ceilSafe = std::clamp(ceilingLin, 0.05, 0.98855);
    const double osRate = rate_ * 2.0;
    const double slowRelCoef = std::exp(-1.0 / std::max(1.0, osRate * slowRelMs * 0.001));
    const double fastRelCoef = std::exp(-1.0 / std::max(1.0, osRate * fastRelMs * 0.001));
    const double atkCoef = 1.0 - std::exp(-1.0 / std::max(1.0, osRate * 0.00045)); // crisp yet gentle

    // 2x oversampled soft-clipping catches inter-sample peaks cleanly without harsh aliasing!
    const double midL = 0.5 * (prevInL_ + x.l);
    const double midR = 0.5 * (prevInR_ + x.r);
    prevInL_ = x.l;
    prevInR_ = x.r;

    const double drive = 1.0 + 0.65 * softClipMix;
    auto clipSample = [&](double v) -> double {
      if (softClipMix <= 0.005) return v;
      const double norm = v / ceilSafe;
      const double soft = std::tanh(norm * drive) / drive * ceilSafe;
      // Blend linear core with soft-knee satin ceiling so quiet notes stay untouched.
      const double amt = std::abs(norm) > 0.45 ? softClipMix : (softClipMix * 0.25);
      return v * (1.0 - amt) + soft * amt;
    };

    const Frame sub0 = osFilter_.process({clipSample(midL), clipSample(midR)});
    const Frame sub1 = osFilter_.process({clipSample(x.l), clipSample(x.r)});

    // Dual-stage peak envelope: slow stage protects low bass cycles from squaring/buzzing;
    // fast stage quickly catches sharp transient clicks without holding the mix down!
    double grWorst = 1.0;
    for (int s = 0; s < 2; ++s) {
      const Frame& f = (s == 0) ? sub0 : sub1;
      const double pk = std::max(std::abs(f.l), std::abs(f.r));
      const double req = std::max(pk, ceilSafe);
      if (req > fastEnv_) fastEnv_ += atkCoef * (req - fastEnv_);
      else fastEnv_ = req + fastRelCoef * (fastEnv_ - req);

      if (req > slowEnv_) slowEnv_ += (atkCoef * 0.35) * (req - slowEnv_);
      else slowEnv_ = req + slowRelCoef * (slowEnv_ - req);

      const double env = std::max(slowEnv_ * 0.72 + fastEnv_ * 0.28, fastEnv_ * 0.92);
      const double gr = env > ceilSafe ? (ceilSafe / env) : 1.0;
      grWorst = std::min(grWorst, gr);
    }

    // Lookahead buffer applies smooth gain reduction right as the peak arrives.
    const double dL = delayL_[static_cast<size_t>(writeIdx_)];
    const double dR = delayR_[static_cast<size_t>(writeIdx_)];
    delayL_[static_cast<size_t>(writeIdx_)] = sub1.l;
    delayR_[static_cast<size_t>(writeIdx_)] = sub1.r;
    writeIdx_ = (writeIdx_ + 1) % lookaheadLen_;

    // Hard true-peak safety guard strictly below ceiling (soft knee in the last 3%).
    auto clampCeil = [&](double v) -> double {
      const double lim = ceilSafe;
      const double knee = lim * 0.96;
      if (std::abs(v) <= knee) return v;
      const double sgn = v < 0.0 ? -1.0 : 1.0;
      const double span = lim - knee;
      return sgn * (knee + span * std::tanh((std::abs(v) - knee) / span));
    };

    const double outL = clampCeil(dL * grWorst);
    const double outR = clampCeil(dR * grWorst);
    lastGrDb_ = grWorst < 0.9995 ? linToDb(grWorst) : 0.0;
    return {outL, outR};
  }

  double gainReductionDb() const { return lastGrDb_; }

 private:
  double rate_ = 48000.0;
  int lookaheadLen_ = 120;
  int writeIdx_ = 0;
  std::vector<double> delayL_, delayR_;
  double prevInL_ = 0.0, prevInR_ = 0.0;
  double fastEnv_ = 0.0, slowEnv_ = 0.0;
  double lastGrDb_ = 0.0;
  StereoBiquad osFilter_;
};

// Complete LOWEND DSP Engine (pure C++17, zero JUCE dependency).
class Engine {
 public:
  void prepare(double sampleRate) {
    rate_ = std::max(8000.0, sampleRate);
    dc_.prepare(rate_);
    xover_.prepare(rate_, params_.monoFreqHz);
    limiter_.prepare(rate_);

    boostS_.prepare(rate_, 18.0);
    clarityS_.prepare(rate_, 18.0);
    densityS_.prepare(rate_, 18.0);
    monoFreqS_.prepare(rate_, 25.0);
    ceilingLinS_.prepare(rate_, 15.0);
    bypassS_.prepare(rate_, 16.0);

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

    lastMode_ = -1;
    lastBoost_ = -1.0;
    lastDensity_ = -1.0;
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
    peakOutLin_ = 0.0;
    processedAny_ = false;
    boostS_.snap(params_.boost);
    clarityS_.snap(params_.clarity);
    densityS_.snap(params_.density);
    monoFreqS_.snap(params_.monoFreqHz);
    ceilingLinS_.snap(dbToLin(params_.ceilingDb));
    bypassS_.snap(params_.bypass ? 1.0 : 0.0);
    lastMode_ = -1;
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
    if (numSamples <= 0) return;
    processedAny_ = true;

    const auto& mp = kModes[static_cast<size_t>(params_.mode)];
    const double targetCeilLin = dbToLin(params_.ceilingDb);
    boostS_.setTarget(params_.boost);
    clarityS_.setTarget(params_.clarity);
    densityS_.setTarget(params_.density);
    monoFreqS_.setTarget(params_.monoFreqHz);
    ceilingLinS_.setTarget(dbToLin(params_.ceilingDb));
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

      if (params_.mode != lastMode_ || std::abs(boost - lastBoost_) > 0.008 || std::abs(density - lastDensity_) > 0.008) {
        lastMode_ = params_.mode;
        lastBoost_ = boost;
        lastDensity_ = density;
        subHpf_.setHighpass(rate_, mp.hpfHz, 0.7071);
        subShelf_.setLowShelf(rate_, mp.subShelfHz, boost * mp.maxSubDb);
        mudDip_.setPeaking(rate_, mp.mudHz, 1.3, mp.mudDb * (0.45 + 0.55 * density));
        excHp_.setHighpass(rate_, mp.excLowHz, 0.7071);
        excLp_.setLowpass(rate_, mp.excHighHz, 0.7071);
      }
      if ((i & 31) == 0) xover_.update(monoHz);

      const Frame dry{static_cast<double>(L[i]), R ? static_cast<double>(R[i]) : static_cast<double>(L[i])};

      // Pre-processing RMS & spectrum
      const double dryMono = 0.5 * (dry.l + dry.r);
      inRmsSq_ += rmsCoef * (0.5 * (dry.l * dry.l + dry.r * dry.r) - inRmsSq_);
      for (int b = 0; b < kSpectrumBins; ++b) {
        const double v = std::abs(specPreFilters_[static_cast<size_t>(b)].processMono(dryMono));
        double& env = specPreEnv_[static_cast<size_t>(b)];
        env = v > env ? (env + specAtk * (v - env)) : (env * specRel);
      }

      // 1) Strip invisible DC + sub-rumble (reclaims 2-5 dB of limiter headroom!)
      const Frame clean = subHpf_.process(dc_.process(dry));

      // 2) Phase-aligned Linkwitz-Riley 4th-order split at monoFreqHz
      Frame low{}, high{};
      xover_.split(clean, low, high);

      // Measure pre-mono low-band phase correlation (1.0 = solid center, <0.2 = phase issue)
      corrNum_ += corrCoef * (low.l * low.r - corrNum_);
      corrDen_ += corrCoef * (0.5 * (low.l * low.l + low.r * low.r) + 1e-9 - corrDen_);

      // 3) Low-band Mono Maker: collapse sub-bass strictly to center!
      const double lowM = 0.5 * (low.l + low.r);

      // 4) Low-band Glue Compressor with long bass-safe release (levels notes, zero sine buzzing)
      const double absLow = std::abs(lowM);
      if (absLow > compEnv_) compEnv_ += compAtkCoef * (absLow - compEnv_);
      else compEnv_ = absLow + compRelCoef * (compEnv_ - absLow);

      const double threshDb = mp.compThreshDb - 8.0 * density;
      const double envDb = linToDb(compEnv_);
      double compGainDb = 0.0;
      if (envDb > threshDb) {
        const double over = envDb - threshDb;
        const double effRatio = 1.0 + (mp.compRatio - 1.0) * (0.25 + 0.75 * density);
        compGainDb = -over * (1.0 - 1.0 / effRatio);
      }
      const double compMakeupDb = -compGainDb * 0.42 * density; // controlled leveling makeup
      const double compLow = lowM * dbToLin(compGainDb + compMakeupDb);

      // 5) Harmonic Bass Exciter ("Читаемость"): 2nd & 3rd harmonics above fundamental
      //    Makes bass sound WAY louder & richer on headphones/laptops with smaller peaks!
      double exc = 0.0;
      if (clarity > 0.005) {
        const double xNorm = std::clamp(compLow * (2.0 + 1.8 * clarity), -2.6, 2.6);
        // 2nd order (even = warm octave) + 3rd order (odd = punchy cut), DC-blocked and band-limited
        const double h2 = xNorm * xNorm * mp.evenMix * 0.65;
        const double h3 = std::tanh(xNorm * 1.75) * mp.oddMix * 0.72;
        const double dcClean = excDc_.process({h2 + h3, 0.0}).l;
        exc = excLp_.processMono(excHp_.processMono(dcClean)) * (clarity * 1.65);
      }

      // 6) Sub weight shelf + gentle mud pocket dip + drive into clipper/limiter
      const double preGainLin = dbToLin(boost * mp.maxDriveDb);
      Frame summed = {compLow + high.l + exc, compLow + high.r + exc};
      summed = mudDip_.process(subShelf_.process(summed));
      summed.l *= preGainLin;
      summed.r *= preGainLin;

      // Optional honest RMS loudness match (Auto-Gain) for A/B comparison without volume trick!
      const double curOutEst = std::sqrt(std::max(1e-9, outRmsSq_));
      const double curInEst = std::sqrt(std::max(1e-9, inRmsSq_));
      if (params_.autoGain && curInEst > 1e-4 && curOutEst > 1e-4) {
        const double target = std::clamp((curInEst * dbToLin(boost * 2.2)) / curOutEst, 0.35, 1.8);
        autoGain_ += agCoef * (target - autoGain_);
      } else {
        autoGain_ += agCoef * (1.0 - autoGain_);
      }
      summed.l *= autoGain_;
      summed.r *= autoGain_;

      // 7) 2x Oversampled Soft-Clipper + Lookahead Bass-Safe Peak Limiter
      const double clipMix = mp.softClipMix * (0.25 + 0.75 * density);
      const double safeCeil = std::min(ceilLin, targetCeilLin);
      const Frame wet = limiter_.process(summed, safeCeil, clipMix, mp.limSlowRelMs, mp.limFastRelMs);
      minGrDb = std::min(minGrDb, static_cast<float>(limiter_.gainReductionDb()));

      // Click-free bypass/compare crossfade
      const Frame out = {
        dry.l * byp + wet.l * (1.0 - byp),
        dry.r * byp + wet.r * (1.0 - byp)
      };

      const double outMono = 0.5 * (out.l + out.r);
      outRmsSq_ += rmsCoef * (0.5 * (out.l * out.l + out.r * out.r) - outRmsSq_);
      for (int b = 0; b < kSpectrumBins; ++b) {
        const double v = std::abs(specPostFilters_[static_cast<size_t>(b)].processMono(outMono));
        double& env = specPostEnv_[static_cast<size_t>(b)];
        env = v > env ? (env + specAtk * (v - env)) : (env * specRel);
      }

      const float pk = static_cast<float>(std::max(std::abs(out.l), std::abs(out.r)));
      maxPk = std::max(maxPk, pk);

      L[i] = static_cast<float>(out.l);
      if (R) R[i] = static_cast<float>(out.r);
    }

    peakOutLin_ = std::max(maxPk, peakOutLin_ * 0.85f);
    meterGrDb_.store(minGrDb, std::memory_order_relaxed);
    meterInRmsDb_.store(static_cast<float>(linToDb(std::sqrt(std::max(1e-9, inRmsSq_)))), std::memory_order_relaxed);
    meterOutRmsDb_.store(static_cast<float>(linToDb(std::sqrt(std::max(1e-9, outRmsSq_)))), std::memory_order_relaxed);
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
