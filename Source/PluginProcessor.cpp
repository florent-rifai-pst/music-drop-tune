#include "PluginProcessor.h"
#include "PluginEditor.h"

static const double kGrainMs[3] = { 25.0, 40.0, 60.0 };

juce::AudioProcessorValueTreeState::ParameterLayout DropTuneProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout l;
    l.add (std::make_unique<AudioParameterInt>   (ParameterID { "semi", 1 }, "Tonalite (demi-tons)", -12, 12, -2));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "fine", 1 }, "Reglage fin (cents)", NormalisableRange<float> (-50.f, 50.f, 0.1f), 0.f));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "mix", 1 },  "Mix (dry/wet)", NormalisableRange<float> (0.f, 1.f, 0.001f), 1.f));
    l.add (std::make_unique<AudioParameterChoice>(ParameterID { "grain", 1 }, "Grain", StringArray { "Court (25 ms)", "Moyen (40 ms)", "Long (60 ms)" }, 1));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "bypass", 1 }, "Bypass", false));
    l.add (std::make_unique<AudioParameterBool>  (ParameterID { "tuner", 1 }, "Accordeur (coupe la sortie)", false));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "ref", 1 }, "Diapason A4 (Hz)", NormalisableRange<float> (415.f, 466.f, 0.1f), 440.f));
    return l;
}

DropTuneProcessor::DropTuneProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    pSemi = apvts.getRawParameterValue ("semi");
    pFine = apvts.getRawParameterValue ("fine");
    pMix = apvts.getRawParameterValue ("mix");
    pGrain = apvts.getRawParameterValue ("grain");
    pTuner = apvts.getRawParameterValue ("tuner");
    bypassParam = apvts.getParameter ("bypass");
    for (auto* id : { "semi", "fine", "grain" }) apvts.addParameterListener (id, this);
}

DropTuneProcessor::~DropTuneProcessor()
{
    for (auto* id : { "semi", "fine", "grain" }) apvts.removeParameterListener (id, this);
    cancelPendingUpdate();
}

bool DropTuneProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto& in = l.getMainInputChannelSet(); const auto& out = l.getMainOutputChannelSet();
    return in == out && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void DropTuneProcessor::applyParams()
{
    shifter.setSemitones ((double) pSemi->load() + (double) pFine->load() / 100.0);
}

void DropTuneProcessor::handleAsyncUpdate()
{
    // Thread message : annonce la latence a l'hote (Cubase compense automatiquement - PDC)
    const int lat = shifter.getLatencySamples();
    if (lat != getLatencySamples()) setLatencySamples (lat);
}

void DropTuneProcessor::prepareToPlay (double sr, int blockSize)
{
    sampleRateHz = sr;
    const int nch = juce::jmax (1, getTotalNumInputChannels());
    currentGrain = juce::jlimit (0, 2, (int) pGrain->load());
    shifter.prepare (sr, nch, kGrainMs[currentGrain]);
    tuner.prepare (sr);
    tunerMono.reserve ((size_t) juce::jmax (blockSize, 8192));
    applyParams();
    shifter.reset();

    int ringSize = 1; while (ringSize < (int) (sr * 0.5)) ringSize <<= 1;
    dryRing.setSize (nch, ringSize); dryRing.clear();
    dryMask = ringSize - 1; dryPos = 0;
    dryCopy.setSize (nch, juce::jmax (1, blockSize));
    setLatencySamples (shifter.getLatencySamples());
}

// Ecrit l'entree dans l'anneau "dry" puis restitue la version retardee de la latence du plugin.
// Si wetIn != nullptr : sortie = dry*(1-mix) + wet*mix ; sinon sortie = dry seul (bypass compense).
void DropTuneProcessor::pushDryAndRead (juce::AudioBuffer<float>& io, juce::AudioBuffer<float>* wetIn, float mix)
{
    const int n = io.getNumSamples(), nch = io.getNumChannels(), lat = shifter.getLatencySamples();
    for (int c = 0; c < nch; ++c)
    {
        auto* x = io.getWritePointer (c);
        auto* ring = dryRing.getWritePointer (c);
        const float* wet = wetIn ? wetIn->getReadPointer (c) : nullptr;
        for (int i = 0; i < n; ++i)
        {
            const int w = (dryPos + i) & dryMask;
            ring[w] = x[i];
            const float d = ring[(w - lat) & dryMask];
            x[i] = wet ? d * (1.f - mix) + wet[i] * mix : d;
        }
    }
    dryPos = (dryPos + n) & dryMask;
}

void DropTuneProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples(), nch = buffer.getNumChannels();
    for (int c = getTotalNumInputChannels(); c < getTotalNumOutputChannels(); ++c) buffer.clear (c, 0, n);

    const bool tuning = pTuner->load() > 0.5f;
    if (tuning)
    {
        // Mono de l'entrée (signal d'origine, avant décalage) -> détecteur
        tunerMono.assign ((size_t) n, 0.f);
        for (int c = 0; c < nch; ++c) juce::FloatVectorOperations::add (tunerMono.data(), buffer.getReadPointer (c), n);
        if (nch > 1) juce::FloatVectorOperations::multiply (tunerMono.data(), 1.f / (float) nch, n);
        tunerHz.store (tuner.process (tunerMono.data(), n));
    }
    else if (tunerHz.load() != 0.f) { tunerHz.store (0.f); tuner.reset(); }

    const int g = juce::jlimit (0, 2, (int) pGrain->load());
    if (g != currentGrain) { currentGrain = g; shifter.setGrainMs (kGrainMs[g]); shifter.reset(); }
    applyParams();

    if (dryCopy.getNumSamples() < n || dryCopy.getNumChannels() < nch) dryCopy.setSize (nch, n, false, false, true);
    juce::AudioBuffer<float> wet (dryCopy.getArrayOfWritePointers(), nch, n);
    for (int c = 0; c < nch; ++c) wet.copyFrom (c, 0, buffer, c, 0, n);

    shifter.process (wet.getArrayOfWritePointers(), n);

    pushDryAndRead (buffer, &wet, pMix->load());
    if (tuning) buffer.clear(); // accordeur : sortie coupée, comme sur une pédale
}

void DropTuneProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    pushDryAndRead (buffer, nullptr, 0.f);
}

juce::AudioProcessorEditor* DropTuneProcessor::createEditor() { return new DropTuneEditor (*this); }

void DropTuneProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void DropTuneProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DropTuneProcessor(); }
