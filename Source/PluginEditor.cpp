#include "PluginEditor.h"

namespace
{
    const juce::Colour wood1 (0xff1c130e);
    const juce::Colour wood2 (0xff2f2118);
    const juce::Colour panelC (0xff35261c);
    const juce::Colour ink   (0xfff1e6cc);
    const juce::Colour mute  (0xffb3a084);
    const juce::Colour brass (0xffcfa24a);
    const juce::Colour glow  (0xfff6c46a);
    const juce::Colour groove (0xff140d09);

    juce::String u8 (const char* s) { return juce::String (juce::CharPointer_UTF8 (s)); }
    juce::Font serif (float size, int style = juce::Font::plain)
    {
        return juce::Font (juce::FontOptions (juce::Font::getDefaultSerifFontName(), size, style));
    }
}

// ============================================================ look

OndesLookAndFeel::OndesLookAndFeel()
{
    setColour (juce::Label::textColourId, ink);
    setColour (juce::ComboBox::backgroundColourId, groove);
    setColour (juce::ComboBox::outlineColourId, brass.withAlpha (0.45f));
    setColour (juce::ComboBox::textColourId, ink);
    setColour (juce::ComboBox::arrowColourId, brass);
    setColour (juce::PopupMenu::backgroundColourId, wood2);
    setColour (juce::PopupMenu::textColourId, ink);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, brass.withAlpha (0.35f));
    setColour (juce::PopupMenu::highlightedTextColourId, ink);
    setColour (juce::BubbleComponent::backgroundColourId, wood2);
    setColour (juce::BubbleComponent::outlineColourId, brass);
    setColour (juce::TooltipWindow::textColourId, ink);
}

juce::Font OndesLookAndFeel::getComboBoxFont (juce::ComboBox&) { return serif (14.0f); }
juce::Font OndesLookAndFeel::getPopupMenuFont() { return serif (15.0f); }
juce::Font OndesLookAndFeel::getLabelFont (juce::Label& l) { return serif (l.getFont().getHeight()); }

void OndesLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                         float start, float end, juce::Slider&)
{
    const auto b = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4.0f);
    const float r = juce::jmin (b.getWidth(), b.getHeight()) * 0.5f;
    const auto c = b.getCentre();
    const float ang = start + pos * (end - start);

    // arc de valeur
    juce::Path track, val;
    track.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, end, true);
    val.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, ang, true);
    g.setColour (groove);
    g.strokePath (track, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    g.setColour (glow);
    g.strokePath (val, juce::PathStrokeType (3.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // bouton de laiton
    const float kr = r - 8;
    g.setGradientFill (juce::ColourGradient (brass.brighter (0.4f), c.x - kr * 0.5f, c.y - kr * 0.7f,
                                             brass.darker (0.8f), c.x + kr * 0.6f, c.y + kr, true));
    g.fillEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2);
    g.setColour (groove.withAlpha (0.8f));
    g.drawEllipse (c.x - kr, c.y - kr, kr * 2, kr * 2, 1.0f);
    g.setColour (wood1);
    g.fillEllipse (c.x - kr * 0.55f, c.y - kr * 0.55f, kr * 1.1f, kr * 1.1f);

    // index
    juce::Path p;
    p.addRoundedRectangle (-1.5f, -kr + 2, 3.0f, kr * 0.6f, 1.5f);
    g.setColour (ink);
    g.fillPath (p, juce::AffineTransform::rotation (ang).translated (c.x, c.y));
}

void OndesLookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                         juce::Slider::SliderStyle, juce::Slider&)
{
    // tirette verticale : rainure + curseur ivoire
    const float cx = (float) x + (float) w * 0.5f;
    const float top = (float) y + 6, bot = (float) (y + h) - 6;
    g.setColour (groove);
    g.fillRoundedRectangle (cx - 3.0f, top, 6.0f, bot - top, 3.0f);
    g.setColour (glow.withAlpha (0.85f));
    g.fillRoundedRectangle (cx - 1.5f, pos, 3.0f, bot - pos, 1.5f);

    const float cw = juce::jmin (34.0f, (float) w - 6), ch = 14.0f;
    juce::Rectangle<float> cap (cx - cw / 2, pos - ch / 2, cw, ch);
    g.setGradientFill (juce::ColourGradient (ink, cap.getX(), cap.getY(), ink.darker (0.35f), cap.getX(), cap.getBottom(), false));
    g.fillRoundedRectangle (cap, 3.0f);
    g.setColour (brass.darker (0.3f));
    g.drawRoundedRectangle (cap, 3.0f, 1.0f);
    g.setColour (wood1.withAlpha (0.7f));
    g.drawHorizontalLine ((int) pos, cap.getX() + 4, cap.getRight() - 4);
}

