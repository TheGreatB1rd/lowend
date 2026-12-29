#include "PluginEditor.h"
#include <cmath>

namespace {
const juce::Colour kBgTop(0xff121316);
const juce::Colour kBgBot(0xff261e20);
const juce::Colour kPanel(0xff19191d);
const juce::Colour kPanelAlt(0xff1e1c21);
const juce::Colour kLine(0xff393033);
const juce::Colour kText(0xfff1e9df);
const juce::Colour kMuted(0xffb5a9a3);
const juce::Colour kDim(0xff8e8079);
const juce::Colour kCopper(0xffe8b68b);
const juce::Colour kCopperDark(0xff362821);
const juce::Colour kCopperBorder(0xff8c5d44);
const juce::Colour kCopperText(0xffffdac0);
const juce::Colour kGuardGreen(0xff7ad39c);
const juce::Colour kWarnRed(0xffd06a5c);

constexpr const char* kModeLabels[4] = {
  "Сбалансированный", "Плотный 808", "Живой бас", "Мастер-шина"
};

juce::String u8(const char* s) { return juce::String::fromUTF8(s); }

void styleChip(juce::TextButton& b, bool active) {
  b.setColour(juce::TextButton::buttonColourId, active ? kCopperDark : kPanelAlt);
  b.setColour(juce::TextButton::buttonOnColourId, kCopperDark);
  b.setColour(juce::TextButton::textColourOffId, active ? kCopperText : kMuted);
  b.setColour(juce::TextButton::textColourOnId, kCopperText);
}

void styleSlider(juce::Slider& s) {
  s.setSliderStyle(juce::Slider::LinearHorizontal);
  s.setTextBoxStyle(juce::Slider::NoTextBox, false, 0, 0);
  s.setWantsKeyboardFocus(false);
  s.setMouseClickGrabsKeyboardFocus(false);
}

void styleCaption(juce::Label& l, const char* text) {
  l.setText(u8(text), juce::dontSendNotification);
  l.setFont(juce::Font(12.5f, juce::Font::bold));
  l.setColour(juce::Label::textColourId, kText);
  l.setJustificationType(juce::Justification::centredLeft);
}

void styleValue(juce::Label& l) {
  l.setFont(juce::Font(12.0f, juce::Font::plain));
  l.setColour(juce::Label::textColourId, kCopperText);
  l.setJustificationType(juce::Justification::centredRight);
}
} // namespace

LowendLookAndFeel::LowendLookAndFeel() {
  setColour(juce::ToggleButton::textColourId, kMuted);
  setColour(juce::ToggleButton::tickColourId, kGuardGreen);
  setColour(juce::ToggleButton::tickDisabledColourId, kDim);
}

void LowendLookAndFeel::drawLinearSlider(juce::Graphics& g, int x, int y, int width, int height,
                                         float sliderPos, float, float,
                                         juce::Slider::SliderStyle, juce::Slider&) {
  const float trackH = 6.0f;
  const float cy = y + height * 0.5f;
  const juce::Rectangle<float> track(static_cast<float>(x), cy - trackH * 0.5f,
                                     static_cast<float>(width), trackH);
  g.setColour(juce::Colour(0xff2a2528));
  g.fillRoundedRectangle(track, 3.0f);

  const float fillW = juce::jlimit(0.0f, static_cast<float>(width), sliderPos - static_cast<float>(x));
  if (fillW > 1.0f) {
    juce::ColourGradient grad(kCopperBorder, track.getX(), cy, kCopper, track.getX() + fillW, cy, false);
    g.setGradientFill(grad);
    g.fillRoundedRectangle(track.withWidth(fillW), 3.0f);
  }

  const float r = 7.5f;
  g.setColour(kCopperText);
  g.fillEllipse(sliderPos - r, cy - r, r * 2.0f, r * 2.0f);
  g.setColour(kCopperBorder);
  g.drawEllipse(sliderPos - r, cy - r, r * 2.0f, r * 2.0f, 1.5f);
}

void LowendLookAndFeel::drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& bg,
                                             bool isOver, bool isDown) {
  auto r = b.getLocalBounds().toFloat().reduced(0.5f);
  const bool active = (bg == kCopperDark);
  g.setColour(isDown ? bg.brighter(0.12f) : (isOver ? bg.brighter(0.06f) : bg));
  g.fillRoundedRectangle(r, 8.0f);
  g.setColour(active ? kCopperBorder : kLine);
  g.drawRoundedRectangle(r, 8.0f, active ? 1.4f : 1.0f);
}

