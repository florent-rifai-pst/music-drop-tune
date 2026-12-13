#include "PluginEditor.h"

static juce::String noteName (int midiClass)
{
    static const char* n[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    return n[((midiClass % 12) + 12) % 12];
}

DropTuneEditor::DropTuneEditor (DropTuneProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    setSize (460, 424);

    auto knob = [this] (juce::Slider& s, juce::Label& l, const juce::String& text, juce::Slider::SliderStyle st, int tb)
    {
        s.setSliderStyle (st);
        s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, tb, 20);
        s.setColour (juce::Slider::rotarySliderFillColourId, juce::Colour (0xffe8a33d));
        s.setColour (juce::Slider::thumbColourId, juce::Colour (0xffe8a33d));
        addAndMakeVisible (s);
        l.setText (text, juce::dontSendNotification); l.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (l);
    };
    knob (semi, semiL, "Tonalite (demi-tons)", juce::Slider::RotaryHorizontalVerticalDrag, 70);
    knob (fine, fineL, "Fin (cents)", juce::Slider::RotaryHorizontalVerticalDrag, 60);
    knob (mix,  mixL,  "Mix", juce::Slider::RotaryHorizontalVerticalDrag, 60);
    semi.setTextValueSuffix (" st"); fine.setTextValueSuffix (" ct"); mix.setTextValueSuffix (" %");
    mix.textFromValueFunction = [] (double v) { return juce::String (juce::roundToInt (v * 100.0)); };
    mix.valueFromTextFunction = [] (const juce::String& t) { return t.getDoubleValue() / 100.0; };

    grain.addItemList ({ "Court (25 ms)", "Moyen (40 ms)", "Long (60 ms)" }, 1);
    addAndMakeVisible (grain);
    grainL.setText ("Grain", juce::dontSendNotification); grainL.setJustificationType (juce::Justification::centred);
    addAndMakeVisible (grainL);
    addAndMakeVisible (bypass);
    addAndMakeVisible (tunerBtn);
    ref.setSliderStyle (juce::Slider::LinearHorizontal);
    ref.setTextBoxStyle (juce::Slider::TextBoxRight, false, 70, 20);
    ref.setTextValueSuffix (" Hz");
    addAndMakeVisible (ref);
    refL.setText ("A4", juce::dontSendNotification); addAndMakeVisible (refL);

    strings.setJustificationType (juce::Justification::centred);
    strings.setFont (juce::FontOptions (20.f, juce::Font::bold));
    strings.setColour (juce::Label::textColourId, juce::Colour (0xffe8a33d));
    addAndMakeVisible (strings);

    semiA = std::make_unique<SA> (proc.apvts, "semi", semi);
    fineA = std::make_unique<SA> (proc.apvts, "fine", fine);
    mixA  = std::make_unique<SA> (proc.apvts, "mix", mix);
    grainA = std::make_unique<CA> (proc.apvts, "grain", grain);
    bypassA = std::make_unique<BA> (proc.apvts, "bypass", bypass);
    tunerA = std::make_unique<BA> (proc.apvts, "tuner", tunerBtn);
    refA = std::make_unique<SA> (proc.apvts, "ref", ref);

    updateStrings();
    startTimerHz (10);
}

DropTuneEditor::~DropTuneEditor() { stopTimer(); }

void DropTuneEditor::updateStrings()
{
    // Accordage standard E A D G B E decale du reglage courant (arrondi au demi-ton)
    const int shift = (int) std::lround ((double) *proc.apvts.getRawParameterValue ("semi")
                                         + *proc.apvts.getRawParameterValue ("fine") / 100.0);
    const int base[6] = { 4, 9, 2, 7, 11, 4 };
    juce::String t;
    for (int i = 0; i < 6; ++i) t << noteName (base[i] + shift) << (i < 5 ? "  " : "");
    strings.setText (t, juce::dontSendNotification);
}

