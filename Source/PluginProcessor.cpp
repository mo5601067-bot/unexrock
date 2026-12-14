#include "PluginProcessor.h"
#include "PluginEditor.h"

using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;

Layout UnexrockProcessor::createLayout()
{
    using P  = juce::AudioParameterFloat;
    using NR = juce::NormalisableRange<float>;
    using ID = juce::ParameterID;

    Layout l;
    l.add (std::make_unique<P> (ID { "nuclear", 1 },   "Nuclear",     NR (0.0f, 1.0f, 0.001f), 0.0f));
    l.add (std::make_unique<P> (ID { "tune", 1 },      "Tune",        NR (-12.0f, 12.0f, 0.01f), 0.0f));
    l.add (std::make_unique<P> (ID { "decay", 1 },     "Decay",       NR (0.15f, 5.0f, 0.001f, 0.45f), 1.6f));
    l.add (std::make_unique<P> (ID { "glide", 1 },     "Glide",       NR (0.0f, 400.0f, 0.1f, 0.5f), 0.0f));
    l.add (std::make_unique<P> (ID { "punch", 1 },     "Punch",       NR (0.0f, 24.0f, 0.01f), 4.0f));
    l.add (std::make_unique<P> (ID { "punchTime", 1 }, "Punch Time",  NR (5.0f, 250.0f, 0.1f, 0.5f), 35.0f));
    l.add (std::make_unique<P> (ID { "tone", 1 },      "Tone",        NR (200.0f, 16000.0f, 1.0f, 0.3f), 8000.0f));
    l.add (std::make_unique<P> (ID { "sub", 1 },       "Sub",         NR (0.0f, 1.0f, 0.001f), 0.2f));
    l.add (std::make_unique<P> (ID { "level", 1 },     "Level",       NR (-24.0f, 6.0f, 0.1f), 0.0f));
    return l;
}

UnexrockProcessor::UnexrockProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pNuclear   = apvts.getRawParameterValue ("nuclear");
    pTune      = apvts.getRawParameterValue ("tune");
    pDecay     = apvts.getRawParameterValue ("decay");
    pGlide     = apvts.getRawParameterValue ("glide");
    pPunch     = apvts.getRawParameterValue ("punch");
    pPunchTime = apvts.getRawParameterValue ("punchTime");
    pTone      = apvts.getRawParameterValue ("tone");
    pSub       = apvts.getRawParameterValue ("sub");
    pLevel     = apvts.getRawParameterValue ("level");

    dryBuf.resize (kMaxChunk);
    wetBuf.resize (kMaxChunk);
    nucBuf.resize (kMaxChunk);
}

bool UnexrockProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::stereo() || out == juce::AudioChannelSet::mono();
}

void UnexrockProcessor::prepareToPlay (double sampleRate, int)
{
    voice.setSampleRate (sampleRate);
    post.prepare (sampleRate);
    oversampler.initProcessing ((size_t) kMaxChunk);
    oversampler.reset();
    setLatencySamples ((int) std::lround (oversampler.getLatencyInSamples()));
    nuclearSmooth.reset (sampleRate, 0.02);
    nuclearSmooth.setCurrentAndSetTarget (pNuclear->load());
}

void UnexrockProcessor::readParams()
{
    params.nuclear   = pNuclear->load();
    params.tune      = pTune->load();
    params.decay     = pDecay->load();
    params.glide     = pGlide->load();
    params.punch     = pPunch->load();
    params.punchTime = pPunchTime->load();
    params.tone      = pTone->load();
    params.sub       = pSub->load();
    params.levelDb   = pLevel->load();
    nuclearSmooth.setTargetValue (params.nuclear);
}

void UnexrockProcessor::renderChunk (juce::AudioBuffer<float>& buffer, int start, int end)
{
    float* out = buffer.getWritePointer (0);

    while (start < end)
    {
        const int len = std::min (kMaxChunk, end - start);

        // 1) voice at the host sample rate
        for (int i = 0; i < len; ++i)
        {
            nucBuf[(size_t) i] = nuclearSmooth.getNextValue();
            dryBuf[(size_t) i] = voice.tick (params);
        }
        std::copy (dryBuf.begin(), dryBuf.begin() + len, wetBuf.begin());

        // 2) nuclear waveshaper at 4x oversampling (kills aliasing from the heavy distortion)
        float* chans[1] = { wetBuf.data() };
        juce::dsp::AudioBlock<float> block (chans, 1, (size_t) len);
        auto up = oversampler.processSamplesUp (block);
        float* u = up.getChannelPointer (0);
        const int upLen = (int) up.getNumSamples();
        for (int j = 0; j < upLen; ++j)
            u[j] = unex::nuclearShaper (u[j], nucBuf[(size_t) (j / kOversample)]);
        oversampler.processSamplesDown (block);

        // 3) DC block / crush / tone / sub / level
        for (int i = 0; i < len; ++i)
            out[start + i] = post.process (wetBuf[(size_t) i], dryBuf[(size_t) i], params, nucBuf[(size_t) i]);

        start += len;
    }
}

void UnexrockProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();
    readParams();

    int pos = 0;
    for (const auto meta : midi)
    {
        const int evPos = juce::jlimit (pos, numSamples, meta.samplePosition);
        renderChunk (buffer, pos, evPos);
        pos = evPos;

        const auto m = meta.getMessage();
        if (m.isNoteOn())                              voice.noteOn (m.getNoteNumber(), m.getFloatVelocity(), params);
        else if (m.isNoteOff())                        voice.noteOff (m.getNoteNumber());
        else if (m.isAllNotesOff() || m.isAllSoundOff()) voice.allOff();
    }
    renderChunk (buffer, pos, numSamples);

    for (int ch = 1; ch < buffer.getNumChannels(); ++ch)
        buffer.copyFrom (ch, 0, buffer, 0, 0, numSamples);
}

void UnexrockProcessor::setCurrentProgram (int index)
{
    const auto& presets = unex::getPresets();
    if (index < 0 || index >= (int) presets.size()) return;
    currentProgram = index;
    const auto& p = presets[(size_t) index].p;

    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id))
            prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };
    set ("nuclear", p.nuclear);  set ("tune", p.tune);   set ("decay", p.decay);
    set ("glide", p.glide);      set ("punch", p.punch); set ("punchTime", p.punchTime);
    set ("tone", p.tone);        set ("sub", p.sub);     set ("level", p.levelDb);
}

const juce::String UnexrockProcessor::getProgramName (int index)
{
    const auto& presets = unex::getPresets();
    return (index >= 0 && index < (int) presets.size()) ? juce::String (presets[(size_t) index].name) : juce::String();
}

void UnexrockProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("program", currentProgram, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, destData);
}

void UnexrockProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            currentProgram = (int) tree.getProperty ("program", 0);
            apvts.replaceState (tree);
        }
}

juce::AudioProcessorEditor* UnexrockProcessor::createEditor() { return new UnexrockEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new UnexrockProcessor(); }