// ============================================================ ruban

RubanComponent::RubanComponent (OndesProcessor& p) : proc (p)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    startTimerHz (40);
}

RubanComponent::~RubanComponent()
{
    proc.uiRubanDown.store (false);
}

juce::Rectangle<float> RubanComponent::stripArea() const
{
    return getLocalBounds().toFloat().reduced (14.0f, 8.0f).withTrimmedTop (16.0f).withTrimmedBottom (14.0f);
}

float RubanComponent::pitchToX (float p) const
{
    const auto a = stripArea();
    return a.getX() + (p - (float) OndesProcessor::rubanLow + 0.5f) / (float) (OndesProcessor::rubanHigh - OndesProcessor::rubanLow + 1) * a.getWidth();
}

float RubanComponent::xToPitch (float x) const
{
    const auto a = stripArea();
    const float t = juce::jlimit (0.0f, 1.0f, (x - a.getX()) / a.getWidth());
    return (float) OndesProcessor::rubanLow - 0.5f + t * (float) (OndesProcessor::rubanHigh - OndesProcessor::rubanLow + 1);
}

void RubanComponent::paint (juce::Graphics& g)
{
    const auto a = stripArea();
    g.setColour (groove);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);

    // clavier dessiné derrière le ruban (un demi-ton = une case)
    const int lo = OndesProcessor::rubanLow, hi = OndesProcessor::rubanHigh;
    const float cell = a.getWidth() / (float) (hi - lo + 1);
    for (int n = lo; n <= hi; ++n)
    {
        const int pc = n % 12;
        const bool black = pc == 1 || pc == 3 || pc == 6 || pc == 8 || pc == 10;
        const float x0 = a.getX() + (float) (n - lo) * cell;
        if (black)
        {
            g.setColour (wood1);
            g.fillRect (x0 + 1, a.getY(), cell - 2, a.getHeight() * 0.58f);
        }
        else
        {
            g.setColour (ink.withAlpha (0.10f));
            g.fillRect (x0 + 0.5f, a.getY(), cell - 1, a.getHeight());
        }
        if (pc == 0)
        {
            g.setColour (mute);
            g.setFont (serif (12.0f));
            g.drawText ("do" + juce::String (n / 12 - 2), (int) x0 - 2, (int) a.getBottom() + 1, 40, 13, juce::Justification::left);
            g.setColour (brass.withAlpha (0.5f));
            g.drawVerticalLine ((int) x0, a.getY(), a.getBottom());
        }
    }

    // le ruban (fil métallique)
    const float wy = a.getY() + a.getHeight() * 0.78f;
    g.setColour (brass.withAlpha (0.8f));
    g.fillRect (a.getX(), wy - 1.0f, a.getWidth(), 2.0f);

    // la bague
    const float level = juce::jlimit (0.0f, 1.0f, std::sqrt (proc.shownLevel.load()) * 1.6f);
    const float px = pitchToX (proc.shownPitch.load());
    if (level > 0.01f)
    {
        g.setGradientFill (juce::ColourGradient (glow.withAlpha (0.55f * level), px, wy, glow.withAlpha (0.0f), px + 40, wy, true));
        g.fillEllipse (px - 40, wy - 40, 80, 80);
    }
    g.setColour (level > 0.01f ? glow : brass);
    g.drawEllipse (px - 9, wy - 9, 18, 18, 2.5f);
    g.setColour (ink.withAlpha (0.25f + 0.75f * level));
    g.fillEllipse (px - 3, wy - 3, 6, 6);

    g.setColour (mute.withAlpha (0.8f));
    g.setFont (serif (12.0f, juce::Font::italic));
    g.drawText (u8 ("ruban : glisser pour jouer · plus haut = plus fort"), getLocalBounds().reduced (14, 4).removeFromTop (16),
                juce::Justification::right);
}