void DropTuneEditor::timerCallback()
{
    updateStrings();
    const bool on = *proc.apvts.getRawParameterValue ("tuner") > 0.5f;
    const float f = on ? proc.tunerHz.load() : 0.f;
    const float a4 = *proc.apvts.getRawParameterValue ("ref");
    bool has = f > 20.f;
    juce::String txt = "--"; float c = 0.f;
    if (has)
    {
        const double midi = 69.0 + 12.0 * std::log2 ((double) f / (double) a4);
        const int n = (int) std::lround (midi);
        c = (float) (100.0 * (midi - n));
        txt = noteName (n) + juce::String ((n / 12) - 1);
    }
    if (has != hasNote || txt != noteTxt || std::abs (c - cents) > 0.4f || on != tunerOn)
    { hasNote = has; noteTxt = txt; cents = c; hz = f; tunerOn = on; repaint (0, 280, getWidth(), 144); }
}

void DropTuneEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff15171c));
    g.setColour (juce::Colours::white);
    g.setFont (juce::FontOptions (26.f, juce::Font::bold));
    g.drawText ("DROP TUNE", 16, 8, 300, 34, juce::Justification::left);
    g.setColour (juce::Colours::grey);
    g.setFont (13.f);
    g.drawText ("Accordage resultant (E A D G B E decale) :", 16, 44, 440, 18, juce::Justification::left);

    // --- Accordeur ---
    g.setColour (juce::Colour (0xff22252c)); g.fillRoundedRectangle (14.f, 290.f, (float) getWidth() - 28.f, 126.f, 8.f);
    if (! tunerOn) { g.setColour (juce::Colours::grey); g.setFont (14.f);
        g.drawText ("Active l'accordeur pour accorder la guitare (signal d'entree)", 14, 322, getWidth() - 28, 20, juce::Justification::centred); return; }
    const bool inTune = hasNote && std::abs (cents) < 5.f;
    const auto col = ! hasNote ? juce::Colours::grey : (inTune ? juce::Colour (0xff4cd964) : juce::Colour (0xffe8a33d));
    g.setColour (col); g.setFont (juce::FontOptions (44.f, juce::Font::bold));
    g.drawText (noteTxt, 14, 322, 110, 56, juce::Justification::centred);
    // barre -50..+50 cents
    const float x0 = 130.f, w = (float) getWidth() - 160.f, cy = 352.f;
    g.setColour (juce::Colours::darkgrey); g.drawLine (x0, cy, x0 + w, cy, 2.f);
    for (int k = -50; k <= 50; k += 10) { const float x = x0 + w * (k + 50) / 100.f; g.drawLine (x, cy - (k == 0 ? 14.f : 6.f), x, cy + (k == 0 ? 14.f : 6.f), k == 0 ? 2.f : 1.f); }
    if (hasNote) { const float x = x0 + w * (juce::jlimit (-50.f, 50.f, cents) + 50.f) / 100.f;
        g.setColour (col); g.fillRoundedRectangle (x - 4.f, cy - 18.f, 8.f, 36.f, 3.f);
        g.setFont (14.f); g.drawText (juce::String (cents, 1) + " ct   " + juce::String (hz, 1) + " Hz", (int) x0, 296, (int) w, 18, juce::Justification::centred); }
}

void DropTuneEditor::resized()
{
    strings.setBounds (10, 62, getWidth() - 20, 30);
    semi.setBounds (20, 120, 150, 120);   semiL.setBounds (20, 100, 150, 18);
    fine.setBounds (190, 120, 120, 120);  fineL.setBounds (190, 100, 120, 18);
    mix.setBounds (330, 120, 110, 120);   mixL.setBounds (330, 100, 110, 18);
    grainL.setBounds (20, 252, 50, 24);   grain.setBounds (72, 252, 140, 24);
    bypass.setBounds (350, 252, 90, 24);
    tunerBtn.setBounds (230, 252, 110, 24); tunerBtn.setButtonText ("Accordeur");
    refL.setBounds (24, 386, 30, 18); ref.setBounds (56, 383, 250, 24);
}
