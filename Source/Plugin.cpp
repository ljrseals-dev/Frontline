#include <juce_audio_utils/juce_audio_utils.h>
#include "dsp/Chain.h"

namespace {
struct Spec { const char* id; const char* name; float min, max, def; const char* unit; };
const Spec kSpecs[] = {
    { "input", "Input", -24, 24, 0, " dB" },        { "clean", "Clean", 0, 10, 4, "" },
    { "bite", "Bite", 0, 10, 5.5f, "" },            { "squeeze", "Squeeze", 0, 10, 6, "" },
    { "grit", "Grit", 0, 10, 3.5f, "" },            { "slapMs", "Slap Time", 60, 180, 105, " ms" },
    { "slapLevel", "Slap Level", 0, 100, 22, " %" },{ "plateSec", "Plate Decay", 0.5f, 3, 1.3f, " s" },
    { "plateLevel", "Plate Level", 0, 100, 18, " %" }, { "output", "Output", -24, 24, 0, " dB" },
};

juce::AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout layout;
    for (const auto& s : kSpecs)
        layout.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { s.id, 1 }, s.name, juce::NormalisableRange<float> (s.min, s.max, 0.1f), s.def,
            juce::AudioParameterFloatAttributes().withLabel (s.unit)));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "bypass", 1 }, "Bypass", false));
    return layout;
}
} // namespace

class FrontlineProcessor : public juce::AudioProcessor
{
public:
    FrontlineProcessor()
        : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                           .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
          state (*this, nullptr, "FRONTLINE", makeLayout()) {}

    void prepareToPlay (double sampleRate, int) override { chain.setParams (read()); chain.prepare (sampleRate); }
    void releaseResources() override {}

    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        const auto out = l.getMainOutputChannelSet();
        return out == l.getMainInputChannelSet()
            && (out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo());
    }

    using AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        juce::ScopedNoDenormals noDenormals;
        if (buffer.getNumChannels() == 0) return;
        chain.setParams (read());
        auto* l = buffer.getWritePointer (0);
        auto* r = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : l;
        chain.process (l, r, buffer.getNumSamples());
    }

    juce::AudioProcessorParameter* getBypassParameter() const override { return state.getParameter ("bypass"); }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Frontline"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3.5; }

    int getNumPrograms() override { return (int) fl::kPresets.size(); }
    int getCurrentProgram() override { return program; }
    const juce::String getProgramName (int i) override { return fl::kPresets[(size_t) i].name; }
    void changeProgramName (int, const juce::String&) override {}
    void setCurrentProgram (int i) override
    {
        if (i < 0 || i >= getNumPrograms()) return;
        program = i;
        const auto& p = fl::kPresets[(size_t) i];
        set ("clean", p.clean); set ("bite", p.bite); set ("squeeze", p.squeeze); set ("grit", p.grit);
        set ("slapMs", p.slapMs); set ("slapLevel", p.slapLevel * 100);
        set ("plateSec", p.plateSec); set ("plateLevel", p.plateLevel * 100);
    }

    void getStateInformation (juce::MemoryBlock& data) override
    {
        auto tree = state.copyState();
        tree.setProperty ("program", program, nullptr);
        if (auto xml = tree.createXml()) copyXmlToBinary (*xml, data);
    }
    void setStateInformation (const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary (data, size))
            if (xml->hasTagName (state.state.getType()))
            {
                state.replaceState (juce::ValueTree::fromXml (*xml));
                program = state.state.getProperty ("program", 0);
            }
    }

    juce::AudioProcessorValueTreeState state;

private:
    float value (const char* id) const { return state.getRawParameterValue (id)->load(); }
    void set (const char* id, float v)
    {
        auto* p = state.getParameter (id);
        p->setValueNotifyingHost (p->convertTo0to1 (v));
    }
    fl::Params read() const
    {
        return { value ("input"), value ("clean"), value ("bite"), value ("squeeze"), value ("grit"),
                 value ("slapMs"), value ("slapLevel") / 100, value ("plateSec"), value ("plateLevel") / 100,
                 value ("output"), value ("bypass") > 0.5f };
    }
    fl::Chain chain;
    int program = 0;
};

