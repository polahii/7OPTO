#include "Plugin.h"
#include "Editor.h"

namespace
{
    struct Preset { const char* name; float input, output, attack, release, threshold; int ratio; };
    const Preset presets[] = {
        { "Default",       -18, -18,  1.0f, 1.0f, -20, 1 },
        { "Vokal",         -14, -15,  3.0f, 0.3f, -24, 1 },
        { "Snare Punch",   -14, -17, 10.0f, 0.1f, -22, 2 },
        { "Bass Rata",     -15, -16,  3.0f, 0.5f, -26, 2 },
        { "All Buttons",   -10, -22,  0.3f, 0.1f, -24, 4 },
    };
}

SevenOptoProcessor::SevenOptoProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "7OPTO", layout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout SevenOptoProcessor::layout()
{
    using F = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using B = juce::AudioParameterBool;
    using N = juce::NormalisableRange<float>;

    // Posisi 0..6 pada skala attack dan release tersebar merata di sekeliling knob.
    auto stepped = [] (std::array<float, 7> v)
    {
        return N (v[0], v[6],
            [v] (float, float, float t)
            {
                const float p = juce::jlimit (0.0f, 1.0f, t) * 6.0f;
                const int i = juce::jmin (5, (int) p);
                return v[(size_t) i] * std::pow (v[(size_t) i + 1] / v[(size_t) i], p - (float) i);
            },
            [v] (float, float, float x)
            {
                int i = 0;
                while (i < 5 && x > v[(size_t) i + 1]) ++i;
                const float f = std::log (x / v[(size_t) i]) / std::log (v[(size_t) i + 1] / v[(size_t) i]);
                return juce::jlimit (0.0f, 1.0f, ((float) i + f) / 6.0f);
            });
    };

    return {
        std::make_unique<F> (juce::ParameterID { "input", 1 },     "Input",     N (-36.0f, 0.0f, 0.1f), -18.0f),
        std::make_unique<F> (juce::ParameterID { "output", 1 },    "Output",    N (-36.0f, 0.0f, 0.1f), -18.0f),
        std::make_unique<F> (juce::ParameterID { "attack", 1 },    "Attack ms", stepped ({ 0.03f, 0.1f, 0.3f, 1.0f, 3.0f, 10.0f, 30.0f }), 1.0f),
        std::make_unique<F> (juce::ParameterID { "release", 1 },   "Release s", stepped ({ 0.1f, 0.3f, 0.5f, 1.0f, 3.0f, 10.0f, 20.0f }), 1.0f),
        std::make_unique<C> (juce::ParameterID { "ratio", 1 },     "Ratio",     juce::StringArray { "2:1", "4:1", "8:1", "12:1", "ALL" }, 1),
        std::make_unique<F> (juce::ParameterID { "threshold", 1 }, "Threshold", N (-40.0f, 0.0f, 0.1f), -20.0f),
        std::make_unique<F> (juce::ParameterID { "mix", 1 },       "Mix",       N (0.0f, 100.0f, 1.0f), 100.0f),
        std::make_unique<B> (juce::ParameterID { "schp", 1 },      "Sidechain HPF", false),
        std::make_unique<C> (juce::ParameterID { "meter", 1 },     "Meter",     juce::StringArray { "IN", "OUT", "GR" }, 1),
        std::make_unique<B> (juce::ParameterID { "power", 1 },     "Power", true)
    };
}

void SevenOptoProcessor::prepareToPlay (double sampleRate, int blockSize)
{
    maxBlock = juce::jmax (1, blockSize);
    oversampling.reset();
    oversampling.initProcessing ((size_t) maxBlock);
    work.setSize (2, maxBlock);
    dsp.prepare (sampleRate * 2.0);
    setLatencySamples (juce::roundToInt (oversampling.getLatencyInSamples()));
    vuPower = 0.0f;
}

bool SevenOptoProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    return out == l.getMainInputChannelSet()
        && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
}

void SevenOptoProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int total = buffer.getNumSamples(), channels = juce::jmin (2, buffer.getNumChannels());
    if (channels == 0) return;

    sevenfet::Settings s;
    s.input = value ("input");           s.output = value ("output");
    s.attackMs = value ("attack");       s.releaseSec = value ("release");
    s.ratio = (int) value ("ratio");     s.threshold = value ("threshold");
    s.mix = value ("mix") * 0.01f;       s.sidechainHp = value ("schp") > 0.5f;
    s.power = value ("power") > 0.5f;
    dsp.update (s);

    const int meter = (int) value ("meter");
    const float vuCoef = std::exp (-1.0f / (0.065f * (float) getSampleRate()));

    for (int start = 0; start < total; start += maxBlock)
    {
        const int n = juce::jmin (maxBlock, total - start);
        for (int ch = 0; ch < 2; ++ch)
            work.copyFrom (ch, 0, buffer, juce::jmin (ch, channels - 1), start, n);

        auto level = [&] (float gain)
        {
            for (int i = 0; i < n; ++i)
            {
                const float v = work.getSample (0, i) * gain;
                vuPower = v * v + vuCoef * (vuPower - v * v);
            }
        };
        if (meter == 0) level ((float) dsp.inputGain());

        juce::dsp::AudioBlock<float> block (work.getArrayOfWritePointers(), 2, (size_t) n);
        auto up = oversampling.processSamplesUp (block);
        auto* l = up.getChannelPointer (0);
        auto* r = up.getChannelPointer (1);
        for (size_t i = 0; i < up.getNumSamples(); ++i) dsp.process (l[i], r[i]);
        oversampling.processSamplesDown (block);

        for (int ch = 0; ch < channels; ++ch)
            buffer.copyFrom (ch, start, work, ch, 0, n);
        if (meter != 0) level (1.0f);
    }

    vuDb = meter == 2 ? -dsp.gainReductionDb()
                      : 10.0f * std::log10 (vuPower * 2.0f + 1.0e-12f) + 18.0f;   // 0 VU = -18 dBFS
}

void SevenOptoProcessor::set (const char* id, float v)
{
    auto* p = apvts.getParameter (id);
    p->setValueNotifyingHost (p->convertTo0to1 (v));
}

int SevenOptoProcessor::getNumPrograms() { return (int) std::size (presets); }
const juce::String SevenOptoProcessor::getProgramName (int i)
{
    return juce::isPositiveAndBelow (i, getNumPrograms()) ? presets[i].name : "";
}

void SevenOptoProcessor::setCurrentProgram (int i)
{
    if (i != program) applyPreset (i);      // jangan timpa state yang baru dimuat host
}

void SevenOptoProcessor::applyPreset (int i)
{
    if (! juce::isPositiveAndBelow (i, getNumPrograms())) return;
    const auto& p = presets[i];
    program = i;
    set ("input", p.input);      set ("output", p.output);
    set ("attack", p.attack);    set ("release", p.release);
    set ("threshold", p.threshold);
    set ("ratio", (float) p.ratio);
    set ("mix", 100.0f);         set ("power", 1.0f);
}

void SevenOptoProcessor::getStateInformation (juce::MemoryBlock& data)
{
    auto state = apvts.copyState();
    state.setProperty ("program", program, nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, data);
}

void SevenOptoProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            program = state.getProperty ("program", 0);
            apvts.replaceState (state);
        }
}

juce::AudioProcessorEditor* SevenOptoProcessor::createEditor() { return new SevenOptoEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()        { return new SevenOptoProcessor(); }
