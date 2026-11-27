#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }

    struct Preset
    {
        const char* name;
        std::vector<std::pair<const char*, float>> values;   // le reste reprend les valeurs par défaut
    };

    const std::vector<Preset>& presets()
    {
        static const std::vector<Preset> p = {
            { "Onde pure",          { { "octaviant", 0.1f }, { "palme", 0.25f }, { "salle", 0.3f } } },
            { "Lyrique",            { { "creux", 0.3f }, { "octaviant", 0.25f }, { "palme", 0.5f }, { "vibrato", 0.55f }, { "glissando", 0.3f }, { "salle", 0.35f } } },
            { "Gambe",              { { "onde", 0.3f }, { "gambe", 1.0f }, { "feutre", 0.65f }, { "vibrato", 0.5f }, { "resonance", 0.3f }, { "salle", 0.3f } } },
            { "Palme",              { { "principal", 0.6f }, { "palme", 1.0f }, { "palmeTenue", 0.7f }, { "salle", 0.3f } } },
            { "Métallique", { { "onde", 0.5f }, { "nasillard", 0.5f }, { "principal", 0.2f }, { "metallique", 1.0f }, { "metalTaille", 0.6f } } },
            { "Ressorts",           { { "creux", 0.4f }, { "principal", 0.4f }, { "resonance", 1.0f }, { "salle", 0.2f } } },
            { "Fantôme", { { "souffle", 0.7f }, { "feutre", 0.5f }, { "attaque", 0.85f }, { "principal", 0.4f }, { "resonance", 0.6f }, { "salle", 0.5f } } },
            { "Spectral",           { { "onde", 0.4f }, { "gambe", 0.8f }, { "principal", 0.5f }, { "palme", 1.0f }, { "palmeAccord", 4.0f }, { "palmeTenue", 0.85f }, { "salle", 0.3f } } },
            { "Halo",               { { "principal", 0.6f }, { "palme", 1.0f }, { "palmeAccord", 5.0f }, { "salle", 0.4f } } },
            { "Clavier nasillard",  { { "mode", 1.0f }, { "onde", 0.3f }, { "gambe", 0.5f }, { "nasillard", 0.6f }, { "attaque", 0.15f }, { "relache", 0.08f }, { "vibrato", 0.3f } } },
            { "Grand gong",         { { "onde", 0.3f }, { "nasillard", 1.0f }, { "principal", 0.2f }, { "metallique", 1.0f }, { "metalTaille", 0.95f }, { "salle", 0.3f } } },
        };
        return p;
    }
}

juce::AudioProcessorValueTreeState::ParameterLayout OndesProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using I = juce::AudioParameterInt;
    using R = juce::NormalisableRange<float>;
    using A = juce::AudioParameterFloatAttributes;

    std::vector<std::unique_ptr<juce::RangedAudioParameter>> v;
    auto f = [&] (const char* id, const char* name, R range, float def, const char* label = "")
    {
        v.push_back (std::make_unique<F> (juce::ParameterID { id, 1 }, u8 (name), range, def, A().withLabel (label)));
    };

    // Tiroir des timbres
    f ("onde",      "Onde",      R (0, 1), 1.0f);
    f ("creux",     "Creux",     R (0, 1), 0.0f);
    f ("gambe",     "Gambe",     R (0, 1), 0.0f);
    f ("nasillard", "Nasillard", R (0, 1), 0.0f);
    f ("octaviant", "Octaviant", R (0, 1), 0.0f);
    f ("souffle",   "Souffle",   R (0, 1), 0.0f);
    f ("feutre",    "Feutre",    R (0, 1), 0.75f);

    // Jeu
    v.push_back (std::make_unique<C> (juce::ParameterID { "mode", 1 }, "Mode", juce::StringArray { "Ruban", "Clavier" }, 0));
    v.push_back (std::make_unique<C> (juce::ParameterID { "molette", 1 }, "Molette", juce::StringArray { "Vibrato", "Touche" }, 0));
    f ("glissando", "Glissando", R (0.0f, 1.0f, 0.0f, 0.5f), 0.22f, "s");
    f ("vibrato",   "Vibrato",   R (0, 1), 0.45f);
    f ("vitesse",   "Vitesse",   R (3.0f, 8.0f), 5.6f, "Hz");
    f ("attaque",   "Attaque",   R (0, 1), 0.4f);
    f ("relache",   "Relâche", R (0.02f, 2.0f, 0.0f, 0.4f), 0.18f, "s");
    v.push_back (std::make_unique<I> (juce::ParameterID { "courbure", 1 }, "Courbure", 1, 12, 2));
    f ("derive",    "Dérive", R (0, 1), 0.3f);

    // Diffuseurs
    f ("principal",  "Principal",  R (0, 1), 1.0f);
    f ("resonance",  "Résonance", R (0, 1), 0.0f);
    f ("metallique", "Métallique", R (0, 1), 0.0f);
    f ("palme",      "Palme",      R (0, 1), 0.0f);

    // Détournement
    v.push_back (std::make_unique<C> (juce::ParameterID { "palmeAccord", 1 }, "Accord de la Palme",
                                      juce::StringArray { "Chromatique", "Majeur", "Mineur", "Pentatonique", "Spectral", "Unisson" }, 0));
    v.push_back (std::make_unique<C> (juce::ParameterID { "racine", 1 }, "Racine",
                                      juce::StringArray { "Do", u8 ("Do♯"), u8 ("Ré"), "Mi" + u8 ("♭"), "Mi", "Fa", u8 ("Fa♯"), "Sol", u8 ("La♭"), "La", u8 ("Si♭"), "Si" }, 0));
    f ("palmeTenue",  "Tenue de la Palme", R (0, 1), 0.55f);
    f ("metalTaille", "Taille du gong",    R (0, 1), 0.5f);

    // Sortie
    f ("salle",  "Salle",  R (0, 1), 0.25f);
    f ("volume", "Volume", R (0, 1), 0.8f);

    return { v.begin(), v.end() };
}

