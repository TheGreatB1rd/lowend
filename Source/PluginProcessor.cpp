#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace {
constexpr const char* kParamIds[] = {"Mode", "Boost", "Clarity", "Density", "MonoFreq", "CeilingDb", "AutoGain", "Bypass"};
} // namespace

LowendAudioProcessor::LowendAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "LOWEND_PARAMS", createParameterLayout()) {
  slotA_ = captureSnapshot();
  slotB_.mode = 1; // Default B slot = Tight 808 punch comparison
  slotB_.boost = 0.72f;
  slotB_.clarity = 0.58f;
  slotB_.density = 0.68f;
  slotB_.monoFreq = 130.0f;
  slotB_.ceilingDb = -0.3f;
  slotB_.autoGain = false;
}

juce::AudioProcessorValueTreeState::ParameterLayout LowendAudioProcessor::createParameterLayout() {
  juce::AudioProcessorValueTreeState::ParameterLayout layout;
  layout.add(std::make_unique<juce::AudioParameterChoice>(
      juce::ParameterID("Mode", 1), "Mode",
      juce::StringArray{"Balanced", "Tight 808", "Live Bass", "Master Bus"}, 0));
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      juce::ParameterID("Boost", 1), "Boost",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.45f));
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      juce::ParameterID("Clarity", 1), "Clarity",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.35f));
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      juce::ParameterID("Density", 1), "Density",
      juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 0.50f));
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      juce::ParameterID("MonoFreq", 1), "Mono Bass",
      juce::NormalisableRange<float>(60.0f, 220.0f, 1.0f, 0.7f), 120.0f));
  layout.add(std::make_unique<juce::AudioParameterFloat>(
      juce::ParameterID("CeilingDb", 1), "Ceiling",
      juce::NormalisableRange<float>(-6.0f, -0.3f, 0.1f), -0.3f));
  layout.add(std::make_unique<juce::AudioParameterBool>(
      juce::ParameterID("AutoGain", 1), "Auto Gain", false));
  layout.add(std::make_unique<juce::AudioParameterBool>(
      juce::ParameterID("Bypass", 1), "Bypass", false));
  return layout;
}

void LowendAudioProcessor::prepareToPlay(double sampleRate, int) {
  engine_.prepare(sampleRate);
  setLatencySamples(engine_.latencySamples());
}

void LowendAudioProcessor::releaseResources() {
  engine_.reset();
}

bool LowendAudioProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
  const auto& mainIn = layouts.getMainInputChannelSet();
  const auto& mainOut = layouts.getMainOutputChannelSet();
  if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
    return false;
  return mainIn == mainOut;
}

void LowendAudioProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) {
  juce::ScopedNoDenormals noDenormals;

  lowend::Params p;
  p.mode = getChoiceParam("Mode");
  p.boost = apvts.getRawParameterValue("Boost")->load();
  p.clarity = apvts.getRawParameterValue("Clarity")->load();
  p.density = apvts.getRawParameterValue("Density")->load();
  p.monoFreqHz = apvts.getRawParameterValue("MonoFreq")->load();
  p.ceilingDb = apvts.getRawParameterValue("CeilingDb")->load();
  p.autoGain = apvts.getRawParameterValue("AutoGain")->load() > 0.5f;
  p.bypass = apvts.getRawParameterValue("Bypass")->load() > 0.5f;
  engine_.setParams(p);

  const int numCh = buffer.getNumChannels();
  const int numSamples = buffer.getNumSamples();
  if (numCh <= 0 || numSamples <= 0) return;

  float* L = buffer.getWritePointer(0);
  float* R = numCh > 1 ? buffer.getWritePointer(1) : nullptr;
  engine_.processBlock(L, R, numSamples);
}

void LowendAudioProcessor::setChoiceParam(const char* id, int index) {
  if (auto* param = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(id))) {
    const int clamped = juce::jlimit(0, param->choices.size() - 1, index);
    param->beginChangeGesture();
    *param = clamped;
    param->endChangeGesture();
  }
}

int LowendAudioProcessor::getChoiceParam(const char* id) const {
  if (auto* param = dynamic_cast<juce::AudioParameterChoice*>(apvts.getParameter(id)))
    return param->getIndex();
  return 0;
}

void LowendAudioProcessor::setBoolParam(const char* id, bool value) {
  if (auto* param = dynamic_cast<juce::AudioParameterBool*>(apvts.getParameter(id))) {
    param->beginChangeGesture();
    *param = value;
    param->endChangeGesture();
  }
}

bool LowendAudioProcessor::getBoolParam(const char* id) const {
  return apvts.getRawParameterValue(id)->load() > 0.5f;
}

LowendAudioProcessor::Snapshot LowendAudioProcessor::captureSnapshot() const {
  Snapshot s;
  s.mode = getChoiceParam("Mode");
  s.boost = apvts.getRawParameterValue("Boost")->load();
  s.clarity = apvts.getRawParameterValue("Clarity")->load();
  s.density = apvts.getRawParameterValue("Density")->load();
  s.monoFreq = apvts.getRawParameterValue("MonoFreq")->load();
  s.ceilingDb = apvts.getRawParameterValue("CeilingDb")->load();
  s.autoGain = getBoolParam("AutoGain");
  return s;
}

void LowendAudioProcessor::applySnapshot(const Snapshot& s) {
  setChoiceParam("Mode", s.mode);
  if (auto* p = apvts.getParameter("Boost")) p->setValueNotifyingHost(p->convertTo0to1(s.boost));
  if (auto* p = apvts.getParameter("Clarity")) p->setValueNotifyingHost(p->convertTo0to1(s.clarity));
  if (auto* p = apvts.getParameter("Density")) p->setValueNotifyingHost(p->convertTo0to1(s.density));
  if (auto* p = apvts.getParameter("MonoFreq")) p->setValueNotifyingHost(p->convertTo0to1(s.monoFreq));
  if (auto* p = apvts.getParameter("CeilingDb")) p->setValueNotifyingHost(p->convertTo0to1(s.ceilingDb));
  setBoolParam("AutoGain", s.autoGain);
}

void LowendAudioProcessor::toggleCompareAB() {
  if (activeSlotB_) {
    slotB_ = captureSnapshot();
    activeSlotB_ = false;
    applySnapshot(slotA_);
  } else {
    slotA_ = captureSnapshot();
    activeSlotB_ = true;
    applySnapshot(slotB_);
  }
}

void LowendAudioProcessor::getStateInformation(juce::MemoryBlock& destData) {
  auto state = apvts.copyState();
  std::unique_ptr<juce::XmlElement> xml(state.createXml());
  copyXmlToBinary(*xml, destData);
}

void LowendAudioProcessor::setStateInformation(const void* data, int sizeInBytes) {
  std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
  if (xml != nullptr && xml->hasTagName(apvts.state.getType())) {
    apvts.replaceState(juce::ValueTree::fromXml(*xml));
    // Re-sync unused reference safely
    (void)kParamIds;
  }
}

juce::AudioProcessorEditor* LowendAudioProcessor::createEditor() {
  return new LowendAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
  return new LowendAudioProcessor();
}
