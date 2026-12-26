#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>
#include "PluginProcessor.h"

class LowendLookAndFeel : public juce::LookAndFeel_V4 {
 public:
  LowendLookAndFeel();
  void drawLinearSlider(juce::Graphics&, int x, int y, int width, int height,
                        float sliderPos, float minSliderPos, float maxSliderPos,
                        juce::Slider::SliderStyle, juce::Slider&) override;
  void drawButtonBackground(juce::Graphics&, juce::Button&, const juce::Colour&,
                            bool isMouseOver, bool isButtonDown) override;
  juce::Font getTextButtonFont(juce::TextButton&, int buttonHeight) override;
};

class LowendSpectrumComponent : public juce::Component {
 public:
  explicit LowendSpectrumComponent(LowendAudioProcessor& p);
  void refresh();
  void paint(juce::Graphics&) override;

 private:
  LowendAudioProcessor& processor_;
  std::array<float, lowend::kSpectrumBins> pre_{};
  std::array<float, lowend::kSpectrumBins> post_{};
  float grDb_ = 0.0f;
  float phaseCorr_ = 1.0f;
  float ceilingDb_ = -0.3f;
};

class LowendAudioProcessorEditor : public juce::AudioProcessorEditor,
                                   private juce::Timer {
 public:
  explicit LowendAudioProcessorEditor(LowendAudioProcessor&);
  ~LowendAudioProcessorEditor() override;

  void paint(juce::Graphics&) override;
  void resized() override;

 private:
  void timerCallback() override;
  void updateLabelsAndButtons();
  void disableFocusRecursive(juce::Component& c);

  LowendAudioProcessor& processor_;
  LowendLookAndFeel lnf_;

  juce::TextButton compareBtn_;
  juce::TextButton powerBtn_;
  std::array<std::unique_ptr<juce::TextButton>, 4> modeBtns_;

  LowendSpectrumComponent spectrum_;

  juce::Slider boostSlider_, claritySlider_, densitySlider_, monoFreqSlider_, ceilingSlider_;
  juce::Label boostVal_, clarityVal_, densityVal_, monoFreqVal_, ceilingVal_;
  juce::Label boostLbl_, clarityLbl_, densityLbl_, monoFreqLbl_, ceilingLbl_;

  juce::ToggleButton autoGainToggle_;
  juce::Label rmsReadout_;

  std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> boostAtt_;
  std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> clarityAtt_;
  std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> densityAtt_;
  std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> monoFreqAtt_;
  std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> ceilingAtt_;
  std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoGainAtt_;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LowendAudioProcessorEditor)
};