juce::Font LowendLookAndFeel::getTextButtonFont(juce::TextButton&, int buttonHeight) {
  return juce::Font(juce::jmin(12.5f, static_cast<float>(buttonHeight) * 0.44f), juce::Font::bold);
}

LowendSpectrumComponent::LowendSpectrumComponent(LowendAudioProcessor& p) : processor_(p) {
  setOpaque(true);
}

void LowendSpectrumComponent::refresh() {
  for (int i = 0; i < lowend::kSpectrumBins; ++i) {
    const float preRaw = processor_.getPreBin(i);
    const float postRaw = processor_.getPostBin(i);
    pre_[static_cast<size_t>(i)] += 0.35f * (preRaw - pre_[static_cast<size_t>(i)]);
    post_[static_cast<size_t>(i)] += 0.35f * (postRaw - post_[static_cast<size_t>(i)]);
  }
  grDb_ = processor_.getGrDb();
  phaseCorr_ = processor_.getLowPhaseCorr();
  ceilingDb_ = processor_.apvts.getRawParameterValue("CeilingDb")->load();
  repaint();
}

void LowendSpectrumComponent::paint(juce::Graphics& g) {
  const auto full = getLocalBounds().toFloat();
  g.fillAll(juce::Colour(0xff141317));
  g.setColour(kLine);
  g.drawRoundedRectangle(full.reduced(0.5f), 8.0f, 1.0f);

  const auto plot = full.reduced(14.0f, 14.0f).withTrimmedBottom(14.0f).withTrimmedRight(165.0f);

  // Subtle log frequency grid lines (30 / 60 / 120 / 250 / 500 Hz)
  static constexpr double kGridHz[5] = {30.0, 60.0, 120.0, 250.0, 500.0};
  static constexpr const char* kGridLbl[5] = {"30", "60", "120", "250", "500"};
  g.setFont(juce::Font(9.5f, juce::Font::plain));
  for (int i = 0; i < 5; ++i) {
    const float t = static_cast<float>(std::log(kGridHz[i] / lowend::kSpecMinHz)
                                       / std::log(lowend::kSpecMaxHz / lowend::kSpecMinHz));
    const float gx = plot.getX() + t * plot.getWidth();
    g.setColour(juce::Colour(0x28ffffff));
    g.drawVerticalLine(static_cast<int>(gx), plot.getY(), plot.getBottom());
    g.setColour(kDim);
    g.drawText(kGridLbl[i], static_cast<int>(gx) - 16, static_cast<int>(plot.getBottom()) + 1,
               32, 13, juce::Justification::centred);
  }

  // Dual spectrum bars: Pre (muted gray) behind Post (warm copper)
  const float barW = plot.getWidth() / static_cast<float>(lowend::kSpectrumBins);
  auto toNorm = [](float lin) -> float {
    const float db = 20.0f * std::log10(std::max(1e-5f, lin * 2.8f));
    return juce::jlimit(0.0f, 1.0f, (db + 48.0f) / 48.0f);
  };

  for (int i = 0; i < lowend::kSpectrumBins; ++i) {
    const float x = plot.getX() + i * barW + 1.5f;
    const float w = juce::jmax(2.0f, barW - 3.0f);

    const float preH = toNorm(pre_[static_cast<size_t>(i)]) * plot.getHeight();
    if (preH > 1.0f) {
      g.setColour(juce::Colour(0x55a89fa3));
      g.fillRoundedRectangle(x, plot.getBottom() - preH, w, preH, 2.0f);
    }

    const float postH = toNorm(post_[static_cast<size_t>(i)]) * plot.getHeight();
    if (postH > 1.0f) {
      juce::ColourGradient cg(kCopper.withAlpha(0.85f), x, plot.getBottom() - postH,
                              kCopperBorder.withAlpha(0.45f), x, plot.getBottom(), false);
      g.setGradientFill(cg);
      g.fillRoundedRectangle(x + 1.0f, plot.getBottom() - postH, juce::jmax(1.0f, w - 2.0f), postH, 2.0f);
    }
  }

  // Vertical crossover indicator line ("Моно-низ")
  const float monoHz = processor_.apvts.getRawParameterValue("MonoFreq")->load();
  const float mt = static_cast<float>(std::log(monoHz / lowend::kSpecMinHz)
                                      / std::log(lowend::kSpecMaxHz / lowend::kSpecMinHz));
  const float mx = plot.getX() + juce::jlimit(0.0f, 1.0f, mt) * plot.getWidth();
  g.setColour(kCopper.withAlpha(0.70f));
  g.drawLine(mx, plot.getY(), mx, plot.getBottom(), 1.5f);

  // Right-side clear plain-Russian status readout
  const int sx = static_cast<int>(plot.getRight()) + 16;
  const int sw = static_cast<int>(full.getRight()) - sx - 12;
  g.setColour(juce::Colour(0x28ffffff));
  g.drawVerticalLine(sx - 8, full.getY() + 14.0f, full.getBottom() - 14.0f);

  const bool heavyGr = grDb_ < -6.0f;
  g.setFont(juce::Font(10.0f, juce::Font::bold));
  g.setColour(kDim);
  g.drawText(u8("СРЕЗ ПИКОВ"), sx, 16, sw, 14, juce::Justification::centredLeft);
  g.setFont(juce::Font(16.0f, juce::Font::bold));
  g.setColour(heavyGr ? kWarnRed : (grDb_ < -0.2f ? kCopper : kGuardGreen));
  g.drawText(juce::String(grDb_, 1) + u8(" дБ"), sx, 30, sw, 20, juce::Justification::centredLeft);

  // Simple visual GR bar
  const float grFrac = juce::jlimit(0.0f, 1.0f, -grDb_ / 12.0f);
  g.setColour(juce::Colour(0xff2a2528));
  g.fillRoundedRectangle(static_cast<float>(sx), 54.0f, static_cast<float>(sw), 6.0f, 3.0f);
  if (grFrac > 0.01f) {
    g.setColour(heavyGr ? kWarnRed : kCopper);
    g.fillRoundedRectangle(static_cast<float>(sx), 54.0f, static_cast<float>(sw) * grFrac, 6.0f, 3.0f);
  }

  g.setFont(juce::Font(10.0f, juce::Font::bold));
  g.setColour(kDim);
  g.drawText(u8("МОНО-ЦЕНТР"), sx, 72, sw, 14, juce::Justification::centredLeft);
  const bool goodPhase = phaseCorr_ >= 0.45f;
  g.setFont(juce::Font(12.5f, juce::Font::bold));
  g.setColour(goodPhase ? kGuardGreen : kCopper);
  g.drawText(goodPhase ? u8("чистый") : u8("выровнен"), sx, 86, sw, 18, juce::Justification::centredLeft);

  g.setFont(juce::Font(10.0f, juce::Font::bold));
  g.setColour(kDim);
  g.drawText(u8("ПОТОЛОК"), sx, 112, sw, 14, juce::Justification::centredLeft);
  g.setFont(juce::Font(12.5f, juce::Font::bold));
  g.setColour(kText);
  g.drawText(juce::String(ceilingDb_, 1) + " dBFS", sx, 126, sw, 18, juce::Justification::centredLeft);
}

