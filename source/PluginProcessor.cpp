#include "PluginProcessor.h"
#include "InterfaceStateLogic.h"
#include "PresetStateCompatibility.h"
#include "PluginEditor.h"
#include <cmath>
#include <cstdint>
#include <utility>

#if JUCE_WINDOWS
 #include <windows.h>
#endif

namespace
{
namespace ParameterIds
{
constexpr auto chorusRate = "chorusRate";
constexpr auto chorusDepth = "chorusDepth";
constexpr auto chorusVoices = "chorusVoices";
constexpr auto chorusLfoShape = "chorusLfoShape";
constexpr auto chorusFeedback = "chorusFeedback";
constexpr auto chorusPreDelay = "chorusPreDelay";
constexpr auto chorusWidth = "chorusWidth";
constexpr auto chorusEnabled = "chorusEnabled";
constexpr auto phaserEnabled = "phaserEnabled";
constexpr auto flangerEnabled = "flangerEnabled";
constexpr auto doublerEnabled = "doublerEnabled";
constexpr std::array<const char*, 4> effectLevelIds {
    "chorusLevel", "phaserLevel", "flangerLevel", "doublerLevel" };
constexpr std::array<const char*, 4> effectLevelNames {
    "Chorus Level", "Phaser Level", "Flanger Level", "Doubler Level" };
constexpr auto doublerVoices = "doublerVoices";
constexpr auto doublerPitchDepth = "doublerPitchDepth";
constexpr auto doublerPitchRate = "doublerPitchRate";
constexpr auto doublerTiming = "doublerTiming";
constexpr auto phaserRate = "phaserRate";
constexpr auto phaserDepth = "phaserDepth";
constexpr auto phaserStages = "phaserStages";
constexpr auto phaserCenter = "phaserCenter";
constexpr auto phaserFeedback = "phaserFeedback";
constexpr auto phaserStereo = "phaserStereo";
constexpr auto phaserLfoShape = "phaserLfoShape";
constexpr auto flangerRate = "flangerRate";
constexpr auto flangerDepth = "flangerDepth";
constexpr auto flangerFeedback = "flangerFeedback";
constexpr auto flangerPhase = "flangerPhase";
constexpr auto flangerOffset = "flangerOffset";
constexpr auto flangerShape = "flangerShape";
constexpr auto flangerTone = "flangerTone";
constexpr auto doublerTightness = "doublerTightness";
constexpr auto doublerDetune = "doublerDetune";
constexpr auto doublerSpread = "doublerSpread";
constexpr auto mix = "mix";
constexpr auto output = "output";
constexpr auto bypass = "bypass";
}

constexpr float smoothingSeconds = 0.060f;

float onePoleCoefficient(float cutoffHz, double sampleRate) noexcept
{
    const auto safeRate = juce::jmax(1.0, sampleRate);
    const auto safeCutoff = juce::jlimit(
        1.0f, static_cast<float>(safeRate * 0.45), cutoffHz);
    return std::exp(-juce::MathConstants<float>::twoPi * safeCutoff
                    / static_cast<float>(safeRate));
}

float nextChorusRandom(std::uint32_t& state) noexcept
{
    // Xorshift32: used only at LFO cycle boundaries, never per sample.
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return 2.0f * static_cast<float>(state & 0x00ffffffu)
        / static_cast<float>(0x00ffffffu) - 1.0f;
}

// Modulation phases use cycles (0..1); the chorus harmonic may exceed 1.
// Sine and rounded-square functions are precomputed in prepareToPlay.
// The audio callback uses linear interpolation rather than trig functions.
// The extra entry handles the phase-one boundary without an additional wrap.
float modulationSine(const std::array<float, 65537>& table,
                     float cycles) noexcept
{
    if (cycles < 0.0f || cycles >= 1.0f)
        cycles -= std::floor(cycles);
    const float position = cycles * 65536.0f;
    const int index = juce::jmin(65535, static_cast<int>(position));
    const float fraction = position - static_cast<float>(index);
    const float low = table[static_cast<size_t>(index)];
    return low + fraction *
        (table[static_cast<size_t>(index + 1)] - low);
}

float chorusShapeWave(int shape, float phase, int voice,
                      float randomStart, float randomEnd,
                      const std::array<float, 65537>& sineTable,
                      const std::array<float, 65537>& roundedTable) noexcept
{
    switch (shape)
    {
        // Preserve the original two-harmonic chorus waveform shape.
        case 0: return 0.84f * modulationSine(sineTable, phase)
                     + 0.16f * modulationSine(sineTable,
                         2.0f * phase + 0.07f * static_cast<float>(voice));
        case 1: return 1.0f - 4.0f * std::abs(phase - 0.5f); // triangle
        case 2: return 2.0f * phase - 1.0f;                 // saw
        case 3: return 1.0f - 2.0f * phase;                 // ramp
        case 4: return 2.0f * phase * phase * phase - 1.0f;
        case 5: { const float q = 1.0f - phase;
                  return 1.0f - 2.0f * q * q * q; }
        case 6: { // Random: smoothly interpolated independent values.
            const float eased = phase * phase * (3.0f - 2.0f * phase);
            return randomStart + (randomEnd - randomStart) * eased;
        }
        case 7: // Original rounded-square transfer, table-interpolated.
            return modulationSine(roundedTable, phase);
        default: return 0.0f;
    }
}

float chorusFeedbackCoefficient(float percentage) noexcept
{
    const float normalised = juce::jlimit(0.0f, 1.0f, percentage * 0.01f);
    // Keep the loop below unity, but give the useful part of the control a
    // stronger rise than the previous linear 0..0.95 mapping.
    return 0.985f * std::pow(normalised, 0.70f);
}

float flangerFeedbackCoefficient(float percentage) noexcept
{
    // The knob is bipolar (-100..+100%), but the loop stays below unity.
    // A concave taper gives usable regeneration throughout 0..60%.
    const float amount = juce::jlimit(0.0f, 1.0f,
        std::abs(percentage) * 0.01f);
    return std::copysign(0.96f * std::pow(amount, 0.48f), percentage);
}
}

namespace
{
bool isSequencerNudge(const juce::String& id)
{
    return vortex::sequencer::baseId(id) == "sequencerStepNudge" || id == "sequencerGateNudge";
}
}

bool VortexAudioProcessor::isMidiLearnTarget(const juce::String& id) const
{
    if (vortex::sequencer::isTargetAssignmentId(id)) return false;
    return vortex::sequencer::baseId(id) == "sequencerWaveform" || vortex::sequencer::baseId(id) == "sequencerUserSequence"
        || isSequencerNudge(id) || parameters.getParameter(id) != nullptr;
}

// Called only on the message thread, by either the editor arrows or MIDI.
void VortexAudioProcessor::nudgeSequencerPattern(bool gates, int displacement, int bank)
{
    constexpr int count = vortex::sequencer::stepCount;
    if (displacement % count == 0) return;
    std::array<juce::RangedAudioParameter*, count> cells {};
    std::array<float, count> values {};
    for (int i = 0; i < count; ++i)
    {
        const auto index = static_cast<std::size_t>(i);
        cells[index] = parameters.getParameter(gates
            ? vortex::sequencer::gateStepParameterId(i)
            : vortex::sequencer::stepParameterId(i, bank));
        if (cells[index] == nullptr) return;
        values[index] = cells[index]->convertFrom0to1(cells[index]->getValue());
    }
    for (int i = 0; i < count; ++i)
    {
        auto* p = cells[static_cast<std::size_t>(i)];
        const auto source = static_cast<std::size_t>(
            dca::interfaceState::nudgeSourceIndex(i, displacement, count));
        p->beginChangeGesture();
        p->setValueNotifyingHost(p->convertTo0to1(values[source]));
        p->endChangeGesture();
    }
}

juce::Array<juce::File> VortexAudioProcessor::listUserSequences()
{
    juce::Array<juce::File> files;
    getSequencesDirectory().findChildFiles(files, juce::File::findFiles, false, "*.vortexseq");
    std::sort(files.begin(), files.end(), [](const juce::File& a, const juce::File& b)
    { return a.getFileNameWithoutExtension().compareNatural(b.getFileNameWithoutExtension(), true) < 0; });
    return files;
}

void VortexAudioProcessor::selectWaveform(int index, bool force, int bank)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!juce::isPositiveAndBelow(index, 14) || (!force && selectedWaveforms[static_cast<size_t>(bank)] == index)) return;
    const bool bipolar = parameters.getRawParameterValue(vortex::sequencer::bankId("sequencerBipolar", bank))->load() >= 0.5f;
    const auto values = vortex::sequencer::makeWaveform(static_cast<vortex::sequencer::Waveform>(index), bipolar);
    for (int step = 0; step < vortex::sequencer::stepCount; ++step)
        if (auto* p = parameters.getParameter(vortex::sequencer::stepParameterId(step, bank)))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(values[static_cast<size_t>(step)]));
            p->endChangeGesture();
        }
    selectedWaveforms[static_cast<size_t>(bank)] = index;
    selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    parameters.state.setProperty("waveform" + juce::String(bank + 1), index, nullptr);
}

bool VortexAudioProcessor::selectUserSequence(const juce::File& file, bool force, int bank)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!force && file == selectedUserSequences[static_cast<size_t>(bank)]) return true;
    if (!file.existsAsFile() || file.getParentDirectory() != getSequencesDirectory()) return false;
    const auto xml = juce::XmlDocument::parse(file);
    if (xml == nullptr || !xml->hasTagName("VortexSequence")) return false;
    const auto set = [this](const juce::String& id, double value)
    {
        if (auto* p = parameters.getParameter(id); p != nullptr && std::isfinite(value))
        {
            const auto& range = p->getNormalisableRange();
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->convertTo0to1(juce::jlimit(range.start, range.end, static_cast<float>(value))));
            p->endChangeGesture();
        }
    };
    if (xml->hasAttribute("gateShort")) set("sequencerGateShortLength", xml->getDoubleAttribute("gateShort", 0.5));
    if (xml->hasAttribute("gateLong")) set("sequencerGateLongLength", xml->getDoubleAttribute("gateLong", 0.9));
    if (xml->hasAttribute("gateAttack")) set("sequencerGateAttack", xml->getDoubleAttribute("gateAttack", 2.0));
    if (xml->hasAttribute("gateRelease")) set("sequencerGateRelease", xml->getDoubleAttribute("gateRelease", 2.0));
    for (auto* stepElement : xml->getChildWithTagNameIterator("Step"))
    {
        const int step = stepElement->getIntAttribute("index", -1);
        if (!juce::isPositiveAndBelow(step, vortex::sequencer::stepCount)) continue;
        set(vortex::sequencer::stepParameterId(step, bank), stepElement->getDoubleAttribute("value", 1.0));
        if (stepElement->hasAttribute("gate")) set(vortex::sequencer::gateStepParameterId(step), stepElement->getDoubleAttribute("gate", static_cast<int>(vortex::sequencer::GateStepMode::rest)));
    }
    selectedUserSequences[static_cast<size_t>(bank)] = file;
    selectedWaveforms[static_cast<size_t>(bank)] = -1;
    parameters.state.setProperty("waveform" + juce::String(bank + 1), -1, nullptr);
    return true;
}

void VortexAudioProcessor::dispatchMidiValue(const juce::String& id, int value)
{
    if (vortex::sequencer::isTargetAssignmentId(id)) return;
    const int bank = vortex::sequencer::bankForId(id);
    const auto base = vortex::sequencer::baseId(id);
    if (base == "sequencerWaveform") { selectWaveform(dca::interfaceState::ccIndex(value, 14), false, bank); return; }
    if (base == "sequencerUserSequence")
    {
        const auto files = listUserSequences();
        if (!files.isEmpty()) selectUserSequence(files[dca::interfaceState::ccIndex(value, files.size())], false, bank);
        else selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
        return;
    }
    if (auto* p = parameters.getParameter(id))
    {
        const std::array<int,5> directions {0,1,2,4,5};
        const auto snapped = base=="sequencerDirection"
            ? p->convertTo0to1(static_cast<float>(directions[static_cast<size_t>(dca::interfaceState::ccIndex(value,5))]))
            : p->convertTo0to1(p->convertFrom0to1(static_cast<float>(value) / 127.0f));
        if (p->getValue() != snapped) p->setValueNotifyingHost(snapped);
    }
}

void VortexAudioProcessor::writeMidiMappingsToState(juce::ValueTree& state) const
{
    const juce::ScopedLock lock(midiStateLock);
    // Only the DAW state copy receives this child; it never enters APVTS.
    juce::ValueTree mappings { "MidiLearnMappings" };
    for (int cc = 0; cc < midiCCCount; ++cc)
    {
        const auto& id = midiMapping[static_cast<std::size_t>(cc)];
        if (id.isEmpty()) continue;
        juce::ValueTree entry { "Mapping" };
        entry.setProperty("cc", cc, nullptr);
        entry.setProperty("target", id, nullptr);
        mappings.appendChild(entry, nullptr);
    }
    state.appendChild(mappings, nullptr);
}

void VortexAudioProcessor::restoreMidiMappingsFromState(juce::ValueTree& state)
{
    const juce::ScopedLock lock(midiStateLock);
    const auto mappings = state.getChildWithName("MidiLearnMappings");
    // Replace, never merge. A project saved before this feature has no map.
    midiMapping.fill(juce::String());
    if (mappings.isValid())
    {
        for (int i = 0; i < mappings.getNumChildren(); ++i)
        {
            const auto entry = mappings.getChild(i);
            if (!entry.hasType("Mapping")) continue;
            auto id = entry.getProperty("target").toString();
            if (id == "sequencerWaveformAction") id = "sequencerWaveform";
            if (id == "sequencerUserWaveformAction") id = "sequencerUserSequence";
            const auto ccText = entry.getProperty("cc").toString();
            if (id.isEmpty() || !isMidiLearnTarget(id) || ccText.isEmpty()
                || ccText.length() > 3 || !ccText.containsOnly("0123456789")) continue;
            const int cc = ccText.getIntValue();
            if (cc < 0 || cc >= midiCCCount) continue;
            for (auto& mapped : midiMapping) if (mapped == id) mapped.clear();
            midiMapping[static_cast<std::size_t>(cc)] = id;
        }
    }
    // Strip all instance-only children before replacing the parameter tree.
    for (int i = state.getNumChildren(); --i >= 0;)
        if (state.getChild(i).hasType("MidiLearnMappings"))
            state.removeChild(i, nullptr);
    midiArmedId.clear();
    midiArmAfter = 0;
    midiLastDrained = 0;
    midiConsumed.fill(0);
    midiCaptureGeneration.fetch_add(1, std::memory_order_release);
    updateMidiCapture();
}