void RubanComponent::send (const juce::MouseEvent& e)
{
    const auto a = stripArea();
    proc.uiRubanPitch.store (xToPitch ((float) e.position.x));
    const float iy = 1.0f - juce::jlimit (0.0f, 1.0f, ((float) e.position.y - a.getY()) / a.getHeight());
    proc.uiRubanIntensity.store (0.15f + 0.85f * iy);
}

void RubanComponent::mouseDown (const juce::MouseEvent& e) { dragging = true; send (e); proc.uiRubanDown.store (true); }
void RubanComponent::mouseDrag (const juce::MouseEvent& e) { send (e); }
void RubanComponent::mouseUp (const juce::MouseEvent&) { dragging = false; proc.uiRubanDown.store (false); }

void RubanComponent::timerCallback()
{
    const float p = proc.shownPitch.load(), l = proc.shownLevel.load();
    if (std::abs (p - lastPitch) > 0.01f || std::abs (l - lastLevel) > 0.001f)
    {
        lastPitch = p; lastLevel = l;
        repaint();
    }
}

// ============================================================ éditeur

void OndesEditor::setupFader (Control& c, const char* id, const char* label)
{
    c.slider.setSliderStyle (juce::Slider::LinearVertical);
    c.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    c.slider.setPopupDisplayEnabled (true, true, this);
    addAndMakeVisible (c.slider);
    c.label.setText (u8 (label), juce::dontSendNotification);
    c.label.setJustificationType (juce::Justification::centred);
    c.label.setFont (serif (13.0f));
    c.label.setColour (juce::Label::textColourId, mute);
    addAndMakeVisible (c.label);
    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, c.slider);
}

void OndesEditor::setupKnob (Control& c, const char* id, const char* label)
{
    c.slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    c.slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    c.slider.setPopupDisplayEnabled (true, true, this);
    addAndMakeVisible (c.slider);
    c.label.setText (u8 (label), juce::dontSendNotification);
    c.label.setJustificationType (juce::Justification::centred);
    c.label.setFont (serif (13.0f));
    c.label.setColour (juce::Label::textColourId, mute);
    addAndMakeVisible (c.label);
    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, c.slider);
}

void OndesEditor::setupChoice (Choice& c, const char* id, const char* label)
{
    if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id)))
        c.box.addItemList (p->choices, 1);
    addAndMakeVisible (c.box);
    c.label.setText (u8 (label), juce::dontSendNotification);
    c.label.setFont (serif (13.0f));
    c.label.setColour (juce::Label::textColourId, mute);
    addAndMakeVisible (c.label);
    c.attachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, id, c.box);
}