LowendAudioProcessorEditor::LowendAudioProcessorEditor(LowendAudioProcessor& p)
    : AudioProcessorEditor(&p), processor_(p), spectrum_(p) {
  setLookAndFeel(&lnf_);

  compareBtn_.setButtonText(u8("Сравнить A"));
  compareBtn_.onClick = [this] {
    processor_.toggleCompareAB();
    updateLabelsAndButtons();
  };
  addAndMakeVisible(compareBtn_);

  powerBtn_.setButtonText(u8("Вкл"));
  powerBtn_.onClick = [this] {
    const bool cur = processor_.getBoolParam("Bypass");
    processor_.setBoolParam("Bypass", !cur);
    updateLabelsAndButtons();
  };
  addAndMakeVisible(powerBtn_);

  for (int i = 0; i < 4; ++i) {
    auto btn = std::make_unique<juce::TextButton>(u8(kModeLabels[i]));
    btn->onClick = [this, i] {
      processor_.setChoiceParam("Mode", i);
      updateLabelsAndButtons();
    };
    addAndMakeVisible(*btn);
    modeBtns_[static_cast<size_t>(i)] = std::move(btn);
  }

  addAndMakeVisible(spectrum_);

  styleSlider(boostSlider_);
  styleSlider(claritySlider_);
  styleSlider(densitySlider_);
  styleSlider(monoFreqSlider_);
  styleSlider(ceilingSlider_);
  addAndMakeVisible(boostSlider_);
  addAndMakeVisible(claritySlider_);
  addAndMakeVisible(densitySlider_);
  addAndMakeVisible(monoFreqSlider_);
  addAndMakeVisible(ceilingSlider_);

  styleCaption(boostLbl_, "Подъём");
  styleCaption(clarityLbl_, "Читаемость");
  styleCaption(densityLbl_, "Плотность");
  styleCaption(monoFreqLbl_, "Моно-низ");
  styleCaption(ceilingLbl_, "Потолок");
  addAndMakeVisible(boostLbl_);
  addAndMakeVisible(clarityLbl_);
  addAndMakeVisible(densityLbl_);
  addAndMakeVisible(monoFreqLbl_);
  addAndMakeVisible(ceilingLbl_);

  styleValue(boostVal_);
  styleValue(clarityVal_);
  styleValue(densityVal_);
  styleValue(monoFreqVal_);
  styleValue(ceilingVal_);
  addAndMakeVisible(boostVal_);
  addAndMakeVisible(clarityVal_);
  addAndMakeVisible(densityVal_);
  addAndMakeVisible(monoFreqVal_);
  addAndMakeVisible(ceilingVal_);

  autoGainToggle_.setButtonText(u8("Честный уровень (A/B)"));
  addAndMakeVisible(autoGainToggle_);

  rmsReadout_.setFont(juce::Font(11.5f, juce::Font::plain));
  rmsReadout_.setColour(juce::Label::textColourId, kMuted);
  rmsReadout_.setJustificationType(juce::Justification::centredRight);
  addAndMakeVisible(rmsReadout_);

  boostAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "Boost", boostSlider_);
  clarityAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "Clarity", claritySlider_);
  densityAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "Density", densitySlider_);
  monoFreqAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "MonoFreq", monoFreqSlider_);
  ceilingAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(p.apvts, "CeilingDb", ceilingSlider_);
  autoGainAtt_ = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(p.apvts, "AutoGain", autoGainToggle_);

  disableFocusRecursive(*this);
  setSize(680, 470);
  updateLabelsAndButtons();
  startTimerHz(24);
}