void VortexAudioProcessor::notifyMidiMappingChanged()
{
    // Mapping edits are non-parameter project changes, even when the learned
    // control value itself does not change. Let the host mark its state dirty.
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

int VortexAudioProcessor::getMidiLearnCC(const juce::String& id) const
{
    const juce::ScopedLock lock(midiStateLock);
    if (id.isEmpty()) return -1;
    for (int cc = 0; cc < midiCCCount; ++cc)
        if (midiMapping[static_cast<std::size_t>(cc)] == id) return cc;
    return -1;
}

void VortexAudioProcessor::updateMidiCapture()
{
    const bool needed = midiArmedId.isNotEmpty() || std::any_of(midiMapping.begin(), midiMapping.end(),
        [](const juce::String& id) { return id.isNotEmpty(); });
    midiCaptureEnabled.store(needed, std::memory_order_release);
    if (needed) { if (!isTimerRunning()) startTimerHz(60); }
    else stopTimer();
}

void VortexAudioProcessor::armMidiLearn(const juce::String& id)
{
    const juce::ScopedLock lock(midiStateLock);
    if (!isMidiLearnTarget(id)) return;
    midiArmAfter = midiLatest.load(std::memory_order_acquire) >> 14;
    midiArmedId = id;
    updateMidiCapture();
}

void VortexAudioProcessor::cancelMidiLearn()
{
    const juce::ScopedLock lock(midiStateLock);
    midiArmedId.clear();
    updateMidiCapture();
}

void VortexAudioProcessor::clearMidiLearn(const juce::String& id)
{
    bool changed = false;
    {
        const juce::ScopedLock lock(midiStateLock);
        if (midiArmedId == id) midiArmedId.clear();
        const int cc = getMidiLearnCC(id);
        if (cc >= 0)
        {
            midiMapping[static_cast<std::size_t>(cc)].clear();
            changed = true;
        }
        updateMidiCapture();
    }
    if (changed) notifyMidiMappingChanged();
}

void VortexAudioProcessor::captureMidiCC(const juce::MidiBuffer& midi) noexcept
{
    if (!midiCaptureEnabled.load(std::memory_order_acquire)) return;
    const auto generation = midiCaptureGeneration.load(std::memory_order_acquire);
    if (midiCaptureAcknowledged.load(std::memory_order_relaxed) != generation)
    {
        // Only the producer resets its own mailboxes. Preserve the monotonic
        // serial so arming during a state restore also remains well defined.
        for (auto& event : midiIncoming) event.store(0, std::memory_order_relaxed);
        for (auto& first : midiFirstValue) first.store(0, std::memory_order_relaxed);
        midiLatest.store(0, std::memory_order_relaxed);
        midiCaptureAcknowledged.store(generation, std::memory_order_release);
    }
    for (const auto event : midi)
    {
        if (event.numBytes != 3 || (event.data[0] & 0xf0) != 0xb0) continue;
        const int cc = event.data[1] & 0x7f;
        if (cc >= midiCCCount) continue;
        const int value = event.data[2] & 0x7f;
        const auto index = static_cast<std::size_t>(cc);
        if (midiIncoming[index].load(std::memory_order_relaxed) == 0)
            midiFirstValue[index].store(value, std::memory_order_relaxed);
        const auto packed = (++midiSerial << 14) | (static_cast<std::uint64_t>(cc) << 7)
            | static_cast<std::uint64_t>(value);
        midiIncoming[static_cast<std::size_t>(cc)].store(packed, std::memory_order_release);
        midiLatest.store(packed, std::memory_order_release);
    }
}

void VortexAudioProcessor::timerCallback()
{
    bool mappingChanged = false;
    {
        const juce::ScopedLock lock(midiStateLock);
        if (midiCaptureAcknowledged.load(std::memory_order_acquire)
            != midiCaptureGeneration.load(std::memory_order_acquire)) return;
        const auto latest = midiLatest.load(std::memory_order_acquire);
        if (latest == midiLastDrained) return;
        midiLastDrained = latest;
        if (midiArmedId.isNotEmpty() && (latest >> 14) > midiArmAfter)
        {
            const auto cc = static_cast<std::size_t>((latest >> 7) & 0x7f);
            if (cc < midiMapping.size())
            {
                for (std::size_t i = 0; i < midiMapping.size(); ++i)
                {
                    if (midiMapping[i] != midiArmedId) continue;
                    midiMapping[i].clear();
                }
                mappingChanged = true;
                midiMapping[cc] = midiArmedId;
                midiArmedId.clear();
                // The learning gesture sets the starting position without moving
                // the pattern. Subsequent messages use their exact signed change.
                if (isSequencerNudge(midiMapping[cc]))
                    midiConsumed[cc] = latest;
                else
                    // Preserve the existing behaviour for absolute controls.
                    dispatchMidiValue(midiMapping[cc], static_cast<int>(latest & 0x7f));
            }
        }
        for (std::size_t cc = 0; cc < midiIncoming.size(); ++cc)
        {
            const auto event = midiIncoming[cc].load(std::memory_order_acquire);
            const auto previous = midiConsumed[cc];
            if (event == previous) continue;
            midiConsumed[cc] = event;
            if (isSequencerNudge(midiMapping[cc]))
            {
                // Absolute differences telescope: intermediate positions can be
                // coalesced without losing any net circular displacement.
                const int before = previous == 0
                    ? midiFirstValue[cc].load(std::memory_order_relaxed)
                    : static_cast<int>(previous & 0x7f);
                const int shift = dca::interfaceState::absoluteNudgeDelta(
                    before, static_cast<int>(event & 0x7f));
                if (shift != 0)
                    nudgeSequencerPattern(midiMapping[cc] == "sequencerGateNudge", shift, vortex::sequencer::bankForId(midiMapping[cc]));
                continue;
            }
            if (midiMapping[cc].isEmpty()) continue;
            dispatchMidiValue(midiMapping[cc], static_cast<int>(event & 0x7f));
        }
    }
    if (mappingChanged) notifyMidiMappingChanged();
}
VortexAudioProcessor::VortexAudioProcessor()
    : AudioProcessor(BusesProperties()
          .withInput("Input", juce::AudioChannelSet::stereo(), true)
          .withInput("Sidechain", juce::AudioChannelSet::stereo(), false)
          .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "VortexParameters", createParameterLayout())
{
    bindParameterPointers();
    for (auto& point : envHistory) point.store(0, std::memory_order_relaxed);
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    for (auto& value : sequencerAnimatedNormalised)
        value.store(-1.0f, std::memory_order_relaxed);
    parameters.state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    for (int bank = 0; bank < vortex::sequencer::bankCount; ++bank)
        parameters.state.setProperty("waveform" + juce::String(bank + 1),
            static_cast<int>(vortex::sequencer::Waveform::sine), nullptr);
    parameters.state.setProperty("fxLevelPins", 0, nullptr);
    factoryParameterState = parameters.copyState();
    setSavedParameterState(parameters.copyState());
    (void) sharedTheme();
    getPresetsDirectory().createDirectory();
    getSequencesDirectory().createDirectory();
    ensureInitPreset();

    for (auto& event : midiIncoming) event.store(0, std::memory_order_relaxed);
    for (auto& first : midiFirstValue) first.store(0, std::memory_order_relaxed);
    updateMidiCapture();
}

templateTheme::SharedThemeStore& VortexAudioProcessor::sharedTheme()
{
    static templateTheme::SharedThemeStore theme([] {
        auto directory = getSettingsDirectory();
        if (directory.createDirectory().failed() || !directory.hasWriteAccess())
            directory = juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                .getChildFile("Dead Channel Audio").getChildFile(juce::String(JucePlugin_Name) + "_Data")
                .getChildFile("Settings");
        directory.createDirectory();
        return directory;
    }());
    return theme;
}

juce::File VortexAudioProcessor::getDataDirectory()
{
#if JUCE_WINDOWS
    std::array<wchar_t, 32768> modulePath {};
    const auto moduleHandle = static_cast<HMODULE>(
        juce::Process::getCurrentModuleInstanceHandle());
    if (moduleHandle != nullptr)
    {
        const auto pathLength = ::GetModuleFileNameW(
            moduleHandle, modulePath.data(),
            static_cast<DWORD>(modulePath.size()));
        if (pathLength > 0 && pathLength < modulePath.size() - 1)
        {
            const juce::File moduleFile(juce::String(modulePath.data()));
            auto folder = moduleFile.getParentDirectory();
            for (int depth = 0; depth < 6; ++depth)
            {
                if (folder.hasFileExtension(".vst3"))
                    return folder.getParentDirectory().getChildFile("Vortex_Data");
                const auto parent = folder.getParentDirectory();
                if (parent == folder)
                    break;
                folder = parent;
            }
            return moduleFile.getParentDirectory().getChildFile("Vortex_Data");
        }
    }
#endif
    return juce::File::getSpecialLocation(juce::File::currentApplicationFile)
        .getParentDirectory().getChildFile("Vortex_Data");
}

juce::File VortexAudioProcessor::getSettingsDirectory()
{
    return getDataDirectory().getChildFile("Settings");
}

juce::File VortexAudioProcessor::getPresetsDirectory()
{
    return getDataDirectory().getChildFile("Presets");
}

juce::File VortexAudioProcessor::getSequencesDirectory()
{
    return getDataDirectory().getChildFile("Sequences");
}

// Construct INIT from the immutable factory snapshot, not the current patch.
void VortexAudioProcessor::ensureInitPreset() const
{
    static juce::CriticalSection creationLock;
    const juce::ScopedLock lock(creationLock);
    const auto folder = getPresetsDirectory().getChildFile("Default");
    if (folder.createDirectory().failed()) return;
    const auto target = folder.getChildFile("INIT.vortexpreset");
    if (target.exists()) return;
    auto state = factoryParameterState.createCopy();
    if (auto xml = state.createXml())
    {
        const juce::TemporaryFile temp(target);
        if (temp.getFile().replaceWithText(xml->toString()) && !target.exists())
        {
#if JUCE_WINDOWS
            // Do not replace an INIT created concurrently by a different host.
            ::MoveFileW(temp.getFile().getFullPathName().toWideCharPointer(),
                        target.getFullPathName().toWideCharPointer());
#else
            temp.overwriteTargetFileWithTemporary();
#endif
        }
    }
}

juce::Result VortexAudioProcessor::savePresetToFile(
    const juce::File& presetFile)
{
    if (presetFile == juce::File())
        return juce::Result::fail("No preset file was selected.");

    const auto parent = presetFile.getParentDirectory();
    const auto root = getPresetsDirectory();
    if (parent != root && ! parent.isAChildOf(root))
        return juce::Result::fail(
            "Presets must be saved inside the Vortex Presets folder.");
    if (! parent.isDirectory() && parent.createDirectory().failed())
        return juce::Result::fail("The preset folder could not be created.");

    const juce::ScopedLock lock(midiStateLock);
    auto state = parameters.copyState();
    if (!validateSequencerTargetState(state))
        return juce::Result::fail("Invalid sequencer targets: each parameter may be assigned only once.");
    state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    state.removeProperty("currentPresetPath", nullptr);
    state.removeProperty("instanceFxPage", nullptr);
    state.removeProperty("editorLowerPanelState", nullptr);
    state.setProperty("fxLevelPins", static_cast<int>(getLevelPins()), nullptr);
    const auto xml = state.createXml();
    if (xml == nullptr)
        return juce::Result::fail("The plugin state could not be encoded.");

    const juce::TemporaryFile temporaryFile(presetFile);
    if (! temporaryFile.getFile().replaceWithText(xml->toString())
        || ! temporaryFile.overwriteTargetFileWithTemporary())
        return juce::Result::fail("The preset could not be written safely.");

    parameters.state.setProperty(
        "currentPresetPath", presetFile.getFullPathName(), nullptr);
    setSavedParameterState(state);
    return juce::Result::ok();
}

juce::Result VortexAudioProcessor::completeCompatibleState(juce::ValueTree& state, bool hostState)
{
    using namespace vortex::sequencer;
    const auto pins = state.getProperty("fxLevelPins", 0);
    // Schema 6 used continuous 0–100 Shape rather than today's discrete
    // Wave choices. Restore every other stable ID without guessing a mapping.
    double schema = 0.0;
    const bool hasSchema = dca::presetState::number(state.getProperty("schemaVersion"), schema);
    if (!hasSchema || schema < 5.0 || schema == 6.0)
        for (int i = 0; i < state.getNumChildren(); ++i)
        {
            auto field = state.getChild(i);
            const auto id = field.getProperty("id").toString();
            if (id == "trmShape" || id == "panShape" || id == "vibShape" || id == "rngShape")
            {
                double value = 0.0;
                const bool legacyContinuous = dca::presetState::number(field.getProperty("value"), value)
                    && (value < 0.0 || value > 7.0 || std::floor(value) != value);
                if (schema == 6.0 || legacyContinuous)
                    field.removeProperty("value", nullptr);
            }
        }
    const auto result = dca::presetState::complete(state, factoryParameterState, parameters,
        stateSchemaVersion, bankCount, targetSlotCount, static_cast<int>(Waveform::sine),
        [](int version)
        {
            if (version == stateSchemaVersion) return static_cast<int>(targets.size());
            if (version == 10 || version == 11) return 132;
            if (version == 5) return 46;
            if (version == 6 || version == 7 || version == 8) return 102;
            if (version == 9) return 118;
            return -1;
        },
        isTargetAssignmentId, targetParameterId, juce::Identifier("instanceGuiZoom"), hostState);
    if (result.failed()) return result;
    // Legacy choice 3 stays reserved for old host automation. In saved states
    // migrate it to Forward + Played so the visible Direction list has no Played.
    for (int bank=0; bank<bankCount; ++bank)
    {
        juce::ValueTree dir, mode;
        for (int i=0; i<state.getNumChildren(); ++i)
        {
            auto child=state.getChild(i);
            const auto id=child.getProperty("id").toString();
            if(id==bankId("sequencerDirection",bank)) dir=child;
            if(id==bankId("sequencerDirectionMode",bank)) mode=child;
        }
        if(dir.isValid() && mode.isValid() && static_cast<int>(dir.getProperty("value"))==3)
        {
            dir.setProperty("value",0,nullptr);
            if(static_cast<int>(mode.getProperty("value"))==0) mode.setProperty("value",3,nullptr);
        }
    }
    state.setProperty("fxLevelPins", pins, nullptr);
    return result;
}

juce::Result VortexAudioProcessor::loadPresetFromFile(
    const juce::File& presetFile)
{
    if (! presetFile.existsAsFile())
        return juce::Result::fail("The preset file no longer exists.");
    const auto parent = presetFile.getParentDirectory();
    const auto root = getPresetsDirectory();
    if (parent != root && ! parent.isAChildOf(root))
        return juce::Result::fail(
            "Presets must be loaded from the Vortex Presets folder.");

    const auto xml = juce::XmlDocument::parse(presetFile);
    if (xml == nullptr || ! xml->hasTagName("VortexParameters"))
        return juce::Result::fail("This is not a Vortex preset.");
    auto restored = juce::ValueTree::fromXml(*xml);
    if (const auto completed = completeCompatibleState(restored, false); completed.failed())
        return completed;

    if (!validateSequencerTargetState(restored))
        return juce::Result::fail("Invalid sequencer targets: each parameter may be assigned only once.");

    restored.removeProperty("currentPresetPath", nullptr);
    for (int i = restored.getNumChildren(); --i >= 0;)
        if (restored.getChild(i).hasType("MidiLearnMappings"))
            restored.removeChild(i, nullptr);

    const juce::ScopedLock lock(midiStateLock);
    setLevelPins(static_cast<vortex::levelPins::Packed>(static_cast<int>(restored.getProperty("fxLevelPins", 0))));
    setSavedParameterState(restored);
    parameters.replaceState(restored);
    for (int bank = 0; bank < vortex::sequencer::bankCount; ++bank)
    {
        selectedWaveforms[static_cast<size_t>(bank)] = juce::jlimit(-1, 13, static_cast<int>(restored.getProperty("waveform" + juce::String(bank + 1), 4)));
        selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    }
    parameters.state.setProperty(
        "currentPresetPath", presetFile.getFullPathName(), nullptr);
    pendingProcessingReset.store(true, std::memory_order_release);
    return juce::Result::ok();
}

juce::File VortexAudioProcessor::getCurrentPresetFile() const
{
    const auto path = parameters.state.getProperty(
        "currentPresetPath", juce::String()).toString();
    return path.isEmpty() ? juce::File() : juce::File(path);
}

void VortexAudioProcessor::setSavedParameterState(const juce::ValueTree& state)
{
    const juce::ScopedLock lock(savedParameterStateLock);
    savedParameterState = state.createCopy();
    savedParameterState.removeProperty("currentPresetPath", nullptr);
}

std::optional<float> VortexAudioProcessor::getSavedParameterValue(
    const juce::String& parameterId) const
{
    const juce::ScopedLock lock(savedParameterStateLock);
    for (int index = 0; index < savedParameterState.getNumChildren(); ++index)
    {
        const auto child = savedParameterState.getChild(index);
        if (child.getProperty("id").toString() != parameterId)
            continue;
        const float value = child.getProperty("value").toString()
            .getFloatValue();
        return std::isfinite(value) ? std::optional<float>(value)
                                    : std::nullopt;
    }
    return std::nullopt;
}

juce::AudioProcessorValueTreeState::ParameterLayout
VortexAudioProcessor::createParameterLayout()
{
    using APF = juce::AudioParameterFloat;
    using APB = juce::AudioParameterBool;
    using APC = juce::AudioParameterChoice;
    using API = juce::AudioParameterInt;
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> layout;

    // Rotary float parameters are continuous. Keep their former readout
    // precision independent of the normalisable range interval, so skewed
    // knobs no longer have a large angular gap before the first increment.
    // Actual choices, counts, and sequence step data keep their legal steps.
    const auto numericAttributes = [](const juce::String& label, int decimals)
    {
        return juce::AudioParameterFloatAttributes().withLabel(label)
            .withStringFromValueFunction([decimals](float value, int)
            {
                return juce::String(value, decimals);
            })
            .withValueFromStringFunction([](const juce::String& text)
            {
                return text.getFloatValue();
            });
    };
    const auto percentageAttributes = numericAttributes("%", 1);
    const auto targetDepthAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            return juce::String(juce::roundToInt(value * 100.0f)) + "%";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() * 0.01f;
        });
    const auto targetPhaseAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            return juce::String(juce::roundToInt(value * 360.0f)) + juce::String::fromUTF8("\xc2\xb0");
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() / 360.0f;
        });
    const auto sequencerDepthOffsetAttributes = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            const auto percent = value * 100.0f;
            return std::abs(percent) < 0.05f
                ? juce::String("0%")
                : juce::String(percent, 1) + "%";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue() * 0.01f;
        });
    auto outputRange = juce::NormalisableRange<float>(-24.0f, 12.0f, 0.0f);
    outputRange.setSkewForCentre(0.0f);

    // Four independently enabled engines share a normalised parallel wet bus.
    const auto rateRange = juce::NormalisableRange<float>(0.05f, 8.0f, 0.0f, 0.4f);
    const auto percentRange = juce::NormalisableRange<float>(0.0f, 100.0f, 0.0f);
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::chorusRate, 1), "Chorus Rate",
        juce::NormalisableRange<float>(0.01f, 10.0f, 0.0f, 0.35f),
        0.65f, numericAttributes("Hz", 2)));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::chorusDepth, 1), "Chorus Depth",
        juce::NormalisableRange<float>(0.0f, 24.0f, 0.0f), 8.0f,
        numericAttributes("ms", 2)));
    layout.push_back(std::make_unique<API>(
        juce::ParameterID(ParameterIds::chorusVoices, 1), "Chorus Voices", 1, 8, 4));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID(ParameterIds::chorusLfoShape, 1), "Chorus LFO Shape",
        juce::StringArray { "Sine", "Tri", "Saw", "Ramp",
                            "Exp", "Inv Exp", "Random", "Rnd Sq" }, 0));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID(ParameterIds::phaserLfoShape, 1), "Phaser Wave",
        juce::StringArray { "Sine", "Tri", "Saw", "Ramp",
                            "Exp", "Inv Exp", "Random", "Rnd Sq" }, 0));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::phaserRate, 1), "Phaser Rate",
        rateRange, 0.45f, numericAttributes("Hz", 2)));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::phaserDepth, 1), "Phaser Depth",
        percentRange, 65.0f, percentageAttributes));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID(ParameterIds::phaserStages, 1), "Phaser Stages",
        juce::StringArray { "2", "4", "6", "8", "10", "12" }, 2));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::flangerRate, 1), "Flanger Rate",
        rateRange, 0.28f, numericAttributes("Hz", 2)));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::flangerDepth, 1), "Flanger Depth",
        percentRange, 65.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::flangerFeedback, 1), "Flanger Feedback",
        juce::NormalisableRange<float>(-100.0f, 100.0f, 0.0f), 25.0f,
        percentageAttributes));
    // Extra Flanger sound-design parameters. Defaults preserve the previous
    // sine sweep, 90-degree stereo offset, base delay and unfiltered sound.
    const auto flangerPhaseText = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float degrees, int)
        {
            return juce::String(juce::roundToInt(degrees)) + "deg";
        })
        .withValueFromStringFunction([](const juce::String& value)
        {
            return value.getFloatValue();
        });
    const auto flangerOffsetText = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float milliseconds, int)
        {
            return juce::String(milliseconds, 1) + "ms";
        })
        .withValueFromStringFunction([](const juce::String& value)
        {
            return value.getFloatValue();
        });
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::flangerPhase, 1), "Flanger Phase",
        juce::NormalisableRange<float>(0.0f, 180.0f, 0.0f), 90.0f,
        flangerPhaseText));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::flangerOffset, 1), "Flanger Offset",
        juce::NormalisableRange<float>(0.0f, 12.0f, 0.0f), 0.0f,
        flangerOffsetText));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID(ParameterIds::flangerShape, 1), "Flanger Wave",
        juce::StringArray { "Sine", "Tri", "Saw", "Ramp",
                            "Exp", "Inv Exp", "Random", "Rnd Sq" }, 0));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::flangerTone, 1), "Flanger Tone",
        percentRange, 100.0f, percentageAttributes));
    // Independent, stereo-spread, humanised 1-to-8-voice doubling.
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::doublerTightness, 1), "Doubler Tightness",
        percentRange, 72.0f, percentageAttributes));
    // Internally 0-100 for unchanged smoothing and sequencer behaviour.
    // Display the maximum absolute per-voice pitch offset in cents instead.
    const auto doublerDetuneText = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float amount, int)
        {
            return juce::String(amount * 0.36f, 1) + "c";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return juce::jlimit(0.0f, 100.0f,
                                text.getFloatValue() / 0.36f);
        });
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::doublerDetune, 1), "Doubler Detune",
        percentRange, 45.0f, doublerDetuneText));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::doublerSpread, 1), "Doubler Spread",
        percentRange, 80.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::mix, 1), "Mix",
        juce::NormalisableRange<float>(0.0f, 100.0f, 0.0f), 35.0f,
        juce::AudioParameterFloatAttributes().withLabel("%")
            .withStringFromValueFunction([](float value, int)
            { return juce::String(2.0f * value - 100.0f, 1); })
            .withValueFromStringFunction([](const juce::String& text)
            { return juce::jlimit(0.0f, 100.0f, 50.0f + 0.5f * text.getFloatValue()); })));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::output, 1), "Output", outputRange,
        0.0f, numericAttributes("dB", 1)));
    // Phaser's additional controls stay available to host automation and sequencer.
    // Compact readouts keep the exact same font as every other effect knob.
    const auto phaserFrequencyText = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float hz, int)
        {
            return hz >= 1000.0f ? juce::String(hz / 1000.0f, 1) + "k"
                                 : juce::String(juce::roundToInt(hz)) + "Hz";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            const auto trimmed = text.trim().toLowerCase();
            return trimmed.containsChar('k') ? trimmed.getFloatValue() * 1000.0f
                                             : trimmed.getFloatValue();
        });
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::phaserCenter, 1), "Phaser Centre",
        juce::NormalisableRange<float>(75.0f, 7500.0f, 0.0f, 0.35f),
        680.0f, phaserFrequencyText));
    const auto feedbackText = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            return juce::String(value, 1) + "%";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue();
        });
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::phaserFeedback, 1), "Phaser Feedback",
        juce::NormalisableRange<float>(-90.0f, 90.0f, 0.0f), 20.0f,
        feedbackText));
    const auto stereoText = juce::AudioParameterFloatAttributes()
        .withStringFromValueFunction([](float value, int)
        {
            return juce::String(juce::roundToInt(value)) + "deg";
        })
        .withValueFromStringFunction([](const juce::String& text)
        {
            return text.getFloatValue();
        });
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::phaserStereo, 1), "Phaser Stereo Phase",
        juce::NormalisableRange<float>(0.0f, 180.0f, 0.0f), 70.0f,
        stereoText));
    layout.push_back(std::make_unique<APB>(
        juce::ParameterID(ParameterIds::bypass, 1), "Bypass", false));

    layout.push_back(std::make_unique<APB>(juce::ParameterID("sequencerMasterEnabled", 1), "Sequencer Master Enabled", true));
    const auto defaultSteps = vortex::sequencer::makeWaveform(vortex::sequencer::Waveform::sine, false);
    for (int bank = 0; bank < vortex::sequencer::bankCount; ++bank)
    {
        const auto bankName = "SEQ " + juce::String(bank + 1);
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerEnabled", bank), 1), bankName + " Enabled", bank == 0));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerHostSync", bank), 1), bankName + " Host Sync", true));
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerRate", bank), 1), bankName + " Rate",
            juce::StringArray { "1/128", "1/64T", "1/64", "1/32T", "1/32",
                "1/16T", "1/16", "1/8T", "1/8", "1/4T", "1/4", "1/2T",
                "1/2", "1/1" }, 6));
        layout.push_back(std::make_unique<API>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerStart", bank), 1), bankName + " Start", 1,
            vortex::sequencer::stepCount - 1, 1));
        layout.push_back(std::make_unique<API>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerEnd", bank), 1), bankName + " End", 2,
            vortex::sequencer::stepCount, vortex::sequencer::stepCount));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerRangeLink", bank), 1),
            bankName + " Range Link", false));
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerDirection", bank), 1), bankName + " Direction",
            juce::StringArray { "Forward", "Bounce", "Reverse", "Played (Legacy)", "Random", "Once" },
            0));
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerDirectionMode", bank), 1), bankName + " Direction Mode",
            juce::StringArray { "Normal", "Env Played", "Env Step", "Played", "Step" }, 0));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerBipolar", bank), 1), bankName + " Bipolar", false));
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerUnipolarNegative", bank), 1),
            bankName + " Unipolar Negative", false));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerAttack", bank), 1), bankName + " Attack",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.0f), 0.0f,
            targetDepthAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerRelease", bank), 1), bankName + " Release",
            juce::NormalisableRange<float>(0.0f, 1.0f, 0.0f), 0.0f,
            targetDepthAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerPeak", bank), 1), bankName + " Depth",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.0f), 0.0f,
            sequencerDepthOffsetAttributes));
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(vortex::sequencer::bankId("sequencerMove", bank), 1), bankName + " Offset",
            juce::NormalisableRange<float>(-1.0f, 1.0f, 0.0f), 0.0f,
            sequencerDepthOffsetAttributes));
        for (int step = 0; step < vortex::sequencer::stepCount; ++step)
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(vortex::sequencer::stepParameterId(step, bank), 1),
                bankName + " Step " + juce::String(step + 1),
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.0001f), defaultSteps[static_cast<size_t>(step)]));

        juce::StringArray targetNames { "None" };
        for (const auto& target : vortex::sequencer::targets)
            targetNames.add(target.displayName);
        for (int slot = 0; slot < vortex::sequencer::targetSlotCount; ++slot)
        {
            layout.push_back(std::make_unique<APC>(
                juce::ParameterID(vortex::sequencer::targetParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1), targetNames, 0,
                juce::AudioParameterChoiceAttributes().withAutomatable(false)));
            layout.push_back(std::make_unique<APB>(
                juce::ParameterID(
                    vortex::sequencer::targetEnabledParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Enabled", true));
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(
                    vortex::sequencer::targetDepthParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Depth",
                juce::NormalisableRange<float>(0.0f, 1.0f, 0.001f), 1.0f,
                targetDepthAttributes));
            layout.push_back(std::make_unique<APF>(
                juce::ParameterID(vortex::sequencer::targetPhaseParameterId(slot, bank), 1),
                bankName + " Target " + juce::String(slot + 1) + " Phase",
                juce::NormalisableRange<float>(0.0f, 1.0f, 1.0f / 360.0f), 0.0f,
                targetPhaseAttributes));
        }

    }

    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerGateShortLength", 1),
        "Sequencer Gate Short Length",
        juce::NormalisableRange<float>(0.10f, 0.60f, 0.0f), 0.50f,
        targetDepthAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID("sequencerGateLongLength", 1),
        "Sequencer Gate Long Length",
        juce::NormalisableRange<float>(0.65f, 0.95f, 0.0f), 0.90f,
        targetDepthAttributes));
    for (int step = 0; step < vortex::sequencer::stepCount; ++step)
        layout.push_back(std::make_unique<APC>(
            juce::ParameterID(vortex::sequencer::gateStepParameterId(step), 1),
            "Sequencer Gate Step " + juce::String(step + 1),
            juce::StringArray { "Off", "Short", "Long", "Rest" },
            static_cast<int>(vortex::sequencer::GateStepMode::rest)));
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("sequencerGateMode", 1), "Sequencer Gate Mode",
        juce::StringArray { "Input", "Effect", "Output", "Off" }, 0));

    const auto gateTimeAttributes = juce::AudioParameterFloatAttributes()
        .withLabel("ms")
        .withStringFromValueFunction([](float value, int) { return juce::String(value, 1) + " ms"; })
        .withValueFromStringFunction([](const juce::String& text) { return text.getFloatValue(); });
    for (const auto* id : { "sequencerGateAttack", "sequencerGateRelease" })
        layout.push_back(std::make_unique<APF>(juce::ParameterID(id, 1),
            juce::String(id) == "sequencerGateAttack" ? "Gate Attack" : "Gate Release",
            juce::NormalisableRange<float>(0.0f, 100.0f, 0.0f), 2.0f, gateTimeAttributes));

    // Independent wet-only output levels for the four engines.
    // 100% is unity, 0% is mute, and 200% is +6 dB of wet trim.
    for (size_t i = 0; i < ParameterIds::effectLevelIds.size(); ++i)
        layout.push_back(std::make_unique<APF>(
            juce::ParameterID(ParameterIds::effectLevelIds[i], 1),
            ParameterIds::effectLevelNames[i],
            juce::NormalisableRange<float>(0.0f, 200.0f, 0.0f), 100.0f,
            percentageAttributes));

    // Pre-release parameters: keep the existing order for straightforward review.
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::chorusFeedback, 1), "Chorus Feedback",
        percentRange, 0.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::chorusWidth, 1), "Chorus Width",
        juce::NormalisableRange<float>(0.0f, 200.0f, 0.0f), 135.0f,
        percentageAttributes));
    // Pre-delay is the minimum nominal delay before the Chorus LFO sweep.
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::chorusPreDelay, 1), "Chorus Pre-Delay",
        juce::NormalisableRange<float>(0.0f, 50.0f, 0.0f), 18.0f,
        numericAttributes("ms", 1)));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::doublerPitchDepth, 1), "Doubler Pitch Depth",
        juce::NormalisableRange<float>(0.0f, 250.0f, 0.0f), 45.0f,
        numericAttributes("%", 0)));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::doublerPitchRate, 1), "Doubler Pitch Rate",
        percentRange, 40.0f, percentageAttributes));
    layout.push_back(std::make_unique<APF>(
        juce::ParameterID(ParameterIds::doublerTiming, 1), "Doubler Timing",
        juce::NormalisableRange<float>(0.0f, 800.0f, 0.0f, 0.35f), 63.0f,
        numericAttributes("ms", 0)));
    layout.push_back(std::make_unique<API>(
        juce::ParameterID(ParameterIds::doublerVoices, 1), "Doubler Voices", 1, 8, 4));
    const std::array<std::pair<const char*, const char*>, 4> enginePower {
        {{ ParameterIds::chorusEnabled, "Chorus On" },
         { ParameterIds::phaserEnabled, "Phaser On" },
         { ParameterIds::flangerEnabled, "Flanger On" },
         { ParameterIds::doublerEnabled, "Doubler On" }} };
    for (const auto& entry : enginePower)
        layout.push_back(std::make_unique<APB>(
            juce::ParameterID(entry.first, 1), entry.second, true));

    for (size_t e=0; e<vortex::expansion::engines.size(); ++e)
    {
        const auto& engine=vortex::expansion::engines[e];
        for (size_t c=0; c<engine.controls.size(); ++c)
        {
            const auto& control=engine.controls[c];
            if (vortex::expansion::isWaveControl(static_cast<int>(e), static_cast<int>(c)))
            {
                juce::StringArray choices;
                for (const auto* name : vortex::expansion::waveNames) choices.add(name);
                layout.push_back(std::make_unique<APC>(juce::ParameterID(control.id, 1), control.name, choices, 0));
                continue;
            }
            if (vortex::expansion::isRhythmRate(static_cast<int>(e),static_cast<int>(c)))
            {
                juce::StringArray choices;
                for (int i=0;i<vortex::rhythm::rateCount(e==8);++i) choices.add(vortex::rhythm::rateName(i,e==8));
                layout.push_back(std::make_unique<APC>(juce::ParameterID(control.id,1),control.name,choices,juce::roundToInt(control.initial)));
                continue;
            }
            const juce::String id(control.id);
            // Voice/repeat counts are genuinely discrete; every other
            // numeric rotary spans its range continuously.
            const bool discreteCount = id == "ensVoices" || id == "stuRepeats";
            auto range = juce::NormalisableRange<float>(control.lo, control.hi,
                discreteCount ? control.step : 0.0f);
            if (id == "rngRate") range.setSkewForCentre(100.0f);
            else if (id == "ensRate") range.setSkewForCentre(0.8f);
            else if (id == "rotRate") range.setSkewForCentre(2.0f);
            else if (id == "trmRate" || id == "panRate") range.setSkewForCentre(3.0f);
            else if (id == "rotAccel") range.setSkewForCentre(1.0f);
            else if (id == "dimRate") range.setSkewForCentre(0.9f);
            layout.push_back(std::make_unique<APF>(juce::ParameterID(control.id, 1),
                control.name, range, control.initial,
                numericAttributes("", control.step >= 1.0f ? 0 : control.step >= 0.1f ? 1 : 2)));
        }
        layout.push_back(std::make_unique<APB>(juce::ParameterID(engine.powerId, 1), engine.powerName, false));
    }
    layout.push_back(std::make_unique<APC>(
        juce::ParameterID("chorusMode", 1), "Chorus Mode",
        juce::StringArray { "1", "2" }, 0));

    // Envelope follower is independent of the three sequencer banks and Gate.
    const auto envFloat = [&](const char* id, const char* name, float lo, float hi, float /*interval*/, float def,
                              const char* unit, int decimals, bool skew)
    {
        auto range = juce::NormalisableRange<float>(lo, hi, 0.0f);
        if (skew) range.setSkewForCentre(std::sqrt(lo * hi));
        const juce::String suffix(unit);
        auto attrs = juce::AudioParameterFloatAttributes().withLabel(suffix)
            .withStringFromValueFunction([suffix, decimals](float v, int) { return juce::String(v, v==0.0f?0:decimals) + suffix; })
            .withValueFromStringFunction([](const juce::String& text) { return text.getFloatValue(); });
        layout.push_back(std::make_unique<APF>(juce::ParameterID(id, 1), name, range, def, attrs));
    };
    envFloat("envSensitivity", "Envelope Sensitivity", -24, 24, 0.1f, 0, " dB", 1, false);
    envFloat("envAttack", "Envelope Attack", 1, 500, 0.1f, 10, " ms", 1, true);
    envFloat("envRelease", "Envelope Release", 1, 2000, 0.1f, 80, " ms", 1, true);
    envFloat("envHP", "Envelope Detection HP", 20, 20000, 1, 20, " Hz", 0, true);
    envFloat("envLP", "Envelope Detection LP", 20, 20000, 1, 20000, " Hz", 0, true);
    envFloat("envDepth", "Envelope Depth", -100, 100, 0.1f, 100, "%", 1, false);
    layout.push_back(std::make_unique<APB>(juce::ParameterID("envEnabled", 1), "Envelope On", false));
    layout.push_back(std::make_unique<APB>(juce::ParameterID("envExternal", 1), "Envelope External", false));
    juce::StringArray envTargetNames { "None" };
    for (int choice = 1; choice <= static_cast<int>(vortex::sequencer::targets.size()); ++choice)
        envTargetNames.add(vortex::sequencer::targetName(choice));
    for (int slot = 0; slot < templatefx::envelope::slotCount; ++slot)
    {
        using namespace vortex::sequencer;
        layout.push_back(std::make_unique<APC>(juce::ParameterID(envTargetId(slot), 1),
            "Envelope Target " + juce::String(slot+1), envTargetNames, 0,
            juce::AudioParameterChoiceAttributes().withAutomatable(false)));
        layout.push_back(std::make_unique<APB>(juce::ParameterID(envTargetEnabledId(slot), 1),
            "Envelope Target " + juce::String(slot+1) + " Enabled", true));
        layout.push_back(std::make_unique<APF>(juce::ParameterID(envTargetDepthId(slot), 1),
            "Envelope Target " + juce::String(slot+1) + " Depth",
            juce::NormalisableRange<float>(0, 1, 0.0005f), 1.0f,
            juce::AudioParameterFloatAttributes()
                .withStringFromValueFunction([](float v, int) { return juce::String(v*200.0f-100.0f, v==0.5f?0:1)+"%"; })
                .withValueFromStringFunction([](const juce::String& v) { return (v.getFloatValue()+100.0f)/200.0f; })));
    }
    return { layout.begin(), layout.end() };
}

