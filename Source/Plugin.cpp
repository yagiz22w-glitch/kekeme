#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;
using APVTS = AudioProcessorValueTreeState;

static APVTS::ParameterLayout layout()
{
    APVTS::ParameterLayout l;
    l.add(std::make_unique<AudioParameterBool>(ParameterID{"on",1}, "Stutter", false),
          std::make_unique<AudioParameterChoice>(ParameterID{"rate",1}, "Hiz",
              StringArray{"1/2","1/4","1/8","1/16","1/32"}, 2),
          std::make_unique<AudioParameterInt>(ParameterID{"reps",1}, "Tekrar", 1, 16, 4),
          std::make_unique<AudioParameterFloat>(ParameterID{"level",1}, "Seviye", 0.5f, 1.0f, 1.0f),
          std::make_unique<AudioParameterFloat>(ParameterID{"pong",1}, "Ping Pong", 0.0f, 1.0f, 0.0f),
          std::make_unique<AudioParameterFloat>(ParameterID{"mix",1}, "Dry/Wet", 0.0f, 1.0f, 1.0f));
    return l;
}

struct Editor : AudioProcessorEditor
{
    ToggleButton on {"STUTTER"};
    ComboBox rate;
    Slider knobs[4];
    Label names[4];
    std::unique_ptr<APVTS::ButtonAttachment> onA;
    std::unique_ptr<APVTS::ComboBoxAttachment> rateA;
    std::unique_ptr<APVTS::SliderAttachment> knobA[4];

    Editor(AudioProcessor& p, APVTS& s) : AudioProcessorEditor(p)
    {
        const char* ids[] {"reps","level","pong","mix"};
        const char* text[] {"Tekrar","Seviye","Ping Pong","Dry/Wet"};
        addAndMakeVisible(on);
        onA = std::make_unique<APVTS::ButtonAttachment>(s, "on", on);
        rate.addItemList({"1/2","1/4","1/8","1/16","1/32"}, 1);
        addAndMakeVisible(rate);
        rateA = std::make_unique<APVTS::ComboBoxAttachment>(s, "rate", rate);
        for (int i = 0; i < 4; ++i)
        {
            knobs[i].setSliderStyle(Slider::RotaryHorizontalVerticalDrag);
            knobs[i].setTextBoxStyle(Slider::TextBoxBelow, false, 70, 18);
            knobs[i].setColour(Slider::rotarySliderFillColourId, Colour(0xffff8a3d));
            addAndMakeVisible(knobs[i]);
            knobA[i] = std::make_unique<APVTS::SliderAttachment>(s, ids[i], knobs[i]);
            knobs[i].setNumDecimalPlacesToDisplay(i == 0 ? 0 : 2);
            names[i].setText(text[i], dontSendNotification);
            names[i].setJustificationType(Justification::centred);
            addAndMakeVisible(names[i]);
        }
        setSize(440, 220);
    }
    void paint(Graphics& g) override
    {
        g.fillAll(Colour(0xff17181c));
        g.setColour(Colour(0xffff8a3d));
        g.setFont(26.0f);
        g.drawText("KEKEME", 20, 12, 160, 30, Justification::left);
    }
    void resized() override
    {
        on.setBounds(210, 14, 100, 28);
        rate.setBounds(320, 14, 100, 28);
        for (int i = 0; i < 4; ++i)
        {
            knobs[i].setBounds(20 + i * 100, 70, 100, 100);
            names[i].setBounds(20 + i * 100, 175, 100, 20);
        }
    }
};

struct Kekeme : AudioProcessor
{
    APVTS state {*this, nullptr, "STATE", layout()};
    AudioBuffer<float> slice;
    double sr = 44100.0;
    int64 pos = 0;
    int len = 1;
    bool wasOn = false;

    Kekeme() : AudioProcessor(BusesProperties()
        .withInput("In", AudioChannelSet::stereo())
        .withOutput("Out", AudioChannelSet::stereo())) {}

    float get(const char* id) const { return state.getRawParameterValue(id)->load(); }

    bool isBusesLayoutSupported(const BusesLayout& b) const override
    {
        auto out = b.getMainOutputChannelSet();
        return out == b.getMainInputChannelSet()
            && (out == AudioChannelSet::mono() || out == AudioChannelSet::stereo());
    }
    void prepareToPlay(double rate, int) override
    {
        sr = rate;
        slice.setSize(2, (int)(sr * 4.0) + 1);
        slice.clear();
        wasOn = false;
    }
    void releaseResources() override {}

    void processBlock(AudioBuffer<float>& buf, MidiBuffer&) override
    {
        ScopedNoDenormals noDenormals;
        const bool on = get("on") > 0.5f;
        if (on && ! wasOn)
        {
            double bpm = 120.0;
            if (auto* head = getPlayHead())
                if (auto info = head->getPosition())
                    bpm = info->getBpm().orFallback(120.0);
            const double frac = 0.5 / (1 << (int) get("rate"));
            len = jlimit(1, slice.getNumSamples(), (int)(sr * 240.0 / bpm * frac));
            pos = 0;
        }
        wasOn = on;
        if (! on) return;

        const int reps = (int) get("reps");
        const float level = get("level"), pong = get("pong"), mix = get("mix");
        const int chans = jmin(2, buf.getNumChannels());
        const int fade = jmax(1, jmin(len / 4, (int)(sr * 0.003)));

        for (int n = 0; n < buf.getNumSamples(); ++n, ++pos)
        {
            const int64 idx = pos / len;
            const int i = (int)(pos % len);
            if (idx > reps) continue;
            const float edge = jmin(1.0f, (float) i / fade, (float)(len - i) / fade);
            for (int c = 0; c < chans; ++c)
            {
                float* d = buf.getWritePointer(c);
                if (idx == 0) { slice.setSample(c, i, d[n]); continue; }
                float gain = std::pow(level, (float)(idx - 1)) * edge;
                if (chans == 2 && c == (int)(idx % 2)) gain *= 1.0f - pong;
                d[n] = d[n] * (1.0f - mix) + slice.getSample(c, i) * gain * mix;
            }
        }
    }

    AudioProcessorEditor* createEditor() override { return new Editor(*this, state); }
    bool hasEditor() const override { return true; }
    const String getName() const override { return "Kekeme"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    void getStateInformation(MemoryBlock& m) override
    {
        if (auto xml = state.copyState().createXml()) copyXmlToBinary(*xml, m);
    }
    void setStateInformation(const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary(data, size)) state.replaceState(ValueTree::fromXml(*xml));
    }
};

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Kekeme(); }