OndesEditor::OndesEditor (OndesProcessor& p)
    : AudioProcessorEditor (&p), proc (p), ruban (p)
{
    setLookAndFeel (&lnf);

    const char* tIds[] = { "onde", "creux", "gambe", "nasillard", "octaviant", "souffle" };
    const char* tLabels[] = { "Onde", "Creux", "Gambe", "Nasillard", "Octaviant", "Souffle" };
    for (size_t i = 0; i < tirettes.size(); ++i) setupFader (tirettes[i], tIds[i], tLabels[i]);
    setupKnob (feutre, "feutre", "Feutre");

    const char* dIds[] = { "principal", "resonance", "metallique", "palme" };
    const char* dLabels[] = { "Principal", "Résonance", "Métallique", "Palme" };
    for (size_t i = 0; i < diffuseurs.size(); ++i) setupFader (diffuseurs[i], dIds[i], dLabels[i]);
    setupKnob (salle, "salle", "Salle");
    setupKnob (volume, "volume", "Volume");

    const char* jIds[] = { "glissando", "vibrato", "vitesse", "attaque", "relache", "derive", "courbure" };
    const char* jLabels[] = { "Glissando", "Vibrato", "Vitesse", "Attaque", "Relâche", "Dérive", "Courbure" };
    for (size_t i = 0; i < jeu.size(); ++i) setupKnob (jeu[i], jIds[i], jLabels[i]);
    setupChoice (mode, "mode", "Mode");
    setupChoice (molette, "molette", "Molette");

    setupChoice (accord, "palmeAccord", "Accord de la Palme");
    setupChoice (racine, "racine", "Racine");
    setupKnob (tenue, "palmeTenue", "Tenue");
    setupKnob (taille, "metalTaille", "Gong");

    for (int i = 0; i < proc.getNumPrograms(); ++i)
        presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setTextWhenNothingSelected (u8 ("Préréglages"));
    presetBox.onChange = [this] { if (presetBox.getSelectedId() > 0) proc.setCurrentProgram (presetBox.getSelectedId() - 1); };
    addAndMakeVisible (presetBox);

    addAndMakeVisible (ruban);

    setResizable (false, false);
    setSize (940, 620);
}

OndesEditor::~OndesEditor()
{
    setLookAndFeel (nullptr);
}

void OndesEditor::panel (juce::Graphics& g, juce::Rectangle<int> r, const char* title) const
{
    const auto f = r.toFloat();
    g.setColour (panelC.withAlpha (0.75f));
    g.fillRoundedRectangle (f, 8.0f);
    g.setColour (brass.withAlpha (0.35f));
    g.drawRoundedRectangle (f.reduced (0.5f), 8.0f, 1.0f);
    g.setColour (brass);
    g.setFont (serif (15.0f, juce::Font::italic));
    g.drawText (u8 (title), r.reduced (14, 6).removeFromTop (18), juce::Justification::left);
}

void OndesEditor::paint (juce::Graphics& g)
{
    g.setGradientFill (juce::ColourGradient (wood2, 0.0f, 0.0f, wood1, 0.0f, (float) getHeight(), false));
    g.fillAll();
    // veinure discrète
    g.setColour (juce::Colours::black.withAlpha (0.10f));
    for (int i = 0; i < 26; ++i)
    {
        juce::Path vein;
        const float y0 = (float) i * 25.0f;
        vein.startNewSubPath (0, y0);
        vein.cubicTo ((float) getWidth() * 0.3f, y0 + 9.0f * std::sin ((float) i), (float) getWidth() * 0.6f, y0 - 7.0f, (float) getWidth(), y0 + 4.0f);
        g.strokePath (vein, juce::PathStrokeType (1.0f));
    }

    g.setColour (ink);
    g.setFont (serif (38.0f, juce::Font::italic));
    g.drawText ("Ondes", 24, 12, 300, 44, juce::Justification::left);
    g.setColour (mute);
    g.setFont (serif (14.0f));
    g.drawText (u8 ("Strangelove · instrument à ruban"), 28, 52, 400, 18, juce::Justification::left);
    g.setColour (brass.withAlpha (0.5f));
    g.drawHorizontalLine (80, 20.0f, (float) getWidth() - 20.0f);

    panel (g, rTiroir, "Tiroir des timbres");
    panel (g, rDiff, "Diffuseurs");
    panel (g, rJeu, "Jeu");
    panel (g, rDetour, "Détournement");

    // lettres du tiroir, comme sur l'instrument
    const char* letters[] = { "O", "C", "G", "N", "8", "S" };
    g.setFont (serif (20.0f, juce::Font::bold));
    for (size_t i = 0; i < tirettes.size(); ++i)
    {
        g.setColour (ink.withAlpha (0.85f));
        const auto sb = tirettes[i].slider.getBounds();
        g.drawText (letters[i], sb.getX(), sb.getY() - 26, sb.getWidth(), 24, juce::Justification::centred);
    }
    const char* dLetters[] = { "D1", "D2", "D3", "D4" };
    g.setFont (serif (16.0f, juce::Font::bold));
    for (size_t i = 0; i < diffuseurs.size(); ++i)
    {
        g.setColour (ink.withAlpha (0.85f));
        const auto sb = diffuseurs[i].slider.getBounds();
        g.drawText (dLetters[i], sb.getX(), sb.getY() - 26, sb.getWidth(), 24, juce::Justification::centred);
    }
}