class FrontlineEditor : public juce::AudioProcessorEditor
{
public:
    explicit FrontlineEditor (FrontlineProcessor& p) : AudioProcessorEditor (p), proc (p)
    {
        look.setColour (juce::Slider::rotarySliderFillColourId, accent);
        look.setColour (juce::Slider::rotarySliderOutlineColourId, juce::Colour (0xff45464a));
        look.setColour (juce::Slider::thumbColourId, accent);
        look.setColour (juce::Slider::trackColourId, accent);
        look.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff222326));
        setLookAndFeel (&look);

        for (int i = 0; i < 10; ++i)
        {
            const bool big = i >= 1 && i <= 4;
            auto& s = sliders[(size_t) i];
            s.setSliderStyle (big ? juce::Slider::RotaryHorizontalVerticalDrag : juce::Slider::LinearHorizontal);
            s.setTextBoxStyle (big ? juce::Slider::TextBoxBelow : juce::Slider::TextBoxRight, false, 70, 22);
            s.setTitle (kSpecs[i].name);
            addAndMakeVisible (s);
            auto& l = labels[(size_t) i];
            l.setText (kSpecs[i].name, juce::dontSendNotification);
            l.setJustificationType (big ? juce::Justification::centred : juce::Justification::centredLeft);
            addAndMakeVisible (l);
            attachments[(size_t) i] = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.state, kSpecs[i].id, s);
            s.setTextValueSuffix (kSpecs[i].unit);
        }
        for (int i = 0; i < 4; ++i)
        {
            auto& b = presets[(size_t) i];
            b.setButtonText (fl::kPresets[(size_t) i].name);
            b.onClick = [this, i] { proc.setCurrentProgram (i); };
            addAndMakeVisible (b);
        }
        addAndMakeVisible (bypass);
        bypassAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.state, "bypass", bypass);
        setSize (960, 560);
    }
    ~FrontlineEditor() override { setLookAndFeel (nullptr); }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (juce::Colour (0xff17181a));
        g.setColour (juce::Colour (0xfff2efe8));
        g.setFont (juce::Font (juce::FontOptions (36.0f, juce::Font::bold)));
        g.drawText ("FRONTLINE", 24, 20, 300, 44, juce::Justification::centredLeft);
        g.setColour (juce::Colour (0xff222326));
        for (int i = 0; i < 4; ++i) g.fillRoundedRectangle ((float) (24 + i * 231), 84.0f, 219.0f, 250.0f, 6.0f);
        for (int i = 0; i < 2; ++i) g.fillRoundedRectangle ((float) (24 + i * 462), 346.0f, 450.0f, 120.0f, 6.0f);
    }

    void resized() override
    {
        for (int i = 0; i < 4; ++i) presets[(size_t) i].setBounds (432 + i * 128, 20, 120, 44);
        for (int i = 0; i < 4; ++i)
        {
            const int x = 24 + i * 231;
            labels[(size_t) i + 1].setBounds (x, 96, 219, 24);
            sliders[(size_t) i + 1].setBounds (x + 24, 126, 171, 196);
        }
        auto row = [this] (int index, int x, int y, int w)
        {
            labels[(size_t) index].setBounds (x, y, 90, 36);
            sliders[(size_t) index].setBounds (x + 90, y, w - 90, 36);
        };
        row (5, 40, 362, 418); row (6, 40, 412, 418);
        row (7, 502, 362, 418); row (8, 502, 412, 418);
        row (0, 24, 490, 390); row (9, 430, 490, 390);
        bypass.setBounds (840, 490, 100, 36);
    }

private:
    FrontlineProcessor& proc;
    const juce::Colour accent { 0xffff6a2b };
    juce::LookAndFeel_V4 look;
    std::array<juce::Slider, 10> sliders;
    std::array<juce::Label, 10> labels;
    std::array<juce::TextButton, 4> presets;
    juce::ToggleButton bypass { "Bypass" };
    std::array<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>, 10> attachments;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> bypassAttachment;
};

juce::AudioProcessorEditor* FrontlineProcessor::createEditor() { return new FrontlineEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new FrontlineProcessor(); }