LowendAudioProcessorEditor::~LowendAudioProcessorEditor() {
  stopTimer();
  setLookAndFeel(nullptr);
}

void LowendAudioProcessorEditor::disableFocusRecursive(juce::Component& c) {
  c.setWantsKeyboardFocus(false);
  c.setMouseClickGrabsKeyboardFocus(false);
  for (int i = 0; i < c.getNumChildComponents(); ++i) {
    if (auto* child = c.getChildComponent(i)) disableFocusRecursive(*child);
  }
}

void LowendAudioProcessorEditor::updateLabelsAndButtons() {
  const int mode = processor_.getChoiceParam("Mode");
  for (int i = 0; i < 4; ++i) styleChip(*modeBtns_[static_cast<size_t>(i)], i == mode);

  const bool isB = processor_.isCompareB();
  compareBtn_.setButtonText(u8(isB ? "Сравнить B" : "Сравнить A"));
  styleChip(compareBtn_, isB);

  const bool bypass = processor_.getBoolParam("Bypass");
  powerBtn_.setButtonText(u8(bypass ? "Выкл" : "Вкл"));
  styleChip(powerBtn_, !bypass);

  const int boostPct = juce::roundToInt(processor_.apvts.getRawParameterValue("Boost")->load() * 100.0f);
  const int clarityPct = juce::roundToInt(processor_.apvts.getRawParameterValue("Clarity")->load() * 100.0f);
  const int densityPct = juce::roundToInt(processor_.apvts.getRawParameterValue("Density")->load() * 100.0f);
  const int monoHz = juce::roundToInt(processor_.apvts.getRawParameterValue("MonoFreq")->load());
  const float ceilDb = processor_.apvts.getRawParameterValue("CeilingDb")->load();

  boostVal_.setText(juce::String(boostPct) + "%", juce::dontSendNotification);
  clarityVal_.setText(juce::String(clarityPct) + "%", juce::dontSendNotification);
  densityVal_.setText(juce::String(densityPct) + "%", juce::dontSendNotification);
  monoFreqVal_.setText(juce::String(monoHz) + u8(" Гц"), juce::dontSendNotification);
  ceilingVal_.setText(juce::String(ceilDb, 1) + u8(" дБ"), juce::dontSendNotification);
}