void VortexAudioProcessor::bindParameterPointers()
{
    const auto bind = [this](const juce::String& id)
    {
        auto* value = parameters.getRawParameterValue(id);
        jassert(value != nullptr);
        return value;
    };
    for (size_t e=0; e<expansionParameters.size(); ++e)
    {
        const auto& engine = vortex::expansion::engines[e];
        auto& ext = expansionParameters[e];
        ext.enabled = bind(engine.powerId);
        for (size_t c=0; c<ext.controls.size(); ++c) ext.controls[c] = bind(engine.controls[c].id);
    }
    raw.chorusMode = bind("chorusMode");
    raw.chorusRate = bind(ParameterIds::chorusRate);
    raw.chorusDepth = bind(ParameterIds::chorusDepth);
    raw.chorusVoices = bind(ParameterIds::chorusVoices);
    raw.chorusLfoShape = bind(ParameterIds::chorusLfoShape);
    raw.chorusFeedback = bind(ParameterIds::chorusFeedback);
    raw.chorusPreDelay = bind(ParameterIds::chorusPreDelay);
    raw.chorusWidth = bind(ParameterIds::chorusWidth);
    raw.chorusEnabled = bind(ParameterIds::chorusEnabled);
    raw.phaserEnabled = bind(ParameterIds::phaserEnabled);
    raw.flangerEnabled = bind(ParameterIds::flangerEnabled);
    raw.doublerEnabled = bind(ParameterIds::doublerEnabled);
    for (size_t i = 0; i < raw.effectLevels.size(); ++i)
        raw.effectLevels[i] = bind(ParameterIds::effectLevelIds[i]);
    raw.doublerVoices = bind(ParameterIds::doublerVoices);
    raw.doublerPitchDepth = bind(ParameterIds::doublerPitchDepth);
    raw.doublerPitchRate = bind(ParameterIds::doublerPitchRate);
    raw.doublerTiming = bind(ParameterIds::doublerTiming);
    raw.phaserRate = bind(ParameterIds::phaserRate);
    raw.phaserDepth = bind(ParameterIds::phaserDepth);
    raw.phaserStages = bind(ParameterIds::phaserStages);
    raw.phaserCenter = bind(ParameterIds::phaserCenter);
    raw.phaserFeedback = bind(ParameterIds::phaserFeedback);
    raw.phaserStereo = bind(ParameterIds::phaserStereo);
    raw.phaserLfoShape = bind(ParameterIds::phaserLfoShape);
    raw.flangerRate = bind(ParameterIds::flangerRate);
    raw.flangerDepth = bind(ParameterIds::flangerDepth);
    raw.flangerFeedback = bind(ParameterIds::flangerFeedback);
    raw.flangerPhase = bind(ParameterIds::flangerPhase);
    raw.flangerOffset = bind(ParameterIds::flangerOffset);
    raw.flangerShape = bind(ParameterIds::flangerShape);
    raw.flangerTone = bind(ParameterIds::flangerTone);
    raw.doublerTightness = bind(ParameterIds::doublerTightness);
    raw.doublerDetune = bind(ParameterIds::doublerDetune);
    raw.doublerSpread = bind(ParameterIds::doublerSpread);
    raw.mix = bind(ParameterIds::mix);
    raw.output = bind(ParameterIds::output);
    raw.bypass = bind(ParameterIds::bypass);
    masterSequencerEnabled = bind("sequencerMasterEnabled");
    for (int bank = 0; bank < vortex::sequencer::bankCount; ++bank)
    {
        auto& bankRaw = bank == 0 ? raw : extraBanks[static_cast<size_t>(bank - 1)];
        bankRaw.sequencerEnabled = bind(vortex::sequencer::bankId("sequencerEnabled", bank));
        bankRaw.sequencerHostSync = bind(vortex::sequencer::bankId("sequencerHostSync", bank));
        bankRaw.sequencerRate = bind(vortex::sequencer::bankId("sequencerRate", bank));
        bankRaw.sequencerStart = bind(vortex::sequencer::bankId("sequencerStart", bank));
        bankRaw.sequencerEnd = bind(vortex::sequencer::bankId("sequencerEnd", bank));
        bankRaw.sequencerDirection = bind(vortex::sequencer::bankId("sequencerDirection", bank));
        bankRaw.sequencerDirectionMode = bind(vortex::sequencer::bankId("sequencerDirectionMode", bank));
        bankRaw.sequencerBipolar = bind(vortex::sequencer::bankId("sequencerBipolar", bank));
        bankRaw.sequencerUnipolarNegative = bind(vortex::sequencer::bankId("sequencerUnipolarNegative", bank));
        bankRaw.sequencerAttack = bind(vortex::sequencer::bankId("sequencerAttack", bank));
        bankRaw.sequencerRelease = bind(vortex::sequencer::bankId("sequencerRelease", bank));
        bankRaw.sequencerPeak = bind(vortex::sequencer::bankId("sequencerPeak", bank));
        bankRaw.sequencerMove = bind(vortex::sequencer::bankId("sequencerMove", bank));
        for (int step = 0; step < vortex::sequencer::stepCount; ++step)
        {
            const auto index = static_cast<size_t>(step);
            bankRaw.sequencerSteps[index] = bind(
                vortex::sequencer::stepParameterId(step, bank));
        }
        for (int slot = 0; slot < vortex::sequencer::targetSlotCount; ++slot)
        {
            const auto index = static_cast<size_t>(slot);
            bankRaw.sequencerTargets[index] = bind(
                vortex::sequencer::targetParameterId(slot, bank));
            bankRaw.sequencerTargetEnabled[index] = bind(
                vortex::sequencer::targetEnabledParameterId(slot, bank));
            bankRaw.sequencerTargetDepth[index] = bind(
                vortex::sequencer::targetDepthParameterId(slot, bank));
            bankRaw.sequencerTargetPhase[index] = bind(vortex::sequencer::targetPhaseParameterId(slot, bank));
        }
    }
    raw.sequencerGateShortLength = bind("sequencerGateShortLength");
    raw.sequencerGateLongLength = bind("sequencerGateLongLength");
    raw.sequencerGateAttack = bind("sequencerGateAttack");
    raw.sequencerGateRelease = bind("sequencerGateRelease");
    raw.sequencerGateMode = bind("sequencerGateMode");
    for (int step = 0; step < vortex::sequencer::stepCount; ++step)
        raw.sequencerGateSteps[static_cast<size_t>(step)] = bind(vortex::sequencer::gateStepParameterId(step));
    const std::array<const char*, 8> envIds { "envSensitivity","envAttack","envRelease","envHP","envLP","envDepth","envEnabled","envExternal" };
    for (size_t i=0; i<envIds.size(); ++i) envControls[i] = bind(envIds[i]);
    for (int i=0; i<templatefx::envelope::slotCount; ++i)
    {
        envChoices[static_cast<size_t>(i)] = bind(vortex::sequencer::envTargetId(i));
        envDepths[static_cast<size_t>(i)] = bind(vortex::sequencer::envTargetDepthId(i));
        envEnabledSlots[static_cast<size_t>(i)] = bind(vortex::sequencer::envTargetEnabledId(i));
    }
    for (size_t target = 0; target < vortex::sequencer::targets.size(); ++target)
    {
        const auto& info = vortex::sequencer::targets[target];
        auto* parameter = parameters.getParameter(info.parameterId);
        sequencerTargetParameters[target] = parameter;
        using Response = vortex::sequencer::TargetResponse;
        const bool mirrored = info.response == Response::mirrored ||
            (info.response == Response::automatic &&
                (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr ||
                 dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr));
        // Cache the legal number of states once, outside the audio callback.
        // Explicit float-backed radio selectors have a linear integer range.
        if (mirrored && parameter != nullptr)
        {
            if (dynamic_cast<juce::AudioParameterBool*>(parameter) != nullptr)
                sequencerSelectorChoiceCounts[target] = 2;
            else if (dynamic_cast<juce::AudioParameterChoice*>(parameter) != nullptr)
                sequencerSelectorChoiceCounts[target] = parameter->getNumSteps();
            else
            {
                const auto& range = parameter->getNormalisableRange();
                sequencerSelectorChoiceCounts[target] = range.interval > 0.0f
                    ? juce::jmax(1, juce::roundToInt((range.end-range.start)/range.interval)+1) : 0;
            }
        }
    }
}

float VortexAudioProcessor::load(const std::atomic<float>* value) noexcept
{
    const float loaded = value != nullptr
        ? value->load(std::memory_order_relaxed) : 0.0f;
    return std::isfinite(loaded) ? loaded : 0.0f;
}

vortex::sequencer::TargetLayout VortexAudioProcessor::sequencerTargetLayout() const noexcept
{
    vortex::sequencer::TargetLayout layout;
    for (int bank = 0; bank < vortex::sequencer::bankCount; ++bank)
    {
        const auto& bankRaw = bankPointers(bank);
        for (size_t slot = 0; slot < bankRaw.sequencerTargets.size(); ++slot)
            layout.choices[static_cast<size_t>(bank)][slot] = juce::roundToInt(load(bankRaw.sequencerTargets[slot]));
    }
    return layout;
}

bool VortexAudioProcessor::validateSequencerTargetState(const juce::ValueTree& state)
{
    using namespace vortex::sequencer;
    TargetLayout layout;
    for (int bank = 0; bank < bankCount; ++bank)
        for (int slot = 0; slot < targetSlotCount; ++slot)
        {
            const auto id = targetParameterId(slot, bank);
            int matches = 0;
            for (int i = 0; i < state.getNumChildren(); ++i)
            {
                const auto child = state.getChild(i);
                if (child.getProperty("id").toString() != id) continue;
                if (++matches != 1 || !child.hasProperty("value")) return false;
                const auto valueText = child.getProperty("value").toString();
                const auto* begin = valueText.toRawUTF8();
                const auto* end = begin + valueText.getNumBytesAsUTF8();
                double value = 0.0;
                const auto parsed = std::from_chars(begin, end, value);
                if (parsed.ec != std::errc{} || parsed.ptr != end || !std::isfinite(value) || value < 0.0
                    || value > static_cast<double>(targets.size()) || std::floor(value) != value) return false;
                layout.choices[static_cast<size_t>(bank)][static_cast<size_t>(slot)] = static_cast<int>(value);
            }
            if (matches != 1) return false;
        }
    if (!layout.valid()) return false;
    std::array<bool, targets.size()+1> envOwned {};
    for (int slot=0; slot<templatefx::envelope::slotCount; ++slot)
    {
        int matches=0;
        for (int i=0; i<state.getNumChildren(); ++i)
        {
            const auto field=state.getChild(i);
            if (field.getProperty("id").toString()!=envTargetId(slot)) continue;
            double value=0;
            if (++matches != 1 || !dca::presetState::number(field.getProperty("value"), value)
                || value<0 || value>static_cast<double>(targets.size()) || std::floor(value)!=value) return false;
            const int choice=static_cast<int>(value);
            if (choice!=0 && (!isEnvelopeDestination(choice) || envOwned[static_cast<size_t>(choice)])) return false;
            envOwned[static_cast<size_t>(choice)]=true;
        }
        if (matches != 1) return false;
    }
    return true;
}

int VortexAudioProcessor::assignedSequencerBank(int targetChoice) const noexcept
{
    if (!vortex::sequencer::TargetLayout::validChoice(targetChoice)) return -1;
    // Label colour follows ownership, not enabled state.
    for (int bank = 0; bank < vortex::sequencer::bankCount; ++bank)
        for (auto* choice : bankPointers(bank).sequencerTargets)
            if (juce::roundToInt(load(choice)) == targetChoice) return bank;
    return -1;
}

dca::targetOwnership::DropPlan VortexAudioProcessor::planSequencerTargetDrop(int choice, int bank) const noexcept
{
    return sequencerTargetLayout().plan(choice, bank);
}

void VortexAudioProcessor::setSequencerTargetValue(const juce::String& id, float value)
{
    if (auto* parameter = parameters.getParameter(id))
    {
        const auto normalised = parameter->convertTo0to1(value);
        if (parameter->getValue() == normalised) return;
        parameter->beginChangeGesture();
        parameter->setValueNotifyingHost(normalised);
        parameter->endChangeGesture();
    }
}

bool VortexAudioProcessor::commitSequencerTargetDrop(int choice, int bank, dca::targetOwnership::Location expectedOwner)
{
    using namespace vortex::sequencer;
    using dca::targetOwnership::DropKind;
    {
        const juce::ScopedLock lock(midiStateLock);
        // Recheck ownership and capacity after the asynchronous confirmation.
        const auto plan = sequencerTargetLayout().plan(choice, bank);
        if (!(plan.source == expectedOwner)) return false;
        if (plan.kind == DropKind::unchanged) return true;
        if (plan.kind != DropKind::add && plan.kind != DropKind::move) return false;
        const int slot = plan.destination.slot;
        if (plan.kind == DropKind::move)
        {
            const auto& source = bankPointers(plan.source.bank);
            const auto index = static_cast<size_t>(plan.source.slot);
            const auto depth = load(source.sequencerTargetDepth[index]);
            const auto phase = load(source.sequencerTargetPhase[index]);
            const auto enabled = load(source.sequencerTargetEnabled[index]);
            // Clear source before publishing destination; no duplicate exists during the edit.
            setSequencerTargetValue(targetParameterId(plan.source.slot, plan.source.bank), 0.0f);
            setSequencerTargetValue(targetDepthParameterId(slot, bank), depth);
            setSequencerTargetValue(targetPhaseParameterId(slot, bank), phase);
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), enabled);
        }
        else
        {
            // A newly assigned target starts at full depth; only a Move
            // carries the previous target's customised depth and phase.
            setSequencerTargetValue(targetDepthParameterId(slot, bank), 1.0f);
            setSequencerTargetValue(targetPhaseParameterId(slot, bank), 0.0f);
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), 1.0f);
        }
        setSequencerTargetValue(targetParameterId(slot, bank), static_cast<float>(choice));
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
    return true;
}