OndesProcessor::OndesProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
}

void OndesProcessor::pullParams()
{
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    ondes::Params p;
    p.onde = g ("onde"); p.creux = g ("creux"); p.gambe = g ("gambe");
    p.nasillard = g ("nasillard"); p.octaviant = g ("octaviant"); p.souffle = g ("souffle"); p.feutre = g ("feutre");
    p.mode = (ondes::Mode) (int) g ("mode");
    p.molette = (ondes::Molette) (int) g ("molette");
    p.glissando = g ("glissando"); p.vibrato = g ("vibrato"); p.vitesse = g ("vitesse");
    p.attaque = g ("attaque"); p.relache = g ("relache"); p.courbure = g ("courbure"); p.derive = g ("derive");
    p.principal = g ("principal"); p.resonance = g ("resonance"); p.metallique = g ("metallique"); p.palme = g ("palme");
    p.palmeAccord = (ondes::Accord) (int) g ("palmeAccord");
    p.racine = (int) g ("racine");
    p.palmeTenue = g ("palmeTenue"); p.metalTaille = g ("metalTaille");
    p.salle = g ("salle"); p.volume = g ("volume");
    engine.setParams (p);
}

void OndesProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    pullParams();
    engine.prepare (sampleRate);
    scratch.assign ((size_t) juce::jmax (1, samplesPerBlock), 0.0f);
    rubanWasDown = false;
}

bool OndesProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto out = layouts.getMainOutputChannelSet();
    return out == juce::AudioChannelSet::mono() || out == juce::AudioChannelSet::stereo();
}

void OndesProcessor::handleMidi (const juce::MidiMessage& m)
{
    if (m.isNoteOn())                 engine.noteOn (m.getNoteNumber(), m.getFloatVelocity());
    else if (m.isNoteOff())           engine.noteOff (m.getNoteNumber());
    else if (m.isSustainPedalOn())    engine.setSustain (true);
    else if (m.isSustainPedalOff())   engine.setSustain (false);
    else if (m.isPitchWheel())        engine.setPitchBend ((float) (m.getPitchWheelValue() - 8192) / 8192.0f);
    else if (m.isChannelPressure())   engine.setPressure ((float) m.getChannelPressureValue() / 127.0f);
    else if (m.isAllNotesOff() || m.isAllSoundOff()) engine.allNotesOff();
    else if (m.isController())
    {
        const float v = (float) m.getControllerValue() / 127.0f;
        switch (m.getControllerNumber())
        {
            case 1:  engine.setModWheel (v); break;
            case 2:
            case 11: engine.setExpression (v); break;
            default: break;
        }
    }
}

void OndesProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    buffer.clear();
    pullParams();

    // ruban à l'écran
    const bool down = uiRubanDown.load();
    const float rp = uiRubanPitch.load(), ri = uiRubanIntensity.load();
    if (down && ! rubanWasDown)      engine.rubanDown (rp, ri);
    else if (down)                   engine.rubanMove (rp, ri);
    else if (rubanWasDown)           engine.rubanUp();
    rubanWasDown = down;

    if ((int) scratch.size() < n) scratch.resize ((size_t) n);
    float* L = buffer.getWritePointer (0);
    float* R = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : scratch.data();

    int pos = 0;
    for (const auto meta : midi)
    {
        const int s = juce::jlimit (0, n, meta.samplePosition);
        if (s > pos) { engine.process (L + pos, R + pos, s - pos); pos = s; }
        handleMidi (meta.getMessage());
    }
    if (pos < n) engine.process (L + pos, R + pos, n - pos);

    if (buffer.getNumChannels() == 1)
        for (int i = 0; i < n; ++i) L[i] = 0.5f * (L[i] + R[i]);

    shownPitch.store (engine.currentPitch());
    shownLevel.store (engine.currentLevel());
}

int OndesProcessor::getNumPrograms() { return (int) presets().size(); }

const juce::String OndesProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? u8 (presets()[(size_t) index].name) : juce::String();
}

void OndesProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms()))
        return;
    currentProgram = index;
    for (auto* param : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
            ranged->setValueNotifyingHost (ranged->getDefaultValue());
    for (const auto& [id, value] : presets()[(size_t) index].values)
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (value));
}

void OndesProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void OndesProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* OndesProcessor::createEditor()
{
    return new OndesEditor (*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new OndesProcessor();
}