void LowendAudioProcessorEditor::timerCallback() {
  spectrum_.refresh();
  updateLabelsAndButtons();
  const float inDb = processor_.getInRmsDb();
  const float outDb = processor_.getOutRmsDb();
  const float pkDb = processor_.getPeakDb();
  const float deltaDb = outDb - inDb;
  const juce::String deltaStr = (deltaDb >= 0.0f ? "+" : "") + juce::String(deltaDb, 1);
  rmsReadout_.setText(
      u8("Вход ") + juce::String(inDb, 1) + u8(" → ") + juce::String(outDb, 1)
          + u8(" (") + deltaStr + u8(") · Пик ") + juce::String(pkDb, 1) + u8(" дБ"),
      juce::dontSendNotification);
}

void LowendAudioProcessorEditor::paint(juce::Graphics& g) {
  juce::ColourGradient bg(kBgTop, 0.0f, 0.0f, kBgBot, 0.0f, static_cast<float>(getHeight()), false);
  g.setGradientFill(bg);
  g.fillAll();

  // Header
  g.setColour(kText);
  g.setFont(juce::Font(22.0f, juce::Font::bold));
  g.drawText("LOWEND", 22, 14, 140, 28, juce::Justification::centredLeft);
  g.setColour(kDim);
  g.setFont(juce::Font(11.5f, juce::Font::plain));
  g.drawText(u8("Умный контроль баса без клипинга"), 126, 20, 290, 18, juce::Justification::centredLeft);

  // Mode card
  g.setColour(kPanel);
  g.fillRoundedRectangle(20.0f, 52.0f, 640.0f, 64.0f, 12.0f);
  g.setColour(kLine);
  g.drawRoundedRectangle(20.0f, 52.0f, 640.0f, 64.0f, 12.0f, 1.0f);
  g.setColour(kCopper);
  g.setFont(juce::Font(10.0f, juce::Font::bold));
  g.drawText(u8("РЕЖИМ"), 34, 59, 120, 14, juce::Justification::centredLeft);

  // Spectrum header label
  g.setColour(kDim);
  g.setFont(juce::Font(10.0f, juce::Font::bold));
  g.drawText(u8("СПЕКТР НИЗА (20 – 500 Гц)  ·  Серый = до, Медный = после"),
             24, 126, 480, 14, juce::Justification::centredLeft);

  // Controls card
  g.setColour(kPanel);
  g.fillRoundedRectangle(20.0f, 306.0f, 640.0f, 122.0f, 12.0f);
  g.setColour(kLine);
  g.drawRoundedRectangle(20.0f, 306.0f, 640.0f, 122.0f, 12.0f, 1.0f);
  g.setColour(juce::Colour(0x28ffffff));
  g.drawVerticalLine(340, 322.0f, 412.0f);
}

void LowendAudioProcessorEditor::resized() {
  compareBtn_.setBounds(486, 16, 102, 26);
  powerBtn_.setBounds(596, 16, 64, 26);

  const int mx = 34;
  const int mw = 148;
  for (int i = 0; i < 4; ++i) {
    modeBtns_[static_cast<size_t>(i)]->setBounds(mx + i * (mw + 6), 76, mw, 28);
  }

  spectrum_.setBounds(20, 142, 640, 152);

  // Left column: 3 sliders (Подъём, Читаемость, Плотность)
  const int lx = 36, lw = 286;
  boostLbl_.setBounds(lx, 314, 160, 16);
  boostVal_.setBounds(lx + lw - 70, 314, 70, 16);
  boostSlider_.setBounds(lx, 329, lw, 18);

  clarityLbl_.setBounds(lx, 350, 160, 16);
  clarityVal_.setBounds(lx + lw - 70, 350, 70, 16);
  claritySlider_.setBounds(lx, 365, lw, 18);

  densityLbl_.setBounds(lx, 386, 160, 16);
  densityVal_.setBounds(lx + lw - 70, 386, 70, 16);
  densitySlider_.setBounds(lx, 401, lw, 18);

  // Right column: 2 sliders (Моно-низ, Потолок)
  const int rx = 358, rw = 286;
  monoFreqLbl_.setBounds(rx, 326, 160, 16);
  monoFreqVal_.setBounds(rx + rw - 80, 326, 80, 16);
  monoFreqSlider_.setBounds(rx, 343, rw, 20);

  ceilingLbl_.setBounds(rx, 374, 160, 16);
  ceilingVal_.setBounds(rx + rw - 80, 374, 80, 16);
  ceilingSlider_.setBounds(rx, 391, rw, 20);

  autoGainToggle_.setBounds(22, 436, 290, 24);
  rmsReadout_.setBounds(340, 436, 320, 24);
}