void OndesEditor::resized()
{
    presetBox.setBounds (getWidth() - 240, 26, 216, 28);

    rTiroir = { 20, 92, 440, 232 };
    rDiff   = { 472, 92, 448, 232 };
    rJeu    = { 20, 334, 560, 138 };
    rDetour = { 592, 334, 328, 138 };
    rRuban  = { 20, 484, 900, 120 };

    auto placeFader = [] (Control& c, juce::Rectangle<int> cell)
    {
        c.label.setBounds (cell.removeFromBottom (18));
        c.slider.setBounds (cell.reduced (4, 0));
    };
    auto placeKnob = [] (Control& c, juce::Rectangle<int> cell)
    {
        c.label.setBounds (cell.removeFromBottom (18));
        const int d = juce::jmin (62, cell.getWidth(), cell.getHeight());
        c.slider.setBounds (cell.withSizeKeepingCentre (d, d));
    };
    auto placeChoice = [] (Choice& c, juce::Rectangle<int> cell)
    {
        c.label.setBounds (cell.removeFromTop (18));
        c.box.setBounds (cell.removeFromTop (26));
    };

    // tiroir : six tirettes + feutre
    {
        auto a = rTiroir.reduced (12).withTrimmedTop (50);
        auto knobCol = a.removeFromRight (90);
        const int w = a.getWidth() / 6;
        for (size_t i = 0; i < tirettes.size(); ++i)
            placeFader (tirettes[i], a.removeFromLeft (w));
        placeKnob (feutre, knobCol.withSizeKeepingCentre (84, 110));
    }
    // diffuseurs : quatre tirettes + salle, volume
    {
        auto a = rDiff.reduced (12).withTrimmedTop (50);
        auto knobCol = a.removeFromRight (110);
        const int w = a.getWidth() / 4;
        for (size_t i = 0; i < diffuseurs.size(); ++i)
            placeFader (diffuseurs[i], a.removeFromLeft (w));
        placeKnob (salle, knobCol.removeFromTop (knobCol.getHeight() / 2).reduced (8, 0));
        placeKnob (volume, knobCol.reduced (8, 0));
    }
    // jeu : deux menus + sept boutons
    {
        auto a = rJeu.reduced (12).withTrimmedTop (22);
        auto menus = a.removeFromLeft (110);
        placeChoice (mode, menus.removeFromTop (48));
        menus.removeFromTop (4);
        placeChoice (molette, menus.removeFromTop (48));
        a.removeFromLeft (8);
        const int w = a.getWidth() / 7;
        for (size_t i = 0; i < jeu.size(); ++i)
            placeKnob (jeu[i], a.removeFromLeft (w));
    }
    // détournement
    {
        auto a = rDetour.reduced (12).withTrimmedTop (22);
        auto menus = a.removeFromLeft (150);
        placeChoice (accord, menus.removeFromTop (48));
        menus.removeFromTop (4);
        placeChoice (racine, menus.removeFromTop (48));
        a.removeFromLeft (8);
        const int w = a.getWidth() / 2;
        placeKnob (tenue, a.removeFromLeft (w));
        placeKnob (taille, a);
    }
    ruban.setBounds (rRuban);
}
