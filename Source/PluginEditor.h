#pragma once

#include "PluginProcessor.h"

class OndesLookAndFeel : public juce::LookAndFeel_V4
{
public:
    OndesLookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getLabelFont (juce::Label&) override;
};

// Le ruban : une bague qu'on fait glisser devant un clavier dessiné.
// Horizontal = hauteur (continue), vertical = intensité (touche).
class RubanComponent : public juce::Component, private juce::Timer
{
public:
    explicit RubanComponent (OndesProcessor&);
    ~RubanComponent() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    void send (const juce::MouseEvent&);
    float pitchToX (float p) const;
    float xToPitch (float x) const;
    juce::Rectangle<float> stripArea() const;

    OndesProcessor& proc;
    float lastPitch = -1, lastLevel = -1;
    bool dragging = false;
};

class OndesEditor : public juce::AudioProcessorEditor
{
public:
    explicit OndesEditor (OndesProcessor&);
    ~OndesEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Control
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };
    struct Choice
    {
        juce::ComboBox box;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> attachment;
    };

    void setupFader (Control&, const char* id, const char* label);
    void setupKnob (Control&, const char* id, const char* label);
    void setupChoice (Choice&, const char* id, const char* label);
    void panel (juce::Graphics&, juce::Rectangle<int>, const char* title) const;

    OndesProcessor& proc;
    OndesLookAndFeel lnf;

    std::array<Control, 6> tirettes;       // O C G N 8 S
    Control feutre;
    std::array<Control, 4> diffuseurs;     // D1..D4
    Control salle, volume;
    std::array<Control, 7> jeu;            // glissando, vibrato, vitesse, attaque, relâche, dérive, courbure
    Choice mode, molette;
    Choice accord, racine;
    Control tenue, taille;
    juce::ComboBox presetBox;
    RubanComponent ruban;

    juce::Rectangle<int> rTiroir, rDiff, rJeu, rDetour, rRuban;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (OndesEditor)
};