void VortexAudioProcessor::removeSequencerTarget(int bank, int slot)
{
    using namespace vortex::sequencer;
    if (!juce::isPositiveAndBelow(bank, bankCount) || !juce::isPositiveAndBelow(slot, targetSlotCount)) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        setSequencerTargetValue(targetParameterId(slot, bank), 0.0f);
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

void VortexAudioProcessor::randomiseSequencerTargets(int bank)
{
    using namespace vortex::sequencer;
    if (!juce::isPositiveAndBelow(bank, bankCount)) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        const auto layout = sequencerTargetLayout();
        if (!layout.valid()) return;
        juce::Random random;
        const auto replacement = layout.randomBank(bank, [&random](int count) { return random.nextInt(count); });
        // Clear the whole edited bank before reassigning, so slot permutations cannot duplicate targets.
        for (int slot = 0; slot < targetSlotCount; ++slot)
            setSequencerTargetValue(targetParameterId(slot, bank), 0.0f);
        for (int slot = 0; slot < targetSlotCount; ++slot)
        {
            setSequencerTargetValue(targetEnabledParameterId(slot, bank), random.nextBool() ? 1.0f : 0.0f);
            setSequencerTargetValue(targetDepthParameterId(slot, bank), random.nextFloat());
            setSequencerTargetValue(targetParameterId(slot, bank), static_cast<float>(replacement[static_cast<size_t>(slot)]));
        }
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

VortexAudioProcessor::TargetHighlights VortexAudioProcessor::getTargetHighlights() const noexcept
{
    using namespace vortex::sequencer;
    TargetHighlights result;
    result.sequencerOwners = sequencerTargetLayout().owners();
    for (auto* target : envChoices)
    {
        const auto choice = juce::roundToInt(load(target));
        if (isEnvelopeDestination(choice))
            result.envelopeOwners[static_cast<size_t>(canonicalTargetChoice(choice))] = true;
    }
    return result;
}

bool VortexAudioProcessor::isEnvelopeTargetAssigned(int choice) const noexcept
{
    using namespace vortex::sequencer;
    if (!isEnvelopeDestination(choice)) return false;
    const int canonical=canonicalTargetChoice(choice);
    for (auto* target : envChoices)
        if (canonicalTargetChoice(juce::roundToInt(load(target)))==canonical) return true;
    return false;
}

bool VortexAudioProcessor::addEnvelopeTarget(int choice)
{
    using namespace vortex::sequencer;
    const juce::ScopedLock lock(midiStateLock);
    if (!isEnvelopeDestination(choice) || isEnvelopeTargetAssigned(choice)) return false;
    for (int slot=0;slot<templatefx::envelope::slotCount;++slot)
        if (load(envChoices[static_cast<size_t>(slot)])==0)
        {
            setSequencerTargetValue(envTargetDepthId(slot),1);
            setSequencerTargetValue(envTargetEnabledId(slot),1);
            setSequencerTargetValue(envTargetId(slot),static_cast<float>(choice));
            updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
            return true;
        }
    return false;
}

void VortexAudioProcessor::removeEnvelopeTarget(int slot)
{
    if (slot<0 || slot>=templatefx::envelope::slotCount) return;
    {
        const juce::ScopedLock lock(midiStateLock);
        setSequencerTargetValue(vortex::sequencer::envTargetId(slot),0);
    }
    updateHostDisplay(juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged(true));
}

std::array<std::uint32_t, templatefx::envelope::historySize> VortexAudioProcessor::envelopeDisplay() const noexcept
{
    std::array<std::uint32_t, templatefx::envelope::historySize> result {};
    if (!isEnvelopeEffective()) return result;
    auto write=envHistoryWrite.load(std::memory_order_acquire);
    for (size_t i=0;i<result.size();++i)
        result[i]=envHistory[(write+i)%result.size()].load(std::memory_order_relaxed);
    return result;
}

bool VortexAudioProcessor::isSequencerTargetAssigned(int targetChoice) const noexcept
{ return assignedSequencerBank(targetChoice) >= 0; }
float VortexAudioProcessor::applySequencerFrames(int targetChoice, float baseValue,
    const std::array<vortex::sequencer::ModulationFrame, vortex::sequencer::bankCount>& frames) const noexcept
{
    if (targetChoice <= 0 || targetChoice > static_cast<int>(sequencerTargetParameters.size())) return baseValue;
    auto* parameter = sequencerTargetParameters[static_cast<size_t>(targetChoice - 1)];
    if (parameter == nullptr) return baseValue;
    const int frameChoice = vortex::sequencer::canonicalTargetChoice(targetChoice);
    bool assigned = false;
    for (const auto& frame : frames) assigned = assigned || frame[static_cast<size_t>(frameChoice)].assigned;
    auto& animated = sequencerAnimatedNormalised[static_cast<size_t>(targetChoice - 1)];
    const float envAmount = envAmounts[static_cast<size_t>(frameChoice)];
    const bool envAssigned = envAmount != 0.0f;
    if (!assigned && !envAssigned) { animated.store(-1.0f, std::memory_order_relaxed); return baseValue; }
    const float base = juce::jlimit(0.0f, 1.0f, parameter->convertTo0to1(baseValue));
    const int selectorChoiceCount = sequencerSelectorChoiceCounts[static_cast<size_t>(targetChoice - 1)];
    float value = targetChoice == vortex::sequencer::bypassTargetChoice
        ? vortex::sequencer::combineBypassAsPower(base, frames)
        : vortex::sequencer::combineModulation(base, frames, frameChoice, selectorChoiceCount);
    if (envAssigned)
    {
        if (selectorChoiceCount == 0)
            value = templatefx::envelope::modulate(value,envBlockLevel,envAmount);
        else if (std::abs(envAmount)>=0.5f)
        {
            const bool on=(envBlockLevel>=0.5f)==(envAmount>0.0f);
            value=(on != (targetChoice==vortex::sequencer::bypassTargetChoice)) ? 1.0f : 0.0f;
        }
    }
    const float actual = parameter->convertFrom0to1(value);
    animated.store(selectorChoiceCount > 0 ? parameter->convertTo0to1(actual) : value, std::memory_order_relaxed);
    return actual;
}
std::optional<float> VortexAudioProcessor::getSequencerAnimatedNormalised(const juce::String& parameterId) const noexcept
{
    return getSequencerAnimatedNormalised(vortex::sequencer::targetChoiceForParameter(parameterId));
}

std::optional<float> VortexAudioProcessor::getSequencerAnimatedNormalised(int choice) const noexcept
{
    if (choice <= 0 || choice > static_cast<int>(sequencerAnimatedNormalised.size())) return std::nullopt;
    // Most controls are not modulated. Avoid ownership scans for those
    // whose audio-thread animation snapshot is already inactive.
    const float value = sequencerAnimatedNormalised[static_cast<size_t>(choice - 1)].load(std::memory_order_relaxed);
    if (!std::isfinite(value) || value < 0.0f) return std::nullopt;
    if ((!(load(masterSequencerEnabled) >= 0.5f && isSequencerTargetAssigned(choice))
            && !(isEnvelopeEffective() && isEnvelopeTargetAssigned(choice)))
        || lastCallbackWasBypassed.load(std::memory_order_relaxed)) return std::nullopt;
    const auto lastCallback = lastProcessBlockMs.load(std::memory_order_relaxed);
    if (lastCallback == 0 || juce::Time::getMillisecondCounter() - lastCallback > 250u) return std::nullopt;
    return juce::jlimit(0.0f, 1.0f, value);
}

bool VortexAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const
{
    const auto input = layouts.getMainInputChannelSet();
    const auto output = layouts.getMainOutputChannelSet();
    const auto sidechain=layouts.getChannelSet(true,1);
    return input == output
        && (output == juce::AudioChannelSet::mono() || output == juce::AudioChannelSet::stereo())
        && (sidechain.isDisabled() || sidechain == juce::AudioChannelSet::mono() || sidechain == juce::AudioChannelSet::stereo());
}

void VortexAudioProcessor::resetEnvelopeState() noexcept
{
    envDetector.reset();
    envTriggerEdges.reset();
    envCoefficientSettings.fill(-1000.0f);
    envAmounts.fill(0);
    envBlockLevel=0;
    envWasActive=false;
    envEffective.store(false,std::memory_order_relaxed);
    envExternalSelected.store(load(envControls[7])>=0.5f,std::memory_order_relaxed);
    envHistoryCounter=0;
    envDetectedPeak=0;
    for(auto& cell:envHistory) cell.store(0,std::memory_order_relaxed);
    envHistoryWrite.store(0,std::memory_order_release);
}

void VortexAudioProcessor::resetEffectState() noexcept
{
    expansionBank.reset();
    chorus2Engine.reset();
    for (auto& guide : expansionGuideDisplay) guide.count.store(0, std::memory_order_relaxed);
    for (auto& line : chorusDelay)
        std::fill(line.begin(), line.end(), 0.0f);
    for (auto& line : flangerDelay)
        std::fill(line.begin(), line.end(), 0.0f);
    for (auto& line : doublerDelay)
        std::fill(line.begin(), line.end(), 0.0f);
    for (auto& state : phaserState) state.fill(0.0f);
    phaserProcessingLastSample = false;
    flangerProcessingLastSample = false;
    phaserFeedbackSample.fill(0.0f);
    phaserDisplayHz[0].store(0.0f, std::memory_order_relaxed);
    phaserDisplayHz[1].store(0.0f, std::memory_order_relaxed);
    phaserDisplayMinimumHz.store(0.0f, std::memory_order_relaxed);
    phaserDisplayMaximumHz.store(0.0f, std::memory_order_relaxed);
    for (auto& value : chorusDisplayMs) value.store(0.0f, std::memory_order_relaxed);
    for (auto& value : chorusVoiceDisplayMs) value.store(0.0f, std::memory_order_relaxed);
    chorusVoiceDisplayCount.store(0, std::memory_order_relaxed);
    for (auto& value : flangerDisplayMs) value.store(0.0f, std::memory_order_relaxed);
    for (auto& value : doublerDisplayMs) value.store(0.0f, std::memory_order_relaxed);
    chorusDisplayMinimumMs.store(0.0f, std::memory_order_relaxed);
    chorusDisplayMaximumMs.store(0.0f, std::memory_order_relaxed);
    flangerDisplayMinimumMs.store(0.0f, std::memory_order_relaxed);
    flangerDisplayMaximumMs.store(0.0f, std::memory_order_relaxed);
    doublerDisplayMinimumMs.store(0.0f, std::memory_order_relaxed);
    doublerDisplayMaximumMs.store(0.0f, std::memory_order_relaxed);
    flangerFeedbackSample.fill(0.0f);
    flangerToneState.fill(0.0f);
    flangerToneSecondState.fill(0.0f);
    chorusFeedbackSample.fill(0.0f);
    chorusWriteIndex = flangerWriteIndex = doublerWriteIndex = 0;
    chorusVoicePhases = { 0.00, 0.25, 0.50, 0.75,
                          0.125, 0.375, 0.625, 0.875 };
    for (size_t voice = 0; voice < chorusVoicePhases.size(); ++voice)
    {
        auto& seed = chorusRandomSeeds[voice];
        seed = 0x9e3779b9u ^ (0x85ebca6bu * (static_cast<std::uint32_t>(voice) + 1u));
        chorusRandomCurrent[voice] = nextChorusRandom(seed);
        chorusRandomNext[voice] = nextChorusRandom(seed);
        chorusRandomFuture[voice] = nextChorusRandom(seed);
    }
    for (auto& channel : chorusWaveSmoothed)
        channel.fill(0.0f);
    flangerRandomSeed = 0xa341316cu;
    flangerRandomCurrent = nextChorusRandom(flangerRandomSeed);
    flangerRandomNext = nextChorusRandom(flangerRandomSeed);
    flangerRandomFuture = nextChorusRandom(flangerRandomSeed);
    flangerWaveSmoothed.fill(0.0f);
    phaserRandomSeed = 0xc2b2ae35u;
    phaserRandomCurrent = nextChorusRandom(phaserRandomSeed);
    phaserRandomNext = nextChorusRandom(phaserRandomSeed);
    phaserRandomFuture = nextChorusRandom(phaserRandomSeed);
    phaserWaveSmoothed.fill(0.0f);
    phaserPhase = flangerPhase = 0.0;
    doublerVoicePitchPhases = { 0.08, 0.61, 0.35, 0.87,
                                0.23, 0.74, 0.47, 0.95 };
    doublerVoiceDriftPhases = { 0.19, 0.78, 0.44, 0.04,
                                0.90, 0.30, 0.57, 0.65 };
    doublerVoiceDetunePhases = { 0.04, 0.57, 0.30, 0.81,
                                 0.16, 0.70, 0.43, 0.93 };
    doublerBaseFromMs = doublerBaseToMs = 10.0f
        + 23.0f * (1.0f - load(raw.doublerTightness) * 0.01f)
        + load(raw.doublerTiming);
    doublerBaseFade = 1.0f;
}

float VortexAudioProcessor::readDelay(const std::vector<float>& line,
                                   int writeIndex, float delaySamples) const noexcept
{
    if (line.empty()) return 0.0f;
    const float size = static_cast<float>(line.size());
    float index = static_cast<float>(writeIndex) - delaySamples;
    if (index < 0.0f) index += size;
    const int before = juce::jlimit(0, static_cast<int>(line.size()) - 1,
                                    static_cast<int>(index));
    const int after = before + 1 == static_cast<int>(line.size())
        ? 0 : before + 1;
    const float fraction = index - static_cast<float>(before);
    return line[static_cast<size_t>(before)]
        + fraction * (line[static_cast<size_t>(after)]
                    - line[static_cast<size_t>(before)]);
}

void VortexAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock)
{
    juce::ignoreUnused(samplesPerBlock);
    currentSampleRate = juce::jmax(1.0, sampleRate);
    chorusWaveSmoothingAlpha = 1.0f - std::exp(
        -1.0f / static_cast<float>(0.008 * currentSampleRate));
    // The phaser has six frequency-spread all-pass pairs per channel. Cache
    // their frequency-to-coefficient curve at prepare time, not per sample.
    const float maxPhaserFrequency = juce::jmax(25.0f,
        juce::jmin(12000.0f, static_cast<float>(currentSampleRate * 0.40)));
    phaserCoefficientTableScale = maxPhaserFrequency > 25.0f
        ? static_cast<float>(phaserCoefficientTableSize)
            / (maxPhaserFrequency - 25.0f) : 0.0f;
    for (int i = 0; i <= phaserCoefficientTableSize; ++i)
    {
        const float frequency = 25.0f + (maxPhaserFrequency - 25.0f)
            * static_cast<float>(i) / static_cast<float>(phaserCoefficientTableSize);
        const float tangent = std::tan(juce::MathConstants<float>::pi
            * frequency / static_cast<float>(currentSampleRate));
        phaserCoefficientTable[static_cast<size_t>(i)] =
            (tangent - 1.0f) / (tangent + 1.0f);
    }
    const float roundedSquareNormaliser = 1.0f / std::tanh(3.0f);
    for (int i = 0; i < modulationSineTableSize; ++i)
    {
        const auto wave = static_cast<float>(std::sin(
            juce::MathConstants<double>::twoPi * static_cast<double>(i)
                / static_cast<double>(modulationSineTableSize)));
        modulationSineTable[static_cast<size_t>(i)] = wave;
        modulationRoundedSquareTable[static_cast<size_t>(i)] =
            std::tanh(3.0f * wave) * roundedSquareNormaliser;
    }
    modulationSineTable[modulationSineTableSize] = 0.0f;
    modulationRoundedSquareTable[modulationSineTableSize] = 0.0f;
    for (int pair = 0; pair < maxPhaserStages / 2; ++pair)
        phaserPoleRatios[static_cast<size_t>(pair)] = std::exp2(
            0.21f * (static_cast<float>(pair) - 2.5f));
    for (auto& line : chorusDelay)
        line.assign(static_cast<size_t>(juce::jmax(4096,
            juce::roundToInt(currentSampleRate * 0.120))), 0.0f);
    for (auto& line : flangerDelay)
        line.assign(static_cast<size_t>(juce::jmax(512,
            juce::roundToInt(currentSampleRate * 0.025))), 0.0f);
    // 800 ms Timing plus up to ~240 ms pitch-sweep span, static offsets,
    // and safety headroom; allocated only during prepareToPlay.
    for (auto& line : doublerDelay)
        line.assign(static_cast<size_t>(juce::jmax(4096,
            juce::roundToInt(currentSampleRate * 1.350))), 0.0f);
    expansionBank.prepare(currentSampleRate);
    chorus2Engine.prepare(currentSampleRate);
    resetEffectState();
    resetEnvelopeState();
    const auto resetSmoother = [this](LinearSmoother& smoother, float value)
    {
        smoother.reset(currentSampleRate, smoothingSeconds);
        smoother.setCurrentAndTargetValue(value);
    };
    resetSmoother(mixValue, juce::jlimit(0.0f, 1.0f, load(raw.mix) * 0.01f));
    resetSmoother(outputGainValue,
                  juce::Decibels::decibelsToGain(load(raw.output)));
    resetSmoother(bypassValue, load(raw.bypass) >= 0.5f ? 1.0f : 0.0f);
    for (size_t i = 0; i < effectLevelValues.size(); ++i)
        resetSmoother(effectLevelValues[i],
            juce::jlimit(0.0f, 2.0f, load(raw.effectLevels[i]) * 0.01f));
    for (auto& ext : expansionParameters)
    {
        resetSmoother(ext.gain, load(ext.enabled) >= 0.5f ? 1.0f : 0.0f);
        for (size_t c=0; c<ext.controls.size(); ++c) resetSmoother(ext.smoothed[c], load(ext.controls[c]));
    }
    chorusModeBlend.reset(currentSampleRate, 0.025);
    chorusModeBlend.setCurrentAndTargetValue(load(raw.chorusMode) >= 0.5f ? 1.0f : 0.0f);
    resetSmoother(chorusRateValue, load(raw.chorusRate));
    resetSmoother(chorusLfoShapeValue, load(raw.chorusLfoShape));
    resetSmoother(chorusDepthValue, load(raw.chorusDepth));
    // UI is 0..100%; the DSP coefficient remains below unity at 100%.
    resetSmoother(chorusFeedbackValue,
                  chorusFeedbackCoefficient(load(raw.chorusFeedback)));
    resetSmoother(chorusPreDelayValue, load(raw.chorusPreDelay));
    resetSmoother(chorusWidthValue, load(raw.chorusWidth) * 0.01f);
    resetSmoother(phaserRateValue, load(raw.phaserRate));
    resetSmoother(phaserDepthValue, load(raw.phaserDepth) * 0.01f);
    resetSmoother(phaserStagesValue, load(raw.phaserStages));
    resetSmoother(phaserCenterValue, load(raw.phaserCenter));
    resetSmoother(phaserFeedbackValue, load(raw.phaserFeedback) * 0.01f);
    resetSmoother(phaserStereoValue, load(raw.phaserStereo));
    resetSmoother(phaserLfoShapeValue, load(raw.phaserLfoShape));
    resetSmoother(flangerRateValue, load(raw.flangerRate));
    resetSmoother(flangerDepthValue, load(raw.flangerDepth) * 0.01f);
    resetSmoother(flangerFeedbackValue,
                  flangerFeedbackCoefficient(load(raw.flangerFeedback)));
    resetSmoother(flangerPhaseValue, load(raw.flangerPhase));
    resetSmoother(flangerOffsetValue, load(raw.flangerOffset));
    resetSmoother(flangerShapeValue, load(raw.flangerShape));
    resetSmoother(flangerToneValue, load(raw.flangerTone) * 0.01f);
    resetSmoother(doublerTightnessValue, load(raw.doublerTightness) * 0.01f);
    resetSmoother(doublerDetuneValue, load(raw.doublerDetune) * 0.01f);
    resetSmoother(doublerSpreadValue, load(raw.doublerSpread) * 0.01f);
    resetSmoother(doublerPitchDepthValue, load(raw.doublerPitchDepth));
    resetSmoother(doublerPitchRateValue, load(raw.doublerPitchRate));
    resetSmoother(doublerTimingValue, load(raw.doublerTiming));
    const int initialDoublerVoices = juce::jlimit(
        1, 8, juce::roundToInt(load(raw.doublerVoices)));
    for (int v = 0; v < 8; ++v)
        resetSmoother(doublerVoiceGain[static_cast<size_t>(v)],
            v < initialDoublerVoices ? 1.0f / std::pow(
                static_cast<float>(initialDoublerVoices), 0.70f) : 0.0f);
    const int initialVoices = juce::jlimit(1, 8, juce::roundToInt(load(raw.chorusVoices)));
    for (int v = 0; v < 8; ++v)
        resetSmoother(chorusVoiceGain[static_cast<size_t>(v)],
            v < initialVoices ? 1.0f / std::pow(static_cast<float>(initialVoices), 0.65f)
                              : 0.0f);
    const std::array<const std::atomic<float>*, 4> enabledValues {
        raw.chorusEnabled, raw.phaserEnabled, raw.flangerEnabled, raw.doublerEnabled };
    for (size_t e = 0; e < effectEnabledValues.size(); ++e)
        resetSmoother(effectEnabledValues[e],
            load(enabledValues[e]) >= 0.5f ? 1.0f : 0.0f);
    bankClocks = {};
    midiPhrases.reset();
    envTriggerEdges.reset();
    previousFrames = {};
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    sequencerGateEnvelopes.reset();
}

void VortexAudioProcessor::releaseResources()
{
    resetEnvelopeState();
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
}

float VortexAudioProcessor::sanitiseSample(float sample, float limit) noexcept
{
    return std::isfinite(sample) ? juce::jlimit(-limit, limit, sample) : 0.0f;
}

void VortexAudioProcessor::processBlockBypassed(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    lastProcessBlockMs.store(
        juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    lastCallbackWasBypassed.store(true, std::memory_order_relaxed);
    midiPhrases.reset(); envTriggerEdges.reset(); bankClocks = {};
    sequencerDisplaySteps.store(0, std::memory_order_relaxed);
    captureMidiCC(midi);
    juce::ignoreUnused(buffer);
    if (envWasActive) resetEnvelopeState();
    // Main input/output channels share the host buffer; leave them dry.
    // Never write detection-only auxiliary input channels.
}

void VortexAudioProcessor::processBlock(
    juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    lastProcessBlockMs.store(
        juce::Time::getMillisecondCounter(), std::memory_order_relaxed);
    lastCallbackWasBypassed.store(false, std::memory_order_relaxed);
    captureMidiCC(midi);
    juce::ScopedNoDenormals noDenormals;
    const int sampleCount = buffer.getNumSamples();
    auto mainOutput = getBusBuffer(buffer, false, 0);
    const int hostChannels = mainOutput.getNumChannels();
    const int activeChannels = juce::jmin(channelCount, hostChannels);
    for (int channel = activeChannels; channel < hostChannels; ++channel)
        mainOutput.clear(channel, 0, sampleCount);
    if (sampleCount <= 0 || activeChannels <= 0)
        return;
    if (pendingProcessingReset.exchange(false, std::memory_order_acq_rel))
    {
        resetEffectState();
        resetEnvelopeState();
        bankClocks = {}; midiPhrases.reset();
    }

    using namespace vortex::sequencer;
    using dca::sequencerTrigger::Mode;
    using dca::sequencerTrigger::isStep;
    using dca::sequencerTrigger::isPlayed;
    using dca::sequencerTrigger::usesEnvelope;
    const bool midiInitiallyHeld = midiPhrases.held>0;
    int midiRises=0, lastPhraseOffset=0, lastNoteOffset=-1, lastReleaseOffset=sampleCount;
    for (const auto metadata : midi)
    {
        const auto message=metadata.getMessage();
        const int offset=juce::jlimit(0,sampleCount-1,metadata.samplePosition);
        if(message.isNoteOn())
        {
            lastNoteOffset=offset;
            if(midiPhrases.noteOn(message.getChannel(),message.getNoteNumber()))
            { ++midiRises; lastPhraseOffset=offset; lastReleaseOffset=sampleCount; }
        }
        else if(message.isNoteOff() || message.isAllNotesOff() || message.isAllSoundOff())
        {
            const bool wasHeld=midiPhrases.held>0;
            if(message.isNoteOff()) midiPhrases.noteOff(message.getChannel(),message.getNoteNumber());
            else midiPhrases.allOff(message.getChannel());
            if(wasHeld && midiPhrases.held==0) lastReleaseOffset=offset;
        }
    }
    // Detector runs after current sequencer frames: consume the previous
    // callback's complete envelope-edge summary to avoid a modulation cycle.
    const int envRises=envTriggerEdges.rises;
    const bool envelopeHigh=envTriggerEdges.high;
    const bool masterEnabled = load(masterSequencerEnabled) >= 0.5f;
    const int gateMode = juce::jlimit(
        0, 3, juce::roundToInt(load(raw.sequencerGateMode)));
    const bool gateEnabled = gateMode != 3;
    struct GateClock { bool enabled=false, once=false, running=false, stepped=false; double phase=0.0, increment=0.0, stepBase=0.0; int length=32, first=0, last=31, from=0, until=0; Direction direction=Direction::loop; } gateClock;
    std::array<int, bankCount> displaySteps { -1, -1, -1 };
    // Snapshot all slot choices once per block, including disabled banks/targets.
    // Even if a host writes a structural choice directly, only one owner may modulate.
    const auto targetLayout = masterEnabled ? sequencerTargetLayout() : TargetLayout {};
    const auto owners = targetLayout.owners();
    auto priorFrames = previousFrames;
    for (int bank = 0; bank < bankCount; ++bank)
        if (!masterEnabled || load(bankPointers(bank).sequencerEnabled) < 0.5f) priorFrames[static_cast<size_t>(bank)] = {};
    // Discard a previous-block modulation sample if its target has moved or been removed.
    for (int bank = 0; bank < bankCount; ++bank)
        for (size_t choice = 1; choice < owners.size(); ++choice)
            if (priorFrames[static_cast<size_t>(bank)][choice].assigned && owners[choice].bank != bank)
                priorFrames[static_cast<size_t>(bank)][choice] = {};
    std::array<ModulationFrame, bankCount> frames {};
    std::array<bool, targets.size()+1> hardTargets {};
    for (int bank = 0; bank < bankCount; ++bank)
    {
        const auto& bankRaw = bankPointers(bank);
        auto& clock = bankClocks[static_cast<size_t>(bank)];
        const bool sequenceEnabled = masterEnabled && load(bankRaw.sequencerEnabled) >= 0.5f;
        // Bank 1 supplies the shared Gate clock even with modulation disabled.
        const bool clockEnabled = sequenceEnabled || (bank == 0 && gateEnabled);
        if (!clockEnabled)
        {
            clock.suspend();
            continue;
        }
        const bool hostSync=load(bankRaw.sequencerHostSync)>=0.5f;
        auto direction=static_cast<Direction>(juce::jlimit(0,5,juce::roundToInt(load(bankRaw.sequencerDirection))));
        auto mode=static_cast<Mode>(juce::jlimit(0,4,juce::roundToInt(load(bankRaw.sequencerDirectionMode))));
        if(direction==Direction::played)
        {
            // Legacy host automation can still address the reserved old index.
            direction=Direction::loop;
            if(mode==Mode::normal) mode=Mode::played;
        }
        const bool changed=clock.select(mode,static_cast<int>(direction));
        const bool onceMode=direction==Direction::once;
        const bool stepMode=isStep(mode);
        const bool playedMode=isPlayed(mode);
        const bool envMode=usesEnvelope(mode);
        juce::Optional<juce::AudioPlayHead::PositionInfo> hostPosition;
        if(hostSync)
            if(auto* playhead=getPlayHead()) hostPosition=playhead->getPosition();
        double bpm=120.0;
        if(hostPosition.hasValue())
            if(const auto hostBpm=hostPosition->getBpm())
                if(std::isfinite(*hostBpm) && *hostBpm>0.0) bpm=juce::jlimit(10.0,1000.0,*hostBpm);
        const bool sourceHigh=envMode?envelopeHigh:midiPhrases.held>0;
        const int rises=envMode?envRises:midiRises;
        const int triggerOffset=envMode?0:lastPhraseOffset;
        const bool phraseTriggered=playedMode && (rises>0 || (changed && sourceHigh));
        const bool normalOnceTriggered=mode==Mode::normal && onceMode && lastNoteOffset>=0;
        if(normalOnceTriggered || phraseTriggered) clock.onceRunning=true;
        if(!onceMode) clock.onceRunning=false;
        const auto previousTick=clock.stepTick;
        const double previousElapsed=clock.stepElapsed;
        if(stepMode) clock.advanceSteps(rises);
        const bool playedDuring=sourceHigh || (!envMode && (midiInitiallyHeld || rises>0))
            || (envMode && rises>0);
        const bool clockRunning=stepMode ? clock.stepTick>=0
            : playedMode ? playedDuring && (!onceMode || clock.onceRunning)
            : !onceMode || clock.onceRunning;
        clock.sourceHeld=sourceHigh;

        std::array<float, vortex::sequencer::stepCount> steps {};
        const bool bipolar = sequenceEnabled && load(bankRaw.sequencerBipolar) >= 0.5f;
        const bool unipolarNegative = sequenceEnabled && ! bipolar
            && load(bankRaw.sequencerUnipolarNegative) >= 0.5f;
        const bool sequenceModulating = sequenceEnabled && clockRunning;
        const auto modulatedPrevious = [this, bank, sequenceModulating, &priorFrames](int target, const std::atomic<float>* parameter)
        {
            const float base = load(parameter);
            return sequenceModulating ? applySequencerFrames(vortex::sequencer::bankControlChoice(target, bank), base, priorFrames) : base;
        };
        if (sequenceEnabled)
        {
            float sequenceMinimum = 1.0f;
            float sequenceMaximum = 0.0f;
            for (int step = 0; step < vortex::sequencer::stepCount; ++step)
            {
                const auto index = static_cast<size_t>(step);
                steps[index] = juce::jlimit(
                    0.0f, 1.0f, load(bankRaw.sequencerSteps[index]));
                sequenceMinimum = juce::jmin(sequenceMinimum, steps[index]);
                sequenceMaximum = juce::jmax(sequenceMaximum, steps[index]);
            }
            const float peak = juce::jlimit(-1.0f, 1.0f, modulatedPrevious(
                vortex::sequencer::sequencerDepthTargetChoice, bankRaw.sequencerPeak));
            const float move = juce::jlimit(-1.0f, 1.0f, modulatedPrevious(
                vortex::sequencer::sequencerOffsetTargetChoice, bankRaw.sequencerMove));
            if (std::abs(peak) > 0.000001f || std::abs(move) > 0.000001f)
                for (auto& value : steps)
                    value = vortex::sequencer::applyDepthOffset(
                        value, sequenceMinimum, sequenceMaximum,
                        peak, move, bipolar);
        }

        const int rate = juce::jlimit(
            0, vortex::sequencer::rateChoiceCount - 1,
            static_cast<int>(std::lround(load(bankRaw.sequencerRate))));
        const double beatsPerStep = vortex::sequencer::beatsForRate(rate);
        const double phaseIncrement = bpm / (
            60.0 * beatsPerStep * currentSampleRate);
        if(normalOnceTriggered || phraseTriggered)
            clock.freePhase=-static_cast<double>(normalOnceTriggered?lastNoteOffset:triggerOffset)*phaseIncrement;
        double clockPhaseAtBlockStart=clock.freePhase;
        double sequencePhase=clock.freePhase+0.5*static_cast<double>(sampleCount)*phaseIncrement;
        int activeFrom=0, activeUntil=sampleCount;
        if(playedMode)
        {
            if(phraseTriggered) activeFrom=triggerOffset;
            if(!envMode && !sourceHigh) activeUntil=lastReleaseOffset;
            if(activeUntil>activeFrom)
                sequencePhase=clock.freePhase+0.5*static_cast<double>(activeFrom+activeUntil)*phaseIncrement;
        }
        if(mode==Mode::normal && hostSync && !onceMode && hostPosition.hasValue())
            if(const auto ppq=hostPosition->getPpqPosition())
                if(std::isfinite(*ppq)){sequencePhase=*ppq/beatsPerStep; clockPhaseAtBlockStart=sequencePhase;}
        if(clockRunning && !stepMode)
            clock.freePhase+=static_cast<double>(playedMode?activeUntil:sampleCount)*phaseIncrement;
        if(!onceMode && clock.freePhase>1048576.0)
            clock.freePhase=std::fmod(clock.freePhase,static_cast<double>(stepCount*8));

        const int firstStep = juce::jlimit(
            1, vortex::sequencer::stepCount - 1,
            static_cast<int>(std::lround(modulatedPrevious(
                vortex::sequencer::sequencerStartTargetChoice,
                bankRaw.sequencerStart)))) - 1;
        const int lastStep = juce::jlimit(
            firstStep + 2, vortex::sequencer::stepCount,
            static_cast<int>(std::lround(modulatedPrevious(
                vortex::sequencer::sequencerEndTargetChoice,
                bankRaw.sequencerEnd)))) - 1;
        const float attack = juce::jlimit(0.0f, 1.0f, modulatedPrevious(
            vortex::sequencer::sequencerAttackTargetChoice, bankRaw.sequencerAttack));
        const float release = juce::jlimit(0.0f, 1.0f, modulatedPrevious(
            vortex::sequencer::sequencerReleaseTargetChoice,
            bankRaw.sequencerRelease));
        const int onceLength = lastStep - firstStep + 1;
        double stepBase=0.0;
        if(stepMode && clock.stepTick>=0)
        {
            const int cycle=direction==Direction::bounce?2*(onceLength-1):direction==Direction::random?8*onceLength:onceLength;
            clock.constrainStep(onceLength,cycle,onceMode);
            const bool finishedOnce=onceMode && previousTick>=onceLength-1;
            if(finishedOnce) clock.stepElapsed=previousElapsed;
            stepBase=static_cast<double>(clock.stepTick);
            sequencePhase=stepBase;
            if(rises>0 && !finishedOnce) activeFrom=triggerOffset;
            clockPhaseAtBlockStart=stepBase+clock.stepElapsed-static_cast<double>(activeFrom)*phaseIncrement;
            clock.stepElapsed=(std::min)(0.999999,clock.stepElapsed+static_cast<double>(sampleCount-activeFrom)*phaseIncrement);
        }
        const bool onceBlockRunning=onceMode && clock.onceRunning;
        const bool inRange=!onceMode || stepMode || (onceBlockRunning && oncePhaseActive(sequencePhase,onceLength));
        const bool sequenceActive=sequenceEnabled && clockRunning && inRange && activeUntil>activeFrom;
        if(onceBlockRunning && !stepMode && clock.freePhase>=onceLength) clock.onceRunning=false;
        if(playedMode && !sourceHigh) clock.onceRunning=false;
        float canonical=onceMode?0.5f:1.0f;
        if(sequenceActive)
            canonical=vortex::sequencer::evaluate(steps,sequencePhase,firstStep,lastStep,direction,
                stepMode?0.0f:attack,stepMode?0.0f:release);
        auto& frame = frames[static_cast<size_t>(bank)];
        if (sequenceActive)
            for (size_t slot = 0; slot < bankRaw.sequencerTargets.size(); ++slot)
            {
                if (load(bankRaw.sequencerTargetEnabled[slot]) < 0.5f) continue;
                const int choice = targetLayout.choices[static_cast<size_t>(bank)][slot];
                if (!TargetLayout::validChoice(choice)) continue;
                if (!(owners[static_cast<size_t>(choice)] == dca::targetOwnership::Location { bank, static_cast<int>(slot) })) continue;
                auto& destination = frame[static_cast<size_t>(choice)];
                if (destination.assigned) continue;
                float value = canonical;
                const float phase = load(bankRaw.sequencerTargetPhase[slot]);
                if (phase > 0.0f && phase < 1.0f)
                    value = vortex::sequencer::evaluate(steps, vortex::sequencer::phaseWithTargetOffset(sequencePhase, onceLength, direction, phase), firstStep, lastStep, direction, stepMode?0.0f:attack, stepMode?0.0f:release);
                destination = { value, load(bankRaw.sequencerTargetDepth[slot]), true, bipolar, unipolarNegative };
                hardTargets[static_cast<size_t>(choice)] = hardStepModulation(destination, stepMode, attack, release);
            }
        // Display every bank at the final sample, like Gate, independently of
        // the block-rate modulation evaluation. Each bank retains its own clock.
        const double displayPhase=stepMode?stepBase:clockPhaseAtBlockStart+static_cast<double>(sampleCount-1)*phaseIncrement;
        const bool displayActive=sequenceEnabled && clockRunning && (!playedMode || sourceHigh)
            && (!onceMode || stepMode || oncePhaseActive(displayPhase,onceLength));
        displaySteps[static_cast<size_t>(bank)]=displayActive?firstStep+vortex::sequencer::positionForPhase(displayPhase,onceLength,direction).current:-1;
        if(bank==0)
            gateClock={gateEnabled,onceMode&&!stepMode,clockRunning,stepMode,clockPhaseAtBlockStart,phaseIncrement,stepBase,
                onceLength,firstStep,lastStep,activeFrom,activeUntil,direction};
    }
    previousFrames = frames;
    for (size_t target = 1; target <= sequencerAnimatedNormalised.size(); ++target)
    {
        bool assigned = false;
        for (const auto& frame : frames) assigned = assigned || frame[target].assigned;
        if (!assigned) sequencerAnimatedNormalised[target - 1].store(-1.0f, std::memory_order_relaxed);
    }
    const auto sequenced = [this, &frames](int target, const std::atomic<float>* parameter)
    { return applySequencerFrames(target, load(parameter), frames); };
    // Evaluate envelope controls AFTER the sequencer, then scan only the
    // chosen input bus before writing any output. Never feed ENV back to
    // sequencer or ENV controls. Effect destinations combine in that order.
    envAmounts.fill(0.0f);
    envTriggerEdges.beginBlock();
    const bool envOn=sequenced(envEnabledTargetChoice,envControls[6])>=0.5f;
    const bool external=sequenced(envExternalTargetChoice,envControls[7])>=0.5f;
    const bool sideAvailable=getBusCount(true)>1 && getChannelCountOfBus(true,1)>0;
    envExternalAvailable.store(sideAvailable,std::memory_order_relaxed);
    envExternalSelected.store(external,std::memory_order_relaxed);
    const bool envActive=envOn && (!external || sideAvailable);
    envEffective.store(envActive,std::memory_order_relaxed);
    const float sens=sequenced(envSensitivityTargetChoice,envControls[0]);
    const float att=sequenced(envAttackTargetChoice,envControls[1]);
    const float rel=sequenced(envReleaseTargetChoice,envControls[2]);
    const float hp=sequenced(envHPTargetChoice,envControls[3]);
    const float lp=sequenced(envLPTargetChoice,envControls[4]);
    const float depth=sequenced(envDepthTargetChoice,envControls[5])*0.01f;
    if (envActive)
    {
        if (!envWasActive || external!=envLastExternal) { envDetector.reset(); envTriggerEdges.reset(); envDetectedPeak=0; envHistoryCounter=0; }
        if (sens != envCoefficientSettings[0]) envGain = juce::Decibels::decibelsToGain(sens);
        if (att != envCoefficientSettings[1]) envAttackCoefficient = templatefx::envelope::timeCoefficient(att,currentSampleRate);
        if (rel != envCoefficientSettings[2]) envReleaseCoefficient = templatefx::envelope::timeCoefficient(rel,currentSampleRate);
        if (hp != envCoefficientSettings[3]) envHPCoefficient = onePoleCoefficient(hp,currentSampleRate);
        if (lp != envCoefficientSettings[4]) envLPCoefficient = onePoleCoefficient(lp,currentSampleRate);
        envCoefficientSettings = { sens, att, rel, hp, lp };
        const bool highPass = hp > 20, lowPass = lp < 20000;
        const auto input=getBusBuffer(buffer,true,external?1:0);
        const auto* inL=input.getReadPointer(0);
        const auto* inR=input.getNumChannels()>1?input.getReadPointer(1):inL;
        const unsigned graphPeriod=static_cast<unsigned>(juce::jmax(1.0,currentSampleRate/100.0));
        for(int sample=0;sample<sampleCount;++sample)
        {
            float detected=0;
            envBlockLevel=envDetector.step(inL[sample], inR[sample], envHPCoefficient, envLPCoefficient,
                highPass, lowPass, envGain, envAttackCoefficient, envReleaseCoefficient, detected);
            envTriggerEdges.observe(envBlockLevel);
            envDetectedPeak=juce::jmax(envDetectedPeak,detected);
            if (++envHistoryCounter>=graphPeriod)
            {
                envHistoryCounter=0;
                const auto write=envHistoryWrite.load(std::memory_order_relaxed);
                envHistory[write % envHistory.size()].store(templatefx::envelope::pack(envDetectedPeak,envBlockLevel),std::memory_order_relaxed);
                envHistoryWrite.store((write+1)%static_cast<unsigned>(envHistory.size()),std::memory_order_release);
                envDetectedPeak=0;
            }
        }
        std::array<bool,vortex::sequencer::targets.size()+1> envOwned {};
        for (size_t slot=0;slot<envChoices.size();++slot)
        {
            const int choice=juce::roundToInt(load(envChoices[slot]));
            if (!isEnvelopeDestination(choice) || load(envEnabledSlots[slot])<0.5f) continue;
            const auto key=static_cast<size_t>(canonicalTargetChoice(choice));
            if (!envOwned[key]) { envOwned[key]=true; envAmounts[key]=depth*(2.0f*load(envDepths[slot])-1.0f); }
        }
    }
    else
    {
        envBlockLevel=0;
        envTriggerEdges.reset();
        if (envWasActive)
        {
            envDetector.reset();
            for (auto& cell:envHistory) cell.store(0,std::memory_order_relaxed);
        }
    }
    envWasActive=envActive;
    envLastExternal=external;

    const auto hard = [&hardTargets](int choice) noexcept
    { return hardTargets[static_cast<size_t>(canonicalTargetChoice(choice))]; };
    const float effectiveBypass = sequenced(bypassTargetChoice,raw.bypass);
    setModulatedTarget(bypassValue, effectiveBypass >= 0.5f ? 1.0f : 0.0f, hard(bypassTargetChoice));
    bool expansionActive = false;
    for (int e=0; e<vortex::expansion::engineCount; ++e)
    {
        auto& ext = expansionParameters[static_cast<size_t>(e)];
        const auto& def = vortex::expansion::engines[static_cast<size_t>(e)];
        setModulatedTarget(ext.gain, sequenced(vortex::expansion::targetChoice(e, vortex::expansion::controlCount), ext.enabled) >= 0.5f ? 1.0f : 0.0f, hard(vortex::expansion::targetChoice(e, vortex::expansion::controlCount)));
        expansionActive = expansionActive || ext.gain.getCurrentValue() > 0.0f || ext.gain.getTargetValue() > 0.0f;
        for (int c=0; c<vortex::expansion::controlCount; ++c)
        {
            const auto i=static_cast<size_t>(c);
            setModulatedTarget(ext.smoothed[i], juce::jlimit(def.controls[i].lo, def.controls[i].hi,
                sequenced(vortex::expansion::targetChoice(e, c), ext.controls[i])), hard(vortex::expansion::targetChoice(e, c)));
        }
    }
    // Obtain rhythm timing independently of sequencer host-sync settings.
    // Never alter the original sequencer clock or its fallback tempo.
    juce::Optional<juce::AudioPlayHead::PositionInfo> rhythmPosition;
    const bool rhythmActive=expansionParameters[7].gain.getCurrentValue()>0.0f || expansionParameters[7].gain.getTargetValue()>0.0f
        || expansionParameters[8].gain.getCurrentValue()>0.0f || expansionParameters[8].gain.getTargetValue()>0.0f;
    if(rhythmActive && !rhythmPosition.hasValue())
        if(auto* playhead=getPlayHead()) rhythmPosition=playhead->getPosition();
    double rhythmBpm=120.0,rhythmBeat=0.0; bool rhythmLocked=false;
    if(rhythmPosition.hasValue())
    {
        if(const auto t=rhythmPosition->getBpm())
            if(std::isfinite(*t) && *t>0.0) rhythmBpm=juce::jlimit(10.0,1000.0,*t);
        if(const auto beat=rhythmPosition->getPpqPosition())
            if(std::isfinite(*beat) && rhythmPosition->getIsPlaying()) {rhythmBeat=*beat;rhythmLocked=true;}
    }
    expansionBank.setRhythmClock(rhythmBpm,rhythmBeat,rhythmActive && rhythmLocked);
    for(int e=7;e<9;++e)
        if((expansionParameters[static_cast<size_t>(e)].gain.getCurrentValue()<=0.0f && expansionParameters[static_cast<size_t>(e)].gain.getTargetValue()<=0.0f)
            || (bypassValue.getCurrentValue()>=1.0f && effectiveBypass>=0.5f))
            expansionBank.resetRhythmEngine(e);
    // Advance inactive control ramps once per block, not once per sample.
    for (auto& ext : expansionParameters)
        if (ext.gain.getCurrentValue() <= 0.0f && ext.gain.getTargetValue() <= 0.0f)
            for (auto& control : ext.smoothed) control.skip(sampleCount);
    // Preserve the engine-mode crossfade, including when the selector is modulated.
    chorusModeBlend.setTargetValue(sequenced(chorusModeTargetChoice,raw.chorusMode) >= 0.5f ? 1.0f : 0.0f);
    setModulatedTarget(chorusRateValue, juce::jlimit(0.01f, 10.0f,
        sequenced(vortex::sequencer::chorusRateTargetChoice, raw.chorusRate)), hard(vortex::sequencer::chorusRateTargetChoice));
    setModulatedTarget(chorusLfoShapeValue, juce::jlimit(0.0f, 7.0f,
        sequenced(vortex::sequencer::chorusLfoShapeTargetChoice, raw.chorusLfoShape)), hard(vortex::sequencer::chorusLfoShapeTargetChoice));
    setModulatedTarget(chorusDepthValue, juce::jlimit(0.0f, 24.0f,
        sequenced(vortex::sequencer::chorusDepthTargetChoice, raw.chorusDepth)), hard(vortex::sequencer::chorusDepthTargetChoice));
    const int chorusVoices = juce::jlimit(1, 8, juce::roundToInt(
        sequenced(vortex::sequencer::chorusVoicesTargetChoice, raw.chorusVoices)));
    setModulatedTarget(chorusFeedbackValue, chorusFeedbackCoefficient(
        sequenced(vortex::sequencer::chorusFeedbackTargetChoice,
                  raw.chorusFeedback)), hard(vortex::sequencer::chorusFeedbackTargetChoice));
    setModulatedTarget(chorusPreDelayValue, juce::jlimit(0.0f, 50.0f,
        sequenced(vortex::sequencer::chorusPreDelayTargetChoice,
            raw.chorusPreDelay)), hard(vortex::sequencer::chorusPreDelayTargetChoice));
    setModulatedTarget(chorusWidthValue, juce::jlimit(0.0f, 2.0f,
        sequenced(vortex::sequencer::chorusWidthTargetChoice,
            raw.chorusWidth) * 0.01f), hard(vortex::sequencer::chorusWidthTargetChoice));
    const float chorusVoiceTargetGain = 1.0f /
        std::pow(static_cast<float>(chorusVoices), 0.65f);
    for (int v = 0; v < 8; ++v)
        chorusVoiceGain[static_cast<size_t>(v)].setTargetValue(
            v < chorusVoices ? chorusVoiceTargetGain : 0.0f);
    setModulatedTarget(phaserRateValue, sequenced(
        vortex::sequencer::phaserRateTargetChoice, raw.phaserRate), hard(vortex::sequencer::phaserRateTargetChoice));
    setModulatedTarget(phaserDepthValue, juce::jlimit(0.0f, 1.0f,
        sequenced(vortex::sequencer::phaserDepthTargetChoice,
            raw.phaserDepth) * 0.01f), hard(vortex::sequencer::phaserDepthTargetChoice));
    setModulatedTarget(phaserStagesValue, juce::jlimit(0.0f, 5.0f,
        sequenced(vortex::sequencer::phaserStagesTargetChoice, raw.phaserStages)), hard(vortex::sequencer::phaserStagesTargetChoice));
    setModulatedTarget(phaserCenterValue, juce::jlimit(75.0f, 7500.0f,
        sequenced(vortex::sequencer::phaserCenterTargetChoice, raw.phaserCenter)), hard(vortex::sequencer::phaserCenterTargetChoice));
    setModulatedTarget(phaserFeedbackValue, juce::jlimit(-0.90f, 0.90f,
        sequenced(vortex::sequencer::phaserFeedbackTargetChoice,
            raw.phaserFeedback) * 0.01f), hard(vortex::sequencer::phaserFeedbackTargetChoice));
    setModulatedTarget(phaserStereoValue, juce::jlimit(0.0f, 180.0f,
        sequenced(vortex::sequencer::phaserStereoTargetChoice, raw.phaserStereo)), hard(vortex::sequencer::phaserStereoTargetChoice));
    setModulatedTarget(phaserLfoShapeValue, juce::jlimit(0.0f, 7.0f,
        sequenced(vortex::sequencer::phaserLfoShapeTargetChoice,
            raw.phaserLfoShape)), hard(vortex::sequencer::phaserLfoShapeTargetChoice));
    setModulatedTarget(flangerRateValue, sequenced(
        vortex::sequencer::flangerRateTargetChoice, raw.flangerRate), hard(vortex::sequencer::flangerRateTargetChoice));
    setModulatedTarget(flangerDepthValue, juce::jlimit(0.0f, 1.0f,
        sequenced(vortex::sequencer::flangerDepthTargetChoice,
            raw.flangerDepth) * 0.01f), hard(vortex::sequencer::flangerDepthTargetChoice));
    setModulatedTarget(flangerFeedbackValue, flangerFeedbackCoefficient(
        sequenced(vortex::sequencer::flangerFeedbackTargetChoice,
            raw.flangerFeedback)), hard(vortex::sequencer::flangerFeedbackTargetChoice));
    setModulatedTarget(flangerPhaseValue, juce::jlimit(0.0f, 180.0f,
        sequenced(vortex::sequencer::flangerPhaseTargetChoice, raw.flangerPhase)), hard(vortex::sequencer::flangerPhaseTargetChoice));
    setModulatedTarget(flangerOffsetValue, juce::jlimit(0.0f, 12.0f,
        sequenced(vortex::sequencer::flangerOffsetTargetChoice, raw.flangerOffset)), hard(vortex::sequencer::flangerOffsetTargetChoice));
    setModulatedTarget(flangerShapeValue, juce::jlimit(0.0f, 7.0f,
        sequenced(vortex::sequencer::flangerShapeTargetChoice,
            raw.flangerShape)), hard(vortex::sequencer::flangerShapeTargetChoice));
    setModulatedTarget(flangerToneValue, juce::jlimit(0.0f, 1.0f,
        sequenced(vortex::sequencer::flangerToneTargetChoice,
            raw.flangerTone) * 0.01f), hard(vortex::sequencer::flangerToneTargetChoice));
    setModulatedTarget(doublerTightnessValue, juce::jlimit(0.0f, 1.0f,
        sequenced(vortex::sequencer::doublerTightnessTargetChoice,
            raw.doublerTightness) * 0.01f), hard(vortex::sequencer::doublerTightnessTargetChoice));
    setModulatedTarget(doublerDetuneValue, juce::jlimit(0.0f, 1.0f,
        sequenced(vortex::sequencer::doublerDetuneTargetChoice,
            raw.doublerDetune) * 0.01f), hard(vortex::sequencer::doublerDetuneTargetChoice));
    setModulatedTarget(doublerSpreadValue, juce::jlimit(0.0f, 1.0f,
        sequenced(vortex::sequencer::doublerSpreadTargetChoice,
            raw.doublerSpread) * 0.01f), hard(vortex::sequencer::doublerSpreadTargetChoice));
    setModulatedTarget(doublerPitchDepthValue, juce::jlimit(0.0f, 250.0f,
        sequenced(vortex::sequencer::doublerPitchDepthTargetChoice,
            raw.doublerPitchDepth)), hard(vortex::sequencer::doublerPitchDepthTargetChoice));
    setModulatedTarget(doublerPitchRateValue, juce::jlimit(0.0f, 100.0f,
        sequenced(vortex::sequencer::doublerPitchRateTargetChoice,
            raw.doublerPitchRate)), hard(vortex::sequencer::doublerPitchRateTargetChoice));
    setModulatedTarget(doublerTimingValue, juce::jlimit(0.0f, 800.0f,
        sequenced(vortex::sequencer::doublerTimingTargetChoice,
            raw.doublerTiming)), hard(vortex::sequencer::doublerTimingTargetChoice));
    const int doublerVoices = juce::jlimit(1, 8, juce::roundToInt(
        sequenced(vortex::sequencer::doublerVoicesTargetChoice,
            raw.doublerVoices)));
    const float doublerVoiceTargetGain = 1.0f /
        std::pow(static_cast<float>(doublerVoices), 0.70f);
    for (int v = 0; v < 8; ++v)
        doublerVoiceGain[static_cast<size_t>(v)].setTargetValue(
            v < doublerVoices ? doublerVoiceTargetGain : 0.0f);
    const std::array<const std::atomic<float>*, 4> enabledValues {
        raw.chorusEnabled, raw.phaserEnabled, raw.flangerEnabled, raw.doublerEnabled };
    const std::array<int, 4> enableTargets {
        vortex::sequencer::chorusEnabledTargetChoice,
        vortex::sequencer::phaserEnabledTargetChoice,
        vortex::sequencer::flangerEnabledTargetChoice,
        vortex::sequencer::doublerEnabledTargetChoice };
    for (size_t e = 0; e < effectEnabledValues.size(); ++e)
        setModulatedTarget(effectEnabledValues[e], 
            sequenced(enableTargets[e], enabledValues[e]) >= 0.5f ? 1.0f : 0.0f, hard(enableTargets[e]));
    constexpr std::array<int, 4> levelTargets {
        vortex::sequencer::chorusLevelTargetChoice,
        vortex::sequencer::phaserLevelTargetChoice,
        vortex::sequencer::flangerLevelTargetChoice,
        vortex::sequencer::doublerLevelTargetChoice };
    for (size_t i = 0; i < effectLevelValues.size(); ++i)
        setModulatedTarget(effectLevelValues[i], juce::jlimit(0.0f, 2.0f,
            sequenced(levelTargets[i], raw.effectLevels[i]) * 0.01f), hard(levelTargets[i]));
    setModulatedTarget(mixValue, juce::jlimit(0.0f, 1.0f,
        sequenced(vortex::sequencer::mixTargetChoice, raw.mix) * 0.01f), hard(vortex::sequencer::mixTargetChoice));
    setModulatedTarget(outputGainValue, juce::Decibels::decibelsToGain(
        sequenced(vortex::sequencer::outputTargetChoice, raw.output)), hard(vortex::sequencer::outputTargetChoice));

    std::array<vortex::sequencer::GateStepMode,
               vortex::sequencer::stepCount> gateSteps {};
    if (gateEnabled)
        for (int step = 0; step < vortex::sequencer::stepCount; ++step)
            gateSteps[static_cast<size_t>(step)] =
                vortex::sequencer::gateStepModeFromChoice(
                    load(raw.sequencerGateSteps[static_cast<size_t>(step)]));
    const float shortLength = juce::jlimit(0.10f, 0.60f, sequenced(
        vortex::sequencer::sequencerGateShortTargetChoice,
        raw.sequencerGateShortLength));
    const float longLength = juce::jlimit(0.65f, 0.95f, sequenced(
        vortex::sequencer::sequencerGateLongTargetChoice,
        raw.sequencerGateLongLength));
    const bool gateProcessing = gateEnabled || !sequencerGateEnvelopes.open();
    const double gateAttack = gateProcessing ? vortex::sequencer::gateSmoothingCoefficient(
        juce::jlimit(0.0f, 100.0f, sequenced(vortex::sequencer::sequencerGateAttackTargetChoice,
            raw.sequencerGateAttack)), currentSampleRate) : 0.0f;
    const double gateRelease = gateProcessing ? vortex::sequencer::gateSmoothingCoefficient(
        juce::jlimit(0.0f, 100.0f, sequenced(vortex::sequencer::sequencerGateReleaseTargetChoice,
            raw.sequencerGateRelease)), currentSampleRate) : 0.0f;
    int gateActiveStep = -1;


    // Moderate Doubler-only wet boost. Dry input and other engines are unchanged.
    constexpr float doublerWetGain = 1.3335214f; // +2.5 dB

    std::array<float, channelCount> finalPhaserHz { 0.0f, 0.0f };
    float finalPhaserMinimum = 0.0f, finalPhaserMaximum = 0.0f;
    // Phaser guide ranges are read by the GUI only after this block. Retain
    // the last active smoothed values; compute their exponentials just once.
    float lastPhaserCenterForGuide = 0.0f;
    float lastPhaserDepthForGuide = 0.0f;
    bool phaserGuideWasActive = false;
    // UI-only markers: capture the actual last-sample tap positions from
    // each active Chorus voice, alongside the existing Doubler extrema.
    std::array<float, 2> finalChorusMs {}, finalDoublerMs {};
    std::array<float, 8> finalChorusVoiceMs {};
    int finalChorusVoiceCount = 0;
    std::array<float, channelCount> finalFlangerMs {};
    bool chorusGuideHasTap = false, doublerGuideHasTap = false;
    float finalChorusMinimumMs = 0.0f, finalChorusMaximumMs = 0.0f;
    float finalFlangerMinimumMs = 0.0f, finalFlangerMaximumMs = 0.0f;
    float finalDoublerMinimumMs = 0.0f, finalDoublerMaximumMs = 0.0f;
    auto* left = mainOutput.getWritePointer(0);
    auto* right = activeChannels > 1 ? mainOutput.getWritePointer(1) : nullptr;
    // A stable read-head transition is triggered at most once per 60 ms,
    // even during continuous mouse movement or sequencer automation.
    const float targetDoublerBaseMs = 10.0f
        + 23.0f * (1.0f - doublerTightnessValue.getTargetValue())
        + doublerTimingValue.getTargetValue();
    const float baseFadeStep = 1.0f / static_cast<float>(
        juce::jmax(1.0, currentSampleRate * 0.060));
    // Broad, logarithmic tone range. Calculated once per sample for smooth
    // knob/sequence modulation; its two filter stages are continuous.
    constexpr float flangerDarkCutoffHz = 160.0f;
    constexpr float flangerBrightCutoffHz = 16000.0f;
    // Shared by Doubler voice rendering and LFO phase advancement.
    constexpr std::array<float, 8> voicePitchSpeed {
        0.86f, 1.09f, 0.93f, 1.17f,
        0.79f, 1.26f, 1.03f, 1.36f };
    // The first two Doubler voices retain their original 220-ms detune cycle.
    // Independent cycles for voices 3-8 prevent their pitch-shift crossfades
    // from lining up, without increasing the selected number of cents.
    constexpr std::array<float, 8> voiceDetuneCycleSeconds {
        0.220f, 0.220f, 0.187f, 0.257f,
        0.202f, 0.291f, 0.239f, 0.273f };
    // A level-balanced emphasis on the outer offsets restores audible
    // beating when several voices are active. At 0c all weights are unity.
    constexpr std::array<float, 8> voiceDetuneEmphasis {
        1.44f, 1.44f, 0.86f, 0.86f,
        0.54f, 0.54f, 1.16f, 1.16f };
    // Reuse calculations for steady parameters. While automating, a changed
    // sample value still gets the original precise calculation immediately.
    float lastTone = -1.0f, cachedToneAlpha = 0.0f;
    float cachedToneBlend = 0.0f;
    float lastPitchRate = -1.0f, lastPitchDepth = -1.0f;
    float cachedPitchHz = 0.0f, cachedPitchSweepMs = 0.0f;
    float lastDoublerSpread = -1.0f;
    std::array<float, 8> doublerLeftPan {}, doublerRightPan {};
    constexpr std::array<float, 8> voicePan {
        -0.94f, 0.94f, -0.44f, 0.44f,
        -0.73f, 0.73f, -0.23f, 0.23f };
    for (int sample = 0; sample < sampleCount; ++sample)
    {
        const float dryL = left[sample];
        const float dryR = right != nullptr ? right[sample] : dryL;
        float gateTarget = 1.0f;
        if (gateEnabled)
        {
            gateActiveStep = -1;
            const double rawPhase=gateClock.phase+static_cast<double>(sample)*gateClock.increment;
            const double gatePhase=gateClock.stepped?juce::jlimit(gateClock.stepBase,gateClock.stepBase+0.999999,rawPhase):rawPhase;
            if(gateClock.enabled && gateClock.running && sample>=gateClock.from && sample<gateClock.until
                && (!gateClock.once || vortex::sequencer::oncePhaseActive(gatePhase,gateClock.length)))
            {
                const auto position=vortex::sequencer::positionForPhase(gatePhase,
                    gateClock.last-gateClock.first+1,gateClock.direction);
                gateActiveStep = gateClock.first + position.current;
                gateTarget = vortex::sequencer::gateStepTarget(
                    gateSteps[static_cast<size_t>(gateActiveStep)],
                    position.fraction, shortLength, longLength);
            }
        }
        const auto gateGains = gateProcessing
            ? sequencerGateEnvelopes.advance(gateMode, gateTarget, gateAttack, gateRelease)
            : std::array<float, 3> { 1.0f, 1.0f, 1.0f };

        float effectInputL = dryL * gateGains[0];
        float effectInputR = dryR * gateGains[0];
        // Every continuously variable control moves at sample rate, not once per block.
        const float chorusRate = chorusRateValue.getNextValue();
        const float chorusLfoShape = chorusLfoShapeValue.getNextValue();
        const float chorusDepth = chorusDepthValue.getNextValue();
        const float chorusFeedback = chorusFeedbackValue.getNextValue();
        const float chorusPreDelay = chorusPreDelayValue.getNextValue();
        const float chorusWidth = chorusWidthValue.getNextValue();
        const float phaserRate = phaserRateValue.getNextValue();
        const float phaserDepth = phaserDepthValue.getNextValue();
        const float phaserStageChoice = phaserStagesValue.getNextValue();
        const float phaserCenter = phaserCenterValue.getNextValue();
        const float phaserFeedback = phaserFeedbackValue.getNextValue();
        const float phaserStereo = phaserStereoValue.getNextValue();
        const float phaserLfoShape = phaserLfoShapeValue.getNextValue();
        // Keep the existing enable fades sample-accurate. The expensive DSP
        // stops only once a voice has become fully inaudible; it remains live
        // throughout the fade so switching effects does not click.
        std::array<float, 4> effectGains {};
        for (size_t e = 0; e < effectGains.size(); ++e)
            effectGains[e] = effectEnabledValues[e].getNextValue();
        // An entirely bypassed plugin needs no effect DSP either. Keep each
        // delay ring current so re-engaging the main power switch is seamless.
        const float bypass = bypassValue.getNextValue();
        const bool anyEffectAudible = bypass < 1.0f;
        const bool runChorus  = anyEffectAudible && effectGains[0] > 0.0000001f;
        const float chorusMode = chorusModeBlend.getNextValue();
        const bool runChorus1 = runChorus && chorusMode < 1.0f;
        const bool runChorus2 = runChorus && chorusMode > 0.0f;
        const bool runPhaser  = anyEffectAudible && effectGains[1] > 0.0000001f;
        const bool runFlanger = anyEffectAudible && effectGains[2] > 0.0000001f;
        const bool runDoubler = anyEffectAudible && effectGains[3] > 0.0000001f;
        // There are no long phaser tails to retain when it is switched off.
        // Clearing the small state only once prevents an old sweep reappearing
        // after re-enabling the effect minutes later.
        if (! runPhaser && phaserProcessingLastSample)
        {
            for (auto& state : phaserState) state.fill(0.0f);
            phaserFeedbackSample.fill(0.0f);
        }
        phaserProcessingLastSample = runPhaser;
        if (! runFlanger && flangerProcessingLastSample)
        {
            flangerFeedbackSample.fill(0.0f);
            flangerToneState.fill(0.0f);
            flangerToneSecondState.fill(0.0f);
        }
        flangerProcessingLastSample = runFlanger;
        if (runPhaser)
        {
            lastPhaserCenterForGuide = phaserCenter;
            lastPhaserDepthForGuide = phaserDepth;
            phaserGuideWasActive = true;
        }
        const float flangerRate = flangerRateValue.getNextValue();
        const float flangerDepth = flangerDepthValue.getNextValue();
        const float flangerFeedback = flangerFeedbackValue.getNextValue();
        const float flangerStereoPhase = flangerPhaseValue.getNextValue();
        const float flangerOffset = flangerOffsetValue.getNextValue();
        const float flangerShape = flangerShapeValue.getNextValue();
        const float flangerTone = flangerToneValue.getNextValue();
        // Calculate once per sample, shared by both channels.
        float flangerToneAlpha = 0.0f;
        float flangerUnfilteredBlend = 0.0f;
        if (runFlanger)
        {
            if (flangerTone != lastTone)
            {
                const float flangerToneCutoff = flangerDarkCutoffHz * std::pow(
                    flangerBrightCutoffHz / flangerDarkCutoffHz, flangerTone);
                cachedToneAlpha = 1.0f - std::exp(
                    -juce::MathConstants<float>::twoPi * flangerToneCutoff
                        / static_cast<float>(currentSampleRate));
                cachedToneBlend = juce::jlimit(0.0f, 1.0f,
                    (flangerTone - 0.88f) / 0.12f);
                lastTone = flangerTone;
            }
            flangerToneAlpha = cachedToneAlpha;
            flangerUnfilteredBlend = cachedToneBlend;
        }
        // Tightness/Timing use a tap crossfade below, not a moving read head.
        const float doublerDetune = doublerDetuneValue.getNextValue();
        const float doublerSpread = doublerSpreadValue.getNextValue();
        const float doublerPitchDepth = doublerPitchDepthValue.getNextValue();
        const float doublerPitchRate = doublerPitchRateValue.getNextValue();
        std::array<float, 8> voiceGains {};
        for (int v = 0; v < 8; ++v)
            voiceGains[static_cast<size_t>(v)] =
                chorusVoiceGain[static_cast<size_t>(v)].getNextValue();
        // Retain a normalised multi-voice contribution for feedback colour,
        // while a dedicated primary tap prevents the regeneration from being
        // averaged away as more Chorus voices are enabled.
        float chorusFeedbackNormaliser = 1.0f;
        if (runChorus1)
        {
            float chorusVoiceGainSum = 0.0f;
            float farthestChorusVoiceOffsetMs = 0.15f;
            for (size_t voice = 0; voice < voiceGains.size(); ++voice)
            {
                chorusVoiceGainSum += voiceGains[voice];
                if (voiceGains[voice] > 0.000001f)
                    farthestChorusVoiceOffsetMs = 0.15f
                        + 12.0f * static_cast<float>(voice) / 7.0f;
            }
            finalChorusMinimumMs = chorusPreDelay + 0.15f;
            finalChorusMaximumMs = chorusPreDelay
                + farthestChorusVoiceOffsetMs + 2.0f * chorusDepth;
            chorusFeedbackNormaliser = 1.0f / juce::jmax(1.0f, chorusVoiceGainSum);
        }
        if (runFlanger)
        {
            finalFlangerMinimumMs = 0.4f + flangerOffset;
            finalFlangerMaximumMs = finalFlangerMinimumMs + 5.0f * flangerDepth;
        }

        std::array<float, channelCount> chorusSamples {};
        std::array<float, channelCount> phaserSamples {};
        std::array<float, channelCount> flangerSamples {};
        std::array<float, channelCount> doublerSamples {};
        std::array<float, 8> doubleVoiceGains {};
        for (size_t v = 0; v < doubleVoiceGains.size(); ++v)
            doubleVoiceGains[v] = doublerVoiceGain[v].getNextValue();
        if (runDoubler && doublerDetune > 0.000001f)
        {
            // Redistribute, rather than raise, the Doubler's summed voice
            // level. This follows the already-smoothed voice gains so
            // changes to VOICES stay continuous with no abrupt gain jump.
            float baseGainSum = 0.0f;
            float emphasisedGainSum = 0.0f;
            for (size_t v = 0; v < doubleVoiceGains.size(); ++v)
            {
                const float voiceGain = doubleVoiceGains[v];
                baseGainSum += voiceGain;
                const float emphasis = 1.0f + doublerDetune
                    * (voiceDetuneEmphasis[v] - 1.0f);
                doubleVoiceGains[v] = voiceGain * emphasis;
                emphasisedGainSum += doubleVoiceGains[v];
            }
            if (emphasisedGainSum > 0.000001f)
            {
                const float trim = baseGainSum / emphasisedGainSum;
                for (auto& voiceGain : doubleVoiceGains)
                    voiceGain *= trim;
            }
        }
        // The AIR-style percentage is a *Vortex* scaling, not a claim about
        // AIR's undisclosed mapping: 250% here means ~+/-120 cents peak.
        float pitchHz = 0.0f;
        float pitchSweepMs = 0.0f;
        if (runDoubler)
        {
            if (doublerPitchRate != lastPitchRate
                || doublerPitchDepth != lastPitchDepth)
            {
                const float pitchCents = 120.0f * doublerPitchDepth / 250.0f;
                cachedPitchHz = 0.10f + 3.50f * std::pow(
                    doublerPitchRate * 0.01f, 1.70f);
                const float pitchRatio = std::exp2(pitchCents / 1200.0f) - 1.0f;
                cachedPitchSweepMs = pitchRatio * 1000.0f /
                    (juce::MathConstants<float>::twoPi * cachedPitchHz);
                lastPitchRate = doublerPitchRate;
                lastPitchDepth = doublerPitchDepth;
            }
            pitchHz = cachedPitchHz;
            pitchSweepMs = cachedPitchSweepMs;
            if (doublerSpread != lastDoublerSpread)
            {
                for (size_t v = 0; v < voicePan.size(); ++v)
                {
                    const float pan = doublerSpread * voicePan[v];
                    doublerLeftPan[v] = std::sqrt(1.0f - pan);
                    doublerRightPan[v] = std::sqrt(1.0f + pan);
                }
                lastDoublerSpread = doublerSpread;
            }
            if (doublerBaseFade >= 1.0f
                && std::abs(targetDoublerBaseMs - doublerBaseToMs) > 0.5f)
            {
                doublerBaseFromMs = doublerBaseToMs;
                doublerBaseToMs = targetDoublerBaseMs;
                doublerBaseFade = 0.0f;
            }
        }
        else
        {
            // Prepare the edited Timing/Tightness while off; don't trigger
            // an old delay-head crossfade when the engine comes back on.
            doublerBaseFromMs = doublerBaseToMs = targetDoublerBaseMs;
            doublerBaseFade = 1.0f;
        }
        const float delayFade = juce::jlimit(0.0f, 1.0f, doublerBaseFade);
        if (runDoubler)
            doublerBaseFade = juce::jmin(1.0f, doublerBaseFade + baseFadeStep);
        for (int channel = 0; channel < activeChannels; ++channel)
        {
            const auto c = static_cast<size_t>(channel);
            const float input = channel == 0 ? effectInputL : effectInputR;
            // Stable phase positions: changing voice count crossfades voices,
            // rather than instantly retuning every previously active voice.
            auto& chorusLine = chorusDelay[c];
            if (runChorus1)
            {
                chorusLine[static_cast<size_t>(chorusWriteIndex)] =
                    sanitiseSample(input + chorusFeedback * chorusFeedbackSample[c], 16.0f);
                float chorusWet = 0.0f;
                float chorusPrimaryTap = 0.0f;
                // Independent, gently detuned LFO clocks prevent the voices from
                // perpetually sweeping together. Each tap also gets its own static
                // delay offset and gently asymmetrical modulation shape.
                for (int voice = 0; voice < 8; ++voice)
                {
                    const float gain = voiceGains[static_cast<size_t>(voice)];
                    if (gain <= 0.0000001f) continue;
                    const float stereoPhase = channel == 0 ? 0.0f
                        : 0.26f + 0.018f * static_cast<float>(voice);
                    const float phaseUnwrapped = static_cast<float>(
                        chorusVoicePhases[static_cast<size_t>(voice)]) + stereoPhase;
                    const bool wrapsIntoNextCycle = phaseUnwrapped >= 1.0f;
                    const float phase = phaseUnwrapped
                        - (wrapsIntoNextCycle ? 1.0f : 0.0f);
                    const size_t v = static_cast<size_t>(voice);
                    const float randomStart = wrapsIntoNextCycle
                        ? chorusRandomNext[v] : chorusRandomCurrent[v];
                    const float randomEnd = wrapsIntoNextCycle
                        ? chorusRandomFuture[v] : chorusRandomNext[v];
                    const int firstShape = juce::jlimit(0, 7,
                        static_cast<int>(chorusLfoShape));
                    const int nextShape = juce::jmin(7, firstShape + 1);
                    const float shapeBlend = chorusLfoShape
                        - static_cast<float>(firstShape);
                    const float firstWave = chorusShapeWave(firstShape, phase,
                        voice, randomStart, randomEnd, modulationSineTable,
                        modulationRoundedSquareTable);
                    const float requestedWave = shapeBlend == 0.0f
                        ? firstWave : firstWave + shapeBlend * (
                            chorusShapeWave(nextShape, phase,
                                voice, randomStart, randomEnd, modulationSineTable,
                                modulationRoundedSquareTable) - firstWave);
                    // Curved and discontinuous LFO choices must not jump the
                    // fractional delay reader abruptly at the waveform wrap.
                    // A normally tracking sine remains unfiltered.
                    auto& waveState = chorusWaveSmoothed[c][v];
                    waveState = vortex::expansion::advanceModulationWave(waveState, requestedWave, chorusLfoShape,
                        chorusWaveSmoothingAlpha,
                        14.0f * chorusRate / static_cast<float>(currentSampleRate) + 0.00001f,
                        chorusDepth * static_cast<float>(currentSampleRate * .001));
                    const float tapOffsetMs = 0.15f
                        + 12.0f * static_cast<float>(voice) / 7.0f;
                    const float delayMs = tapOffsetMs + chorusPreDelay
                        + chorusDepth * (1.0f + waveState);
                    if (sample == sampleCount - 1)
                    {
                        // Keep the original extrema for the red guide's
                        // existing data contract. Publish one position per
                        // voice instead of drawing only those two extrema.
                        if (! chorusGuideHasTap)
                        {
                            finalChorusMs[0] = finalChorusMs[1] = delayMs;
                            chorusGuideHasTap = true;
                        }
                        else
                        {
                            finalChorusMs[0] = juce::jmin(finalChorusMs[0], delayMs);
                            finalChorusMs[1] = juce::jmax(finalChorusMs[1], delayMs);
                        }
                        if (channel == 0)
                        {
                            finalChorusVoiceMs[v] = delayMs;
                            finalChorusVoiceCount = juce::jmax(
                                finalChorusVoiceCount, voice + 1);
                        }
                        else
                        {
                            finalChorusVoiceMs[v] = 0.5f *
                                (finalChorusVoiceMs[v] + delayMs);
                        }
                    }
                    const float tap = readDelay(
                        chorusLine, chorusWriteIndex,
                        delayMs * static_cast<float>(currentSampleRate * 0.001));
                    // New voices occupy progressively different delays and
                    // stereo positions; the VOICES knob now changes width and
                    // ensemble density, not only the tap count.
                    constexpr std::array<float, 8> chorusVoicePan {
                        0.0f, -0.9f, 0.9f, -0.5f,
                        0.5f, -1.0f, 1.0f, 0.0f };
                    const float stereoWeight = activeChannels == 2
                        ? 1.0f + (channel == 0 ? -0.40f : 0.40f) * chorusVoicePan[v]
                        : 1.0f;
                    chorusWet += gain * stereoWeight * tap;
                    if (voice == 0)
                        chorusPrimaryTap = tap;
                }
                const float chorusAveragedTap =
                    chorusWet * chorusFeedbackNormaliser;
                const float chorusFeedbackTap =
                    0.75f * chorusPrimaryTap + 0.25f * chorusAveragedTap;
                // A bounded feedback sample keeps extreme settings controlled,
                // while the coefficient itself always remains below unity.
                chorusFeedbackSample[c] = std::tanh(chorusFeedbackTap);
                chorusSamples[c] = chorusWet;
            }
            else
            {
                // Lightweight ring-buffer input history, no feedback or
                // multi-voice taps. Fresh audio is ready when switched on.
                chorusLine[static_cast<size_t>(chorusWriteIndex)] = input;
                chorusFeedbackSample[c] = 0.0f;
            }

            if (runPhaser)
            {
                // Wide logarithmic sweep around an independently adjustable centre.
                // Spread offsets the R-channel LFO from 0 to 180 degrees.
                const float stereoOffset = channel == 0 ? 0.0f
                    : phaserStereo / 360.0f;
                const float phaseUnwrapped = static_cast<float>(phaserPhase)
                    + stereoOffset;
                const bool wrapsIntoNextCycle = phaseUnwrapped >= 1.0f;
                const float phase = phaseUnwrapped
                    - (wrapsIntoNextCycle ? 1.0f : 0.0f);
                const float randomStart = wrapsIntoNextCycle
                    ? phaserRandomNext : phaserRandomCurrent;
                const float randomEnd = wrapsIntoNextCycle
                    ? phaserRandomFuture : phaserRandomNext;
                const int firstShape = juce::jlimit(0, 7,
                    static_cast<int>(phaserLfoShape));
                const int nextShape = juce::jmin(7, firstShape + 1);
                const float blend = phaserLfoShape - static_cast<float>(firstShape);
                const auto waveAt = [&](int shape)
                {
                    // Preserve the original Phaser sine shape at WAVE=0.
                    if (shape == 0)
                        return modulationSine(modulationSineTable, phase);
                    return chorusShapeWave(shape, phase, 0, randomStart,
                        randomEnd, modulationSineTable, modulationRoundedSquareTable);
                };
                const float firstWave = waveAt(firstShape);
                const float requestedWave = blend == 0.0f
                    ? firstWave : juce::jmap(blend, firstWave,
                        waveAt(nextShape));
                // Smooth steep/switching waveforms before moving the all-pass
                // frequencies; a normally tracking sine remains unfiltered.
                auto& waveState = phaserWaveSmoothed[c];
                waveState = vortex::expansion::advanceModulationWave(waveState, requestedWave, phaserLfoShape,
                    chorusWaveSmoothingAlpha,
                    7.0f * phaserRate / static_cast<float>(currentSampleRate) + 0.00001f, 0.0f);
                const float phaserWave = waveState;
                const float maxFrequency = juce::jmin(12000.0f,
                    static_cast<float>(currentSampleRate * 0.40));
                const float phaserFrequency = juce::jlimit(25.0f,
                    maxFrequency, phaserCenter * std::exp2(
                        phaserDepth * 3.0f * phaserWave));
                finalPhaserHz[c] = phaserFrequency;
                // Use separate pole frequencies to spread the notches instead of
                // stacking coincident all-pass stages. Per-stage state stays live
                // so stage-count changes can crossfade without discontinuities.
                float phased = input + phaserFeedback * phaserFeedbackSample[c];
                std::array<float, 6> stageOutputs {};
                for (int pair = 0; pair < maxPhaserStages / 2; ++pair)
                {
                    const float poleFrequency = juce::jlimit(25.0f,
                        maxFrequency, phaserFrequency
                            * phaserPoleRatios[static_cast<size_t>(pair)]);
                    const float tablePosition = juce::jlimit(0.0f,
                        static_cast<float>(phaserCoefficientTableSize),
                        (poleFrequency - 25.0f) * phaserCoefficientTableScale);
                    const int lowerIndex = juce::jmin(
                        phaserCoefficientTableSize - 1,
                        static_cast<int>(tablePosition));
                    const float fraction = tablePosition
                        - static_cast<float>(lowerIndex);
                    const float lowerCoefficient = phaserCoefficientTable[
                        static_cast<size_t>(lowerIndex)];
                    const float coefficient = lowerCoefficient + fraction * (
                        phaserCoefficientTable[
                            static_cast<size_t>(lowerIndex + 1)]
                        - lowerCoefficient);
                    // Each pair shares a coefficient but has independent state.
                    for (int pole = 0; pole < 2; ++pole)
                    {
                        auto& state = phaserState[c][
                            static_cast<size_t>(pair * 2 + pole)];
                        const float next = coefficient * phased + state;
                        state = phased - coefficient * next;
                        phased = next;
                    }
                    stageOutputs[static_cast<size_t>(pair)] = phased;
                }
                const int lowerStage = juce::jlimit(0, 5,
                    static_cast<int>(phaserStageChoice));
                const int upperStage = juce::jmin(5, lowerStage + 1);
                const float selectedPhased = juce::jmap(
                    phaserStageChoice - static_cast<float>(lowerStage),
                    stageOutputs[static_cast<size_t>(lowerStage)],
                    stageOutputs[static_cast<size_t>(upperStage)]);
                // Bounded feedback and pure all-pass wet output: dry/wet mixing
                // occurs once in Vortex's common MIX stage, restoring deep notches.
                phaserFeedbackSample[c] = std::tanh(selectedPhased);
                phaserSamples[c] = sanitiseSample(selectedPhased, 8.0f);
            }

            auto& flangerLine = flangerDelay[c];
            if (runFlanger)
            {
                flangerLine[static_cast<size_t>(flangerWriteIndex)] = sanitiseSample(
                    input + flangerFeedback * flangerFeedbackSample[c], 16.0f);
                // Left oscillator stays anchored. PHASE rotates only the right
                // oscillator; 90 degrees reproduces the original stereo sweep.
                const float stereoPhase = channel == 0 ? 0.0f
                    : flangerStereoPhase / 360.0f;
                const float phaseUnwrapped = static_cast<float>(flangerPhase)
                    + stereoPhase;
                const bool wrapsIntoNextCycle = phaseUnwrapped >= 1.0f;
                const float phase = phaseUnwrapped
                    - (wrapsIntoNextCycle ? 1.0f : 0.0f);
                const float randomStart = wrapsIntoNextCycle
                    ? flangerRandomNext : flangerRandomCurrent;
                const float randomEnd = wrapsIntoNextCycle
                    ? flangerRandomFuture : flangerRandomNext;
                const int firstShape = juce::jlimit(0, 7,
                    static_cast<int>(flangerShape));
                const int nextShape = juce::jmin(7, firstShape + 1);
                const float shapeBlend = flangerShape
                    - static_cast<float>(firstShape);
                const auto getFlangerWave = [&](int shape)
                {
                    // The original Flanger sine shape is retained at WAVE=0.
                    if (shape == 0)
                        return modulationSine(modulationSineTable, phase);
                    return chorusShapeWave(shape, phase, 0, randomStart,
                        randomEnd, modulationSineTable, modulationRoundedSquareTable);
                };
                const float firstWave = getFlangerWave(firstShape);
                const float requestedWave = shapeBlend == 0.0f
                    ? firstWave : firstWave + shapeBlend
                        * (getFlangerWave(nextShape) - firstWave);
                // Smooth discontinuous waveforms and parameter transitions
                // before converting the LFO into a fractional delay position.
                auto& waveState = flangerWaveSmoothed[c];
                waveState = vortex::expansion::advanceModulationWave(waveState, requestedWave, flangerShape,
                    chorusWaveSmoothingAlpha,
                    7.0f * flangerRate / static_cast<float>(currentSampleRate) + 0.00001f,
                    2.5f * flangerDepth * static_cast<float>(currentSampleRate * .001));
                const float flangerWave = 0.5f + 0.5f * waveState;
                const float flangeMs = 0.4f + flangerOffset
                    + 5.0f * flangerDepth * flangerWave;
                finalFlangerMs[c] = flangeMs;
                const float flanged = readDelay(flangerLine, flangerWriteIndex,
                    flangeMs * static_cast<float>(currentSampleRate * 0.001));
                // Two-pole tone filter: 0% is deeply dark, 100% is unfiltered.
                // The high end crossfades back to the exact unfiltered tap.
                flangerToneState[c] += flangerToneAlpha
                    * (flanged - flangerToneState[c]);
                flangerToneSecondState[c] += flangerToneAlpha
                    * (flangerToneState[c] - flangerToneSecondState[c]);
                const float colouredWet = juce::jmap(flangerUnfilteredBlend,
                    flangerToneSecondState[c], flanged);
                flangerFeedbackSample[c] = sanitiseSample(colouredWet, 16.0f);
                // Master MIX already supplies the dry path: a second dry blend
                // here masked OFFSET, PHASE, SHAPE and low-feedback changes.
                flangerSamples[c] = sanitiseSample(colouredWet, 16.0f);
            }
            else
            {
                flangerLine[static_cast<size_t>(flangerWriteIndex)] = input;
            }

            // Record the input independently for each host channel; voices
            // are rendered below using their own delays and stereo panning.
            doublerDelay[c][static_cast<size_t>(doublerWriteIndex)] = input;
        }
        if (runDoubler)
        {
        // Eight independent pitch/timing voices.     Constant delay heads are
            // crossfaded for timing changes, while slow modulation is intentional.
            // Stereo pan weights are cached per block and recalculated only
            // when the smoothed SPREAD value changes.
            // Detune is a separate, persistent pitch offset for each voice,
            // not merely more slow delay-time wobble. Opposite-sign pairs
            // give a recognisable stereo ensemble even with P DEPTH at zero.
            // Voices 1 and 2 remain exactly -36/+36 cents at maximum.
            // The additional voices are intentionally not mirror-image pairs,
            // giving a more human ensemble with less mutual reinforcement.
            constexpr std::array<float, 8> voiceDetuneCents {
                -36.0f, 36.0f, -23.0f, 20.0f,
                -13.0f, 15.0f, -29.0f, 27.0f };
            const float maxDelaySamples = static_cast<float>(
                doublerDelay[0].size() - 3);
            finalDoublerMinimumMs = 1350.0f;
            finalDoublerMaximumMs = 0.0f;
            // The live markers are gathered from all audible voices below.
            for (size_t v = 0; v < 8; ++v)
            {
                const float gain = doubleVoiceGains[v];
                if (gain <= 0.0000001f) continue;
                const float pitchWave = modulationSine(modulationSineTable,
                    static_cast<float>(doublerVoicePitchPhases[v]));
                const float driftWave = modulationSine(modulationSineTable,
                    static_cast<float>(doublerVoiceDriftPhases[v]));
                // Two overlapping read heads, a half cycle apart. Voices 1-2
                // retain the original 220-ms cycle; voices 3-8 have distinct
                // cycles. Their span scales with cycle length to preserve the
                // specified cents offsets despite the different head periods.
                // The hidden head wraps only at zero gain to avoid clicks.
                // The first-order cents-to-ratio approximation has <2% error
                // at the largest +/-36-cent offset and avoids expensive pow()
                // calls in the per-sample voice loop.
                const float detunePhase = static_cast<float>(
                    doublerVoiceDetunePhases[v]);
                const float detunePhaseB = detunePhase < 0.5f
                    ? detunePhase + 0.5f : detunePhase - 0.5f;
                const float detuneSin = modulationSine(modulationSineTable,
                    0.5f * detunePhase);
                const float headAGain = detuneSin * detuneSin;
                const float headBGain = 1.0f - headAGain;
                const float detuneSpanSamples = -0.00057762265f
                    * doublerDetune * voiceDetuneCents[v]
                    * static_cast<float>(currentSampleRate
                        * voiceDetuneCycleSeconds[v]);
                const float headAOffset = detuneSpanSamples * (detunePhase - 0.5f);
                const float headBOffset = detuneSpanSamples * (detunePhaseB - 0.5f);
                // Base moves automatically away from the write head when deep
                // pitch sweeps are selected; there is no clipped/cusped LFO.
                const float sweptMs = pitchSweepMs / voicePitchSpeed[v]
                    * (1.0f + pitchWave);
                const float voiceOffsetMs = 2.0f + 3.5f * static_cast<float>(v)
                    + 1.3f * static_cast<float>(v % 3);
                const float wanderingMs = doublerDetune * 1.5f * (1.0f + driftWave);
                const float fromMs = doublerBaseFromMs + voiceOffsetMs
                    + wanderingMs + sweptMs;
                const float toMs = doublerBaseToMs + voiceOffsetMs
                    + wanderingMs + sweptMs;
                // Guide includes both Timing crossfade heads and the moving
                // pitch/detune read positions; this does not change audio.
                const float samplesToMs = 1000.0f /
                    static_cast<float>(currentSampleRate);
                const float readingMs = juce::jmap(delayFade, fromMs, toMs)
                    + (headAGain * headAOffset + headBGain * headBOffset) * samplesToMs;
                if (sample == sampleCount - 1)
                {
                    const float currentMs = juce::jmax(0.0f, readingMs);
                    if (! doublerGuideHasTap)
                    {
                        finalDoublerMs[0] = finalDoublerMs[1] = currentMs;
                        doublerGuideHasTap = true;
                    }
                    else
                    {
                        finalDoublerMs[0] = juce::jmin(finalDoublerMs[0], currentMs);
                        finalDoublerMs[1] = juce::jmax(finalDoublerMs[1], currentMs);
                    }
                }
                const float headMinimumMs = juce::jmin(headAOffset, headBOffset)
                    * samplesToMs;
                const float headMaximumMs = juce::jmax(headAOffset, headBOffset)
                    * samplesToMs;
                finalDoublerMinimumMs = juce::jmin(finalDoublerMinimumMs,
                    juce::jmax(0.0f, juce::jmin(fromMs, toMs) + headMinimumMs));
                finalDoublerMaximumMs = juce::jmax(finalDoublerMaximumMs,
                    juce::jmin(1350.0f, juce::jmax(fromMs, toMs) + headMaximumMs));
                const float fromSamples = juce::jlimit(1.0f, maxDelaySamples,
                    fromMs * static_cast<float>(currentSampleRate * 0.001));
                const float toSamples = juce::jlimit(1.0f, maxDelaySamples,
                    toMs * static_cast<float>(currentSampleRate * 0.001));
                // Apply the same detune to both sides of the Timing/Tightness
                // crossfade. Thus either control can move while detuning without
                // resetting pitch phases or jumping the active delay position.
                const auto readDetuned = [&](size_t channel, float delaySamples)
                {
                    const auto& line = doublerDelay[channel];
                    const float tapA = readDelay(line, doublerWriteIndex,
                        juce::jlimit(1.0f, maxDelaySamples,
                            delaySamples + headAOffset));
                    if (headAOffset == headBOffset)
                        return tapA; // Both read heads coincide (Detune at zero).
                    const float tapB = readDelay(line, doublerWriteIndex,
                        juce::jlimit(1.0f, maxDelaySamples,
                            delaySamples + headBOffset));
                    return headAGain * tapA + headBGain * tapB;
                };
                const float leftTap = delayFade >= 1.0f
                    ? readDetuned(0, toSamples)
                    : (delayFade <= 0.0f
                        ? readDetuned(0, fromSamples)
                        : juce::jmap(delayFade,
                            readDetuned(0, fromSamples),
                            readDetuned(0, toSamples)));
                float doubleVoice = leftTap;
                if (activeChannels == 2)
                {
                    const float rightTap = delayFade >= 1.0f
                        ? readDetuned(1, toSamples)
                        : (delayFade <= 0.0f
                            ? readDetuned(1, fromSamples)
                            : juce::jmap(delayFade,
                                readDetuned(1, fromSamples),
                                readDetuned(1, toSamples)));
                    doubleVoice = 0.5f * (leftTap + rightTap);
                    // At Spread 0 the two channels match. At 100% the pairs
                    // occupy distinct, nearly hard-panned stereo positions.
                    doublerSamples[0] += gain * doublerLeftPan[v] * doubleVoice;
                    doublerSamples[1] += gain * doublerRightPan[v] * doubleVoice;
                }
                else
                    doublerSamples[0] += gain * doubleVoice;
            }
            // Boost the completed Doubler wet signal equally for both routing modes.
            for (auto& channelWet : doublerSamples)
                channelWet *= doublerWetGain;
        }
        // Stereo width alters the wet sides, without changing dry input level.
        if (runChorus1 && activeChannels == 2)
        {
            const float mid = 0.5f * (chorusSamples[0] + chorusSamples[1]);
            chorusSamples[0] = mid + chorusWidth * (chorusSamples[0] - mid);
            chorusSamples[1] = mid + chorusWidth * (chorusSamples[1] - mid);
        }
        // Chorus 2 has independent delay history and feedback. Both engines
        // run only during a 25 ms mode crossfade; the inactive engine merely
        // observes input so selecting it cannot expose stale delay history.
        if (runChorus2)
        {
            vortex::chorus2::Guide guide;
            const bool publishGuide = sample == sampleCount - 1 && chorusMode >= 0.5f;
            const auto alternate = chorus2Engine.process({ effectInputL, effectInputR },
                activeChannels == 1, chorusRate, chorusDepth, chorusPreDelay,
                chorusFeedback, chorusWidth, chorusLfoShape, voiceGains,
                publishGuide ? &guide : nullptr);
            for (int channel = 0; channel < activeChannels; ++channel)
            {
                const auto c = static_cast<size_t>(channel);
                chorusSamples[c] = runChorus1
                    ? chorusSamples[c] + chorusMode * (alternate[c] - chorusSamples[c])
                    : alternate[c];
            }
            if (publishGuide)
            {
                finalChorusVoiceMs = guide.positions;
                finalChorusVoiceCount = guide.count;
                finalChorusMinimumMs = guide.low;
                finalChorusMaximumMs = guide.high;
                if (guide.count > 0)
                {
                    finalChorusMs[0] = finalChorusMs[1] = guide.positions[0];
                    for (int voice = 1; voice < guide.count; ++voice)
                    {
                        const float position = guide.positions[static_cast<size_t>(voice)];
                        finalChorusMs[0] = juce::jmin(finalChorusMs[0], position);
                        finalChorusMs[1] = juce::jmax(finalChorusMs[1], position);
                    }
                }
            }
        }
        else chorus2Engine.observe({ effectInputL, effectInputR });
        // All four trims are wet-only and per-sample smoothed.
        const std::array<float, 4> engineLevels {
            effectLevelValues[0].getNextValue(),
            effectLevelValues[1].getNextValue(),
            effectLevelValues[2].getNextValue(),
            effectLevelValues[3].getNextValue() };
        // A single shared input history services the new delay-based engines.
        // Retain it when bypassed, but skip every inactive modulation engine.
        expansionBank.push({ effectInputL, effectInputR });
        vortex::expansion::Stereo expandedWet {};
        float expandedGain = 0.0f;
        std::array<vortex::expansion::Values,vortex::expansion::wetInsertEngines.size()> insertValues {};
        std::array<float,vortex::expansion::wetInsertEngines.size()> insertGains {};
        if (expansionActive)
            for (int e=0; e<vortex::expansion::engineCount; ++e)
            {
                auto& ext = expansionParameters[static_cast<size_t>(e)];
                if (ext.gain.getCurrentValue() <= 0.0f && ext.gain.getTargetValue() <= 0.0f)
                    continue;
                const float enabled = ext.gain.getNextValue();
                vortex::expansion::Values values {};
                for (size_t c=0; c<values.size(); ++c) values[c] = ext.smoothed[c].getNextValue();
                if (!anyEffectAudible || enabled <= 0.0f) continue;
                if (e == 3 && activeChannels == 1) continue; // Auto Pan is stereo-only.
                if (vortex::expansion::isWetInsert(e)) {
                    const auto i=static_cast<size_t>(vortex::expansion::wetInsertIndex(e));
                    insertValues[i]=values;
                    insertGains[i]=enabled;
                    continue;
                }
                const auto result = expansionBank.process(e, { effectInputL, effectInputR }, values, activeChannels == 1);
                const float level = values.back() * .01f;
                for (size_t c=0; c<expandedWet.size(); ++c) expandedWet[c] += result[c] * enabled * level;
                expandedGain += enabled;
            }
        expansionBank.advance();
        float wetL = 0.0f, wetR = 0.0f;
        // INPUT gate still affects the dry path only. When a wet insert is
        // active, its dry-source wet-bus fallback is an effect input.
        for (int channel = 0; channel < activeChannels; ++channel)
        {
            const size_t c = static_cast<size_t>(channel);
            const float input = channel == 0 ? effectInputL : effectInputR;
            const float enabledSum = effectGains[0] + effectGains[1]
                + effectGains[2] + effectGains[3];
            // Equal-weight parallel blend of only the enabled non-insert engines.
            // The dry term makes the transition continuous when the last LED
            // fades out, including the zero-engines-enabled case.
            const float manualWet = (
                effectGains[0] * engineLevels[0] * chorusSamples[c]
                + effectGains[1] * engineLevels[1] * phaserSamples[c]
                + effectGains[2] * engineLevels[2] * flangerSamples[c]
                + effectGains[3] * engineLevels[3] * doublerSamples[c]
                + juce::jmax(0.0f, 1.0f - enabledSum) * input)
                    / juce::jmax(1.0f, enabledSum);
            const float wet = expandedGain <= 0.0f ? manualWet :
                (effectGains[0] * engineLevels[0] * chorusSamples[c]
                 + effectGains[1] * engineLevels[1] * phaserSamples[c]
                 + effectGains[2] * engineLevels[2] * flangerSamples[c]
                 + effectGains[3] * engineLevels[3] * doublerSamples[c]
                 + expandedWet[c]
                 + juce::jmax(0.0f, 1.0f - enabledSum - expandedGain) * input)
                / juce::jmax(1.0f, enabledSum + expandedGain);
            if (channel == 0) wetL = wet;
            else wetR = wet;
        }
        // Amplitude and stereo movement must not be averaged with unaffected
        // parallel branches. Apply Tremolo, Auto Pan, Stutter and Pumper in that order.
        // The original master dry/wet mix and gate semantics remain intact.
        vortex::expansion::Stereo insertWet {wetL, activeChannels == 1 ? wetL : wetR};
        for (size_t i=0;i<insertGains.size();++i)
        {
            if (insertGains[i]<=0.0f)
            {
                // Track the actual input at Stutter's insert position, even while off.
                if (vortex::expansion::wetInsertEngines[i]==7) expansionBank.observeStutterInput(insertWet);
                continue;
            }
            const auto result=expansionBank.process(vortex::expansion::wetInsertEngines[i], insertWet, insertValues[i], activeChannels==1);
            insertWet=vortex::expansion::blendWetInsert(insertWet,result,insertGains[i],insertValues[i].back()*.01f);
        }
        expansionBank.advanceRhythmClock();
        wetL=insertWet[0];
        if(activeChannels==2) wetR=insertWet[1];
        if (++chorusWriteIndex == static_cast<int>(chorusDelay[0].size()))
            chorusWriteIndex = 0;
        if (++flangerWriteIndex == static_cast<int>(flangerDelay[0].size()))
            flangerWriteIndex = 0;
        if (++doublerWriteIndex == static_cast<int>(doublerDelay[0].size()))
            doublerWriteIndex = 0;
        const auto advancePhase = [this](double& phase, float frequency)
        {
            phase += static_cast<double>(frequency) / currentSampleRate;
            if (phase >= 1.0) phase -= std::floor(phase);
        };
        // Deliberately non-harmonic clock ratios create an evolving ensemble.
        constexpr std::array<float, 8> chorusSpeedRatios {
            0.86f, 1.09f, 0.93f, 1.19f, 0.78f, 1.27f, 1.03f, 1.39f };
        if (runChorus1)
            for (size_t v = 0; v < chorusVoicePhases.size(); ++v)
            {
                const double previous = chorusVoicePhases[v];
                advancePhase(chorusVoicePhases[v], chorusRate * chorusSpeedRatios[v]);
                if (chorusVoicePhases[v] < previous)
                {
                    chorusRandomCurrent[v] = chorusRandomNext[v];
                    chorusRandomNext[v] = chorusRandomFuture[v];
                    chorusRandomFuture[v] = nextChorusRandom(chorusRandomSeeds[v]);
                }
            }
        if (runPhaser)
        {
            const double previous = phaserPhase;
            advancePhase(phaserPhase, phaserRate);
            if (phaserPhase < previous)
            {
                phaserRandomCurrent = phaserRandomNext;
                phaserRandomNext = phaserRandomFuture;
                phaserRandomFuture = nextChorusRandom(phaserRandomSeed);
            }
        }
        if (runFlanger)
        {
            const double previous = flangerPhase;
            advancePhase(flangerPhase, flangerRate);
            if (flangerPhase < previous)
            {
                flangerRandomCurrent = flangerRandomNext;
                flangerRandomNext = flangerRandomFuture;
                flangerRandomFuture = nextChorusRandom(flangerRandomSeed);
            }
        }
        if (runDoubler)
            for (size_t v = 0; v < doublerVoicePitchPhases.size(); ++v)
            {
                advancePhase(doublerVoicePitchPhases[v], pitchHz * voicePitchSpeed[v]);
                advancePhase(doublerVoiceDriftPhases[v],
                    0.11f + 0.037f * static_cast<float>(v));
                advancePhase(doublerVoiceDetunePhases[v],
                    1.0f / voiceDetuneCycleSeconds[v]);
            }
        wetL *= gateGains[1];
        wetR *= gateGains[1];
        const float mix = mixValue.getNextValue();
        const float gain = outputGainValue.getNextValue();
        float processedL = gain * (dryL * (1.0f - mix) + wetL * mix);
        float processedR = gain * (dryR * (1.0f - mix) + wetR * mix);
        processedL *= gateGains[2];
        processedR *= gateGains[2];
        left[sample] = sanitiseSample(
            processedL + (dryL - processedL) * bypass, 64.0f);
        if (right != nullptr)
            right[sample] = sanitiseSample(
                processedR + (dryR - processedR) * bypass, 64.0f);
    }
    // Publish one coherent display snapshot after the final audio sample.
    std::uint32_t displaySnapshot = static_cast<std::uint32_t>(gateActiveStep + 1) << 18;
    for (int bank = 0; bank < bankCount; ++bank)
        displaySnapshot |= static_cast<std::uint32_t>(displaySteps[static_cast<size_t>(bank)] + 1) << (6 * bank);
    sequencerDisplaySteps.store(displaySnapshot, std::memory_order_relaxed);
    for (int e=0; e<vortex::expansion::engineCount; ++e)
    {
        const auto i=static_cast<size_t>(e);
        const auto& g=expansionBank.guide(e);
        auto& dst=expansionGuideDisplay[i];
        const bool active=expansionParameters[i].gain.getCurrentValue() > 0.0f && bypassValue.getCurrentValue() < 1.0f;
        for (size_t v=0; v<g.position.size(); ++v) dst.position[v].store(g.position[v], std::memory_order_relaxed);
        dst.low.store(g.low, std::memory_order_relaxed);
        dst.high.store(g.high, std::memory_order_relaxed);
        dst.count.store(active ? g.count : 0, std::memory_order_relaxed);
    }
    // The guide used only the last processed Phaser values in the original
    // code. Preserve the exact formula, but avoid two exp2() calls per sample.
    if (phaserGuideWasActive)
    {
        finalPhaserMinimum = juce::jmax(25.0f,
            lastPhaserCenterForGuide * std::exp2(-lastPhaserDepthForGuide * 3.0f));
        finalPhaserMaximum = juce::jmin(
            juce::jmin(12000.0f, static_cast<float>(currentSampleRate * 0.40)),
            lastPhaserCenterForGuide * std::exp2(lastPhaserDepthForGuide * 3.0f));
    }
    // One atomic update per block; the GUI never reads DSP filter state.
    phaserDisplayHz[0].store(finalPhaserHz[0], std::memory_order_relaxed);
    phaserDisplayHz[1].store(
        activeChannels > 1 ? finalPhaserHz[1] : finalPhaserHz[0],
        std::memory_order_relaxed);
    phaserDisplayMinimumHz.store(finalPhaserMinimum, std::memory_order_relaxed);
    phaserDisplayMaximumHz.store(finalPhaserMaximum, std::memory_order_relaxed);
    // Publish each Chorus voice's actual stereo-centre delay position for
    // the GUI (one dot per active voice, with no extra audio processing).
    for (size_t voice = 0; voice < finalChorusVoiceMs.size(); ++voice)
        chorusVoiceDisplayMs[voice].store(finalChorusVoiceMs[voice],
                                         std::memory_order_relaxed);
    chorusVoiceDisplayCount.store(finalChorusVoiceCount,
                                  std::memory_order_relaxed);
    for (size_t marker = 0; marker < finalChorusMs.size(); ++marker)
        chorusDisplayMs[marker].store(finalChorusMs[marker],
                                     std::memory_order_relaxed);
    for (size_t channel = 0; channel < channelCount; ++channel)
        flangerDisplayMs[channel].store(
            finalFlangerMs[activeChannels > static_cast<int>(channel) ? channel : 0],
            std::memory_order_relaxed);
    chorusDisplayMinimumMs.store(finalChorusMinimumMs, std::memory_order_relaxed);
    chorusDisplayMaximumMs.store(finalChorusMaximumMs, std::memory_order_relaxed);
    flangerDisplayMinimumMs.store(finalFlangerMinimumMs, std::memory_order_relaxed);
    flangerDisplayMaximumMs.store(finalFlangerMaximumMs, std::memory_order_relaxed);
    for (size_t voice = 0; voice < finalDoublerMs.size(); ++voice)
        doublerDisplayMs[voice].store(finalDoublerMs[voice], std::memory_order_relaxed);
    doublerDisplayMinimumMs.store(finalDoublerMinimumMs, std::memory_order_relaxed);
    doublerDisplayMaximumMs.store(finalDoublerMaximumMs, std::memory_order_relaxed);
}

void VortexAudioProcessor::getStateInformation(juce::MemoryBlock& destination)
{
    const juce::ScopedLock lock(midiStateLock);
    auto state = parameters.copyState();
    state.setProperty("schemaVersion", stateSchemaVersion, nullptr);
    state.setProperty("fxLevelPins", static_cast<int>(getLevelPins()), nullptr);
    state.setProperty("instanceGuiZoom", getInstanceZoom(), nullptr);
    state.setProperty("instanceFxPage", getInstanceEffectPage(), nullptr);
    if (const int lowerPanel = getEditorLowerPanelState(); lowerPanel >= 0)
        state.setProperty("editorLowerPanelState", lowerPanel, nullptr);
    writeMidiMappingsToState(state);
    if (const auto xml = state.createXml())
        copyXmlToBinary(*xml, destination);
}

void VortexAudioProcessor::setStateInformation(const void* data, int size)
{
    const auto xml = getXmlFromBinary(data, size);
    if (xml == nullptr || ! xml->hasTagName("VortexParameters"))
        return;
    auto state = juce::ValueTree::fromXml(*xml);
    // Read optional host-only metadata before the shared compatibility
    // routine rebuilds the parameter tree. Missing/invalid metadata must
    // not reset a running instance, and a new instance starts on page 1.
    double savedPage = -1.0;
    const bool hasPage = dca::presetState::number(state.getProperty("instanceFxPage"), savedPage)
        && savedPage >= 0.0 && savedPage < effectPageCount && std::floor(savedPage) == savedPage;
    // Read optional UI metadata before completing the parameter schema.
    double lowerPanel = -1.0;
    const bool validLowerPanel = state.hasProperty("editorLowerPanelState")
        && dca::presetState::number(state.getProperty("editorLowerPanelState"), lowerPanel)
        && lowerPanel >= 0.0 && lowerPanel < 4 * vortex::sequencer::bankCount
        && std::floor(lowerPanel) == lowerPanel;
    state.removeProperty("editorLowerPanelState", nullptr);
    if (completeCompatibleState(state, true).failed())
        return;
    if (!validateSequencerTargetState(state)) return;
    const juce::ScopedLock lock(midiStateLock);
    restoreMidiMappingsFromState(state);
    const int zoom = static_cast<int>(state.getProperty("instanceGuiZoom", -1));
    if (zoom >= 75 && zoom <= 300) setInstanceZoom(zoom);
    state.removeProperty("instanceGuiZoom", nullptr);
    if (hasPage)
        setInstanceEffectPage(static_cast<int>(savedPage), false);
    setLevelPins(static_cast<vortex::levelPins::Packed>(static_cast<int>(state.getProperty("fxLevelPins", 0))));
    if (validLowerPanel) setEditorLowerPanelState(static_cast<int>(lowerPanel));
    setSavedParameterState(state);
    parameters.replaceState(state);
    for (int bank = 0; bank < vortex::sequencer::bankCount; ++bank)
    {
        selectedWaveforms[static_cast<size_t>(bank)] = juce::jlimit(-1, 13, static_cast<int>(state.getProperty("waveform" + juce::String(bank + 1), 4)));
        selectedUserSequences[static_cast<size_t>(bank)] = juce::File();
    }
    pendingProcessingReset.store(true, std::memory_order_release);
}

juce::AudioProcessorEditor* VortexAudioProcessor::createEditor()
{
    return new VortexAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new VortexAudioProcessor();
}
