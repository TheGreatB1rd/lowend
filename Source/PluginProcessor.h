#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include "LowendEngine.h"

class LowendAudioProcessor : public juce::AudioProcessor {
 public:
  LowendAudioProcessor();
  ~LowendAudioProcessor() override = default;

  void prepareToPlay(double sampleRate, int samplesPerBlock) override;
  void releaseResources() override;
  bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
  void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

  juce::AudioProcessorEditor* createEditor() override;
  bool hasEditor() const override { return true; }

  const juce::String getName() const override { return "LOWEND"; }
  bool acceptsMidi() const override { return false; }
  bool producesMidi() const override { return false; }
  bool isMidiEffect() const override { return false; }
  double getTailLengthSeconds() const override { return 0.25; }

  int getNumPrograms() override { return 1; }
  int getCurrentProgram() override { return 0; }
  void setCurrentProgram(int) override {}
  const juce::String getProgramName(int) override { return {}; }
  void changeProgramName(int, const juce::String&) override {}

  void getStateInformation(juce::MemoryBlock& destData) override;
  void setStateInformation(const void* data, int sizeInBytes) override;

  juce::AudioProcessorValueTreeState apvts;

  void setChoiceParam(const char* id, int index);
  int getChoiceParam(const char* id) const;
  void setBoolParam(const char* id, bool value);
  bool getBoolParam(const char* id) const;

  void toggleCompareAB();
  bool isCompareB() const { return activeSlotB_; }

  float getGrDb() const { return engine_.getGrDb(); }
  float getInRmsDb() const { return engine_.getInRmsDb(); }
  float getOutRmsDb() const { return engine_.getOutRmsDb(); }
  float getPeakDb() const { return engine_.getPeakDb(); }
  float getLowPhaseCorr() const { return engine_.getLowPhaseCorr(); }
  float getPreBin(int i) const { return engine_.getPreBin(i); }
  float getPostBin(int i) const { return engine_.getPostBin(i); }

 private:
  static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
  struct Snapshot {
    int mode = 0;
    float boost = 0.45f;
    float clarity = 0.35f;
    float density = 0.50f;
    float monoFreq = 120.0f;
    float ceilingDb = -0.3f;
    bool autoGain = false;
  };
  Snapshot captureSnapshot() const;
  void applySnapshot(const Snapshot& s);

  lowend::Engine engine_{};
  Snapshot slotA_{};
  Snapshot slotB_{};
  bool activeSlotB_ = false;

  JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(LowendAudioProcessor)
};
