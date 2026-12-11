#include "PluginEditor.h"
#include <SurgeUI/Defaults.h>
#include <juce_graphics/juce_graphics.h>

using namespace dm;

namespace
{
constexpr int kHeaderH = 76;
constexpr int kListW   = 340;
constexpr int kBaseW   = 1120;
constexpr int kBaseH   = 660;
constexpr int kRowH    = 28;

juce::Font serifFont (float h, bool bold)
{
    return juce::Font (juce::FontOptions ("DejaVu Serif", h,
                                          bold ? juce::Font::bold : juce::Font::plain));
}

juce::Font uiFont (float h)
{
    return juce::Font (juce::FontOptions ("DejaVu Sans", h, juce::Font::plain));
}

// A real bullet, built from its code point so the source encoding can never
// turn it into mojibake such as "Â·".
juce::String dot()
{
    return juce::String::charToString ((juce::juce_wchar) 0x2022);
}

// -----------------------------------------------------------------------------
//  Mandala logo: the Principia Discordia page-43 figure, recoloured to the
//  interface palette. Geometry is parsed once and flipped so that y grows down.
// -----------------------------------------------------------------------------
juce::Path flipped (const char* svg)
{
    juce::Path p = juce::DrawablePath::parseSVGPath (svg);
    juce::Path out;
    out.addPath (p, juce::AffineTransform::scale (1.0f, -1.0f).translated (0.0f, 1000.0f));
    return out;
}

struct MandalaLayers
{
    juce::Path body, brass, rust, dim, steel, warm;

    MandalaLayers()
        : body  (flipped ("M500,1000 l-500,-363 l191,-589 h618 l191,589 l-500,363Z "
                          "M500,895 l106,-77 h-212 l106,77Z M100,604 l105,77 l-65,-201 l-40,124Z "
                          "M253,133 l-41,125 l171,-125 h-130Z M747,133 h-130 l171,125 l-41,-125Z "
                          "M900,604 l-40,-124 l-65,201 l105,-77Z M300,750 h105 l-138,-101 l33,101Z "
                          "M176,369 l33,100 l53,-162 l-86,62Z M500,133 l-85,62 h170 l-85,-62Z "
                          "M824,369 l-86,-62 l53,162 l33,-100Z M700,750 l33,-101 l-138,101 h105Z "
                          "M500,750 l69,-51 h-138 l69,51Z M238,559 l69,50 l-43,-131 l-26,81Z "
                          "M338,251 l-26,81 l111,-81 h-85Z M662,251 h-85 l111,81 l-26,-81Z "
                          "M762,559 l-26,-81 l-43,131 l69,-50Z M369,654 h69 l-90,-65 l21,65Z "
                          "M288,405 l21,66 l35,-107 l-56,41Z M500,251 l-56,41 h112 l-56,-41Z "
                          "M712,405 l-56,-41 l35,107 l21,-66Z M631,654 l21,-65 l-90,65 h69Z "
                          "M500,654 l172,-124 l-66,-202 h-212 l-66,202 l172,124Z"))
        , brass (flipped ("M500,977 l218,-159 h-81 l-137,100 l-211,-153 l-43,-131 l-53,-39 l68,208 l239,174Z "
                          "M813,576 l-55,-168 l-16,50 l34,106 l-55,170 l53,-38 l39,-120Z "
                          "M247,392 l-32,97 l17,50 l44,-138 l73,-52 l13,-41 l-115,84Z "
                          "M627,300 h-194 l-28,20 h207 l95,69 l-13,-41 l-67,-48Z"))
        , rust  (flipped ("M22,629 l218,159 l-25,-77 l-137,-100 l80,-248 l111,-81 l21,-62 l-177,128 l-91,281Z "
                          "M500,803 l143,-104 h-53 l-90,66 h-179 l53,38 h126Z "
                          "M500,208 h-102 l-43,31 h145 l73,53 h43 l-116,-84Z "
                          "M705,541 l-60,-184 l-28,-21 l64,197 l-36,111 l34,-25 l26,-78Z"))
        , dim   (flipped ("M204,67 l-83,257 l66,-48 l52,-161 h261 l111,80 h66 l-177,-128 h-296Z "
                          "M187,576 l143,104 l-17,-51 l-89,-65 l-56,-171 l-20,63 l39,120Z "
                          "M753,392 l-31,-98 l-43,-31 l45,138 l-28,86 l13,41 l44,-136Z "
                          "M500,689 l157,-113 l10,-33 l-167,121 h-117 l34,25 h83Z"))
        , steel (flipped ("M796,67 h-270 l65,48 h170 l81,248 l-43,131 l21,62 l67,-208 l-91,-281Z "
                          "M306,208 l-54,168 l43,-31 l34,-106 l145,-106 h-65 l-103,75Z "
                          "M657,689 l82,-60 l17,-50 l-118,85 h-90 l-34,25 h143Z "
                          "M295,541 l157,113 h34 l-167,-121 l-36,-112 l-13,41 l25,79Z"))
        , warm  (flipped ("M978,629 l-83,-256 l-25,77 l52,161 l-211,154 h-137 l-53,38 h218 l239,-174Z "
                          "M694,208 h-177 l43,31 h111 l145,105 l-20,-62 l-102,-74Z "
                          "M343,689 l83,61 h53 l-117,-86 l-28,-85 l-35,-26 l44,136Z "
                          "M373,300 l-59,184 l10,33 l64,-197 l95,-69 h-43 l-67,49Z"))
    {}
};

const MandalaLayers& mandala()
{
    static const MandalaLayers layers;
    return layers;
}

void paintMandala (juce::Graphics& g, juce::Rectangle<float> b, float alpha)
{
    if (b.getWidth() < 4.0f || b.getHeight() < 4.0f) return;

    const auto& m = mandala();
    const auto src = m.body.getBounds();
    if (src.getWidth() <= 0.0f) return;

    const float s = juce::jmin (b.getWidth() / src.getWidth(),
                                b.getHeight() / src.getHeight());
    const auto t = juce::AffineTransform::scale (s)
                       .translated (b.getCentreX() - src.getCentreX() * s,
                                    b.getCentreY() - src.getCentreY() * s);

    g.setGradientFill (juce::ColourGradient::vertical (tmTheme::text(),
                                                       tmTheme::text().darker (0.22f), b));
    g.fillPath (m.body, t);

    const juce::Colour accents[] { tmTheme::tremColour().brighter (0.18f),
                                   tmTheme::dopplerColour().brighter (0.22f),
                                   tmTheme::textDim().brighter (0.10f),
                                   tmTheme::panColour().brighter (0.20f),
                                   tmTheme::polColour().brighter (0.25f) };
    const juce::Path* layers[] { &m.brass, &m.rust, &m.dim, &m.steel, &m.warm };

    for (int i = 0; i < 5; ++i)
    {
        g.setColour (accents[i].withMultipliedAlpha (alpha));
        g.fillPath (*layers[i], t);
    }
}

void paintTitle (juce::Graphics& g, juce::Rectangle<float> b, juce::Colour c, bool over)
{
    const auto f = serifFont (juce::jlimit (24.0f, 42.0f, b.getHeight() * 0.52f), true);
    const juce::String word ("Discord Memory");

    const float glyphH = juce::jlimit (24.0f, 50.0f, b.getHeight() * 0.84f);
    const float glyphW = glyphH;
    const float space  = glyphH * 0.22f;
    const float textW  = (float) juce::GlyphArrangement::getStringWidthInt (f, word);

    const float x0 = b.getX() + 2.0f;
    const juce::Rectangle<float> glyph (x0, b.getCentreY() - glyphH * 0.5f, glyphW, glyphH);

    paintMandala (g, glyph, over ? 1.0f : 0.86f);

    // The text box is taller than the row so descenders are never clipped.
    g.setColour (over ? tmTheme::metalHi() : c);
    g.setFont (f);
    g.drawText (word,
                juce::Rectangle<float> (x0 + glyphW + space, b.getY() - 6.0f,
                                        textW + 12.0f, b.getHeight() + 12.0f),
                juce::Justification::centredLeft, false);
}

// Chord text: either intervals ("0 4 7") or note names ("C E G").
bool parseChordText (const juce::String& text, dm::Chord& out)
{
    juce::StringArray tokens;
    tokens.addTokens (text, " ,;", "");
    tokens.removeEmptyStrings();
    if (tokens.isEmpty()) return false;

    bool noteNames = false;
    for (const auto& t : tokens)
        if (t.containsAnyOf ("abcdefgABCDEFG")) noteNames = true;

    std::array<int, dm::kMaxChordNotes> pitch {};
    int used = 0;

    if (noteNames)
    {
        static const int base[7] { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
        for (const auto& t : tokens)
        {
            if (t.isEmpty() || used >= dm::kMaxChordNotes) continue;
            const auto up = t.trim().toUpperCase();
            const juce::juce_wchar letter = up[0];
            int idx = -1;
            const char letters[] = "ABCDEFG";
            for (int i = 0; i < 7; ++i)
                if ((juce::juce_wchar) letters[i] == letter) { idx = i; break; }
            if (idx < 0) continue;

            int semi = base[idx];
            int pos = 1;
            if (up.length() > 1 && up[1] == '#') { ++semi; pos = 2; }
            else if (up.length() > 1 && up[1] == 'b') { --semi; pos = 2; }

            int octave = 3;
            if (up.length() > pos)
                octave = up.substring (pos).getIntValue();

            pitch[(size_t) used++] = juce::jlimit (0, 127, (octave + 1) * 12 + semi);
        }
    }
    else
    {
        for (const auto& t : tokens)
        {
            if (used >= dm::kMaxChordNotes) break;
            pitch[(size_t) used++] = juce::jlimit (0, 127, t.getIntValue());
        }
    }

    if (used == 0) return false;

    int root = 1000;
    for (int i = 0; i < used; ++i) root = juce::jmin (root, pitch[(size_t) i]);
    if (noteNames) root = juce::jlimit (0, 127, root);
    else           root = 0;

    std::sort (pitch.begin(), pitch.begin() + used);

    dm::Chord c;
    int last = -1;
    for (int i = 0; i < used && c.count < dm::kMaxChordNotes; ++i)
    {
        const int n = pitch[(size_t) i];
        if (n == last) continue;
        last = n;
        c.interval[(size_t) c.count] = (int8_t) juce::jlimit (0, 127, n - root);
        c.velocity[(size_t) c.count] = 1.0f;
        ++c.count;
    }

    if (c.count == 0 || c.interval[0] != 0)
    {
        // Always close the chord with a root at interval 0.
        for (int i = juce::jmin (c.count, dm::kMaxChordNotes - 1); i > 0; --i)
        {
            c.interval[(size_t) i] = c.interval[(size_t) (i - 1)];
            c.velocity[(size_t) i] = c.velocity[(size_t) (i - 1)];
        }
        c.interval[0] = 0;
        c.velocity[0] = 1.0f;
        c.count = juce::jmin (c.count + 1, dm::kMaxChordNotes);
    }

    out = c;
    return true;
}

juce::String chordToText (const dm::Chord& c)
{
    if (c.isEmpty()) return {};
    juce::StringArray parts;
    for (int i = 0; i < c.count; ++i)
        parts.add (juce::String ((int) c.interval[(size_t) i]));
    return parts.joinIntoString (" ");
}

} // namespace

// =============================================================================
//  Editor
// =============================================================================
DiscordMemoryEditor::DiscordMemoryEditor (DiscordMemoryProcessor& p)
    : juce::AudioProcessorEditor (&p),
      processor (p),
      keyboard (p),
      slotList (p),
      helpCard (p)
{
    setLookAndFeel (&lnf);
    setResizable (true, true);
    // 620, not 576: the SETTINGS plate now carries four blocks (edit mode,
    // polyphonic input, releases, slot selection) and the last one was cut
    // by the plate edge at the old minimum.
    setResizeLimits (980, 620, 1800, 900);
    setSize (kBaseW, kBaseH);

    // Header strip from SurgeUI: the title opens About, the actions are the
    // library's square buttons on the canonical slots.
    header.setTitle ("Discord Memory");
    header.setSubtitle ("chord memory for function keys");
    header.setLogoImage (makeMandalaImage());
    header.onTitleClick = [this] { toggleAbout(); };

    addAndMakeVisible (header);

    addAndMakeVisible (keyboard);
    addAndMakeVisible (slotList);
    slotList.onConfirmRequest = [this] (int, const juce::String& t, const juce::String& m,
                                        std::function<void (bool)> cb)
    {
        confirm (t, m, "Remove", "Keep", std::move (cb));
    };

    keyboard.confirmRemove = [this] (int note)
    {
        if (processor.slots.getChord (note).isEmpty())
            return true;                     // nothing worth keeping

        confirm ("Unmark functional key?",
                 "Slot " + dm::noteName (note) + " holds a chord.\n"
                 "Removing the key also clears that chord.",
                 "Remove", "Keep",
                 [this, note] (bool ok)
                 {
                     if (! ok) return;
                     processor.slots.clearChord (note);
                     processor.slots.setFunctional (note, false);
                     slotList.refresh();
                     keyboard.repaint();
                     repaint();
                 });
        return false;
    };

    helpButton.setButtonText ("?");
    helpButton.setTooltip ("Step-by-step guide");
    helpButton.onClick = [this] { showHelp(); };
    addAndMakeVisible (helpButton);

    diceButton.setTooltip (surge::DiceButton::tooltip);
    diceButton.onClick = [this] { rollRandom(); };
    // Right click in the library's dice means "undo the last roll" only for the
    // face; the plugin calls roll() itself after it changed a slot.
    diceButton.onCancel = [] {};
    addAndMakeVisible (diceButton);

    // "Clear all" is the canonical reset action, so it takes the reset slot.
    clearButton.setButtonText (juce::String::fromUTF8 ("\xe2\x86\xba"));
    clearButton.setTooltip ("Clear every chord and every F-key mark");
    clearButton.onClick = [this] { clearAll(); };
    addAndMakeVisible (clearButton);

    addAndMakeVisible (editToggle);
    editToggle.setButtonText ({});
    editToggle.setTooltip ("Edit mode: hold an F-key and play a chord to store it");
    editToggle.onClick = [this]
    {
        if (auto* param = processor.apvts.getParameter (ids::editMode))
            param->setValueNotifyingHost (editToggle.getToggleState() ? 1.0f : 0.0f);
        updateModeState();
    };
    addAndMakeVisible (editLabel);
    editLabel.setInterceptsMouseClicks (false, false);
    editLabel.setFont (uiFont (13.0f));
    editLabel.setJustificationType (juce::Justification::centredLeft);
    editLabel.setText ("Record chords", juce::dontSendNotification);

    // The switch moved out of the header into the plate: it changes what the
    // keyboard does, so it belongs with the other rules, not next to Help.
    addAndMakeVisible (editCaption);
    editCaption.setFont (uiFont (11.0f));
    editCaption.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (editNote);
    editNote.setFont (uiFont (11.5f));
    editNote.setColour (juce::Label::textColourId, tmTheme::text().withMultipliedAlpha (0.78f));
    editNote.setJustificationType (juce::Justification::topLeft);
    editNote.setText ("On: hold an F-key and play to record it.",
                     juce::dontSendNotification);

    addAndMakeVisible (octaveDown);
    addAndMakeVisible (octaveUp);
    octaveDown.setTooltip ("Octave down");
    octaveUp.setTooltip ("Octave up");
    octaveDown.onClick = [this] { shiftOctave (-12); };
    octaveUp.onClick   = [this] { shiftOctave ( 12); };

    addAndMakeVisible (octaveLabel);
    octaveLabel.setFont (serifFont (14.0f, false));
    octaveLabel.setJustificationType (juce::Justification::centred);

    addAndMakeVisible (polyCaption);
    polyCaption.setFont (uiFont (11.0f));
    polyCaption.setJustificationType (juce::Justification::centredLeft);

    addAndMakeVisible (polyToggle);
    polyToggle.setButtonText ({});
    polyToggle.setTooltip ("Allow several notes at once; each becomes its own chord");
    addAndMakeVisible (polyLabel);
    polyLabel.setInterceptsMouseClicks (false, false);
    polyLabel.setFont (uiFont (13.0f));
    polyLabel.setText ("Several notes at once", juce::dontSendNotification);
    polyNote.setFont (uiFont (11.5f));
    polyNote.setColour (juce::Label::textColourId, tmTheme::text().withMultipliedAlpha (0.78f));
    polyNote.setJustificationType (juce::Justification::topLeft);
    polyNote.setText ("On: each note becomes its own chord.\n"
                      "Off: a new note cuts the old one.",
                      juce::dontSendNotification);
    addAndMakeVisible (polyNote);

    releaseNote.setFont (uiFont (11.5f));
    releaseNote.setColour (juce::Label::textColourId, tmTheme::text().withMultipliedAlpha (0.78f));
    releaseNote.setJustificationType (juce::Justification::topLeft);
    releaseNote.setText ("Latch: holds until the note goes up.\n"
                         "Fallback: upper voices stop.\n"
                         "Silence: stops on key release.",
                         juce::dontSendNotification);
    addAndMakeVisible (releaseNote);
    if (auto* pp = processor.apvts.getParameter (ids::polyphonic))
        polyToggle.setToggleState (pp->getValue() > 0.5f, juce::dontSendNotification);
    polyToggle.onClick = [this]
    {
        if (auto* param = processor.apvts.getParameter (ids::polyphonic))
            param->setValueNotifyingHost (polyToggle.getToggleState() ? 1.0f : 0.0f);
    };

    addAndMakeVisible (releaseCaption);
    releaseCaption.setFont (uiFont (11.0f));
    releaseCaption.setJustificationType (juce::Justification::centredLeft);

    addAndMakeVisible (releaseBox);
    for (int i = 0; i < releaseModeLabels().size(); ++i)
        releaseBox.addItem (releaseModeLabels()[i], i + 1);
    releaseBox.setTooltip ("What happens to a held note when its F-key goes up");
    if (auto* rp = processor.apvts.getParameter (ids::releaseMode))
        releaseBox.setSelectedId (juce::roundToInt (rp->getValue() * 2.0f) + 1, juce::dontSendNotification);
    releaseBox.onChange = [this]
    {
        if (auto* param = processor.apvts.getParameter (ids::releaseMode))
        {
            const float v = (float) (releaseBox.getSelectedId() - 1) / 2.0f;
            param->setValueNotifyingHost (param->convertTo0to1 (param->convertFrom0to1 (v)));
        }
    };

    addAndMakeVisible (slotCaption);
    slotCaption.setFont (uiFont (11.0f));
    slotCaption.setJustificationType (juce::Justification::centredLeft);
    slotCaption.setInterceptsMouseClicks (false, false);

    addAndMakeVisible (slotBox);
    for (int i = 0; i < slotModeLabels().size(); ++i)
        slotBox.addItem (slotModeLabels()[i], i + 1);
    slotBox.setTooltip ("Hold: the slot is active only while the F-key is down.\n"
                        "Toggle: one press selects the slot and it stays active until another F-key is pressed.");
    if (auto* sp = processor.apvts.getParameter (ids::slotMode))
        slotBox.setSelectedId (juce::roundToInt (sp->getValue()) + 1, juce::dontSendNotification);
    slotBox.onChange = [this]
    {
        if (auto* param = processor.apvts.getParameter (ids::slotMode))
        {
            const float v = (float) (slotBox.getSelectedId() - 1);
            param->setValueNotifyingHost (param->convertTo0to1 (param->convertFrom0to1 (v)));
        }
    };

    slotNote.setFont (uiFont (11.5f));
    slotNote.setColour (juce::Label::textColourId, tmTheme::text().withMultipliedAlpha (0.78f));
    slotNote.setJustificationType (juce::Justification::topLeft);
    slotNote.setText ("Hold: active while the key is down.\n"
                      "Toggle: one press, then latched.",
                      juce::dontSendNotification);
    addAndMakeVisible (slotNote);

    addAndMakeVisible (hintLabel);
    hintLabel.setInterceptsMouseClicks (false, false);
    hintLabel.setFont (uiFont (12.0f));
    hintLabel.setJustificationType (juce::Justification::centredLeft);

    addChildComponent (confirmCard);
    confirmCard.onClose = [this]
    {
        confirmCard.setVisible (false);
        confirmCard.backdrop().setVisible (false);
        confirmCard.cancelPending();
    };

    // A preset here is a set of chords on C3/D3/E3, not a mode: the modes are
    // three switches in SETTINGS, and a preset that only flipped them would
    // take a slot in the bar and change nothing you can hear. The parameters
    // travel with the set so it always sounds the same.
    presets = std::make_unique<surge::PresetManager> (processor.apvts, "DiscordMemory");
    presets->setFactoryPresets ({
        { "Triads",       { { ids::polyphonic, 1.0f }, { ids::releaseMode, 0.0f },
                            { ids::slotMode, 1.0f } } },
        { "Minor triads", { { ids::polyphonic, 1.0f }, { ids::releaseMode, 0.0f },
                            { ids::slotMode, 1.0f } } },
        { "Sevenths",     { { ids::polyphonic, 1.0f }, { ids::releaseMode, 0.0f },
                            { ids::slotMode, 1.0f } } },
        { "Power chords", { { ids::polyphonic, 1.0f }, { ids::releaseMode, 0.0f },
                            { ids::slotMode, 1.0f } } } });

    presetBar = std::make_unique<surge::PresetBar> (*presets);
    presetBar->setShowSaveExport (false);     // save and export live on the card
    addAndMakeVisible (*presetBar);
    presetBar->onNameClicked = [this]
    {
        if (presetCard == nullptr)
        {
            presetCard = std::make_unique<surge::PresetCard> (*presets);
            presetCard->onClose = [this] { presetCard->setVisible (false); };
            presetCard->onPresetChosen = [this] (int)
            {
                presetCard->setVisible (false);
                presetBar->refresh();
                updateModeState();
            };
            addChildComponent (*presetCard);
        }
        presetCard->refresh();
        presetCard->showIn (*this, 520, 190);
        presetCard->toFront (true);
    };

    lastPresetIndex = presets->getCurrent();

    addChildComponent (editVeil);
    editVeil.setInterceptsMouseClicks (false, false);

    addChildComponent (helpCard);
    helpCard.onClose = [this] { helpCard.setVisible (false); };

    // Canonical slots, right to left: help, dice, reset. The header places
    // the buttons itself, so no manual geometry and no custom plates.
    header.addAction (surge::HIG::Action::help,  helpButton);
    header.addAction (surge::HIG::Action::dice,  diceButton);
    header.addAction (surge::HIG::Action::reset, clearButton);

    processor.apvts.state.addListener (this);
    refreshColours();
    updateModeState();
    refreshOctaveLabel();
    startTimerHz (30);
}

DiscordMemoryEditor::~DiscordMemoryEditor()
{
    processor.apvts.state.removeListener (this);
    setLookAndFeel (nullptr);
}

// -----------------------------------------------------------------------------
void DiscordMemoryEditor::valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&)
{
    updateModeState();
}

void DiscordMemoryEditor::refreshColours()
{
    lnf.applyTheme (surge::ThemeManager::get().getTheme());

    editToggle.setColour (juce::ToggleButton::tickColourId, tmTheme::tremColour());
    polyToggle.setColour (juce::ToggleButton::tickColourId, tmTheme::panColour());

    for (auto* l : { &editLabel, &polyLabel, &polyCaption, &releaseCaption,
                     &slotCaption, &octaveLabel })
        l->setColour (juce::Label::textColourId, tmTheme::textDim().brighter (0.35f));

    octaveLabel.setColour (juce::Label::textColourId, tmTheme::text());

    hintLabel.setColour (juce::Label::textColourId, tmTheme::text().withMultipliedAlpha (0.85f));
    repaint();
}

void DiscordMemoryEditor::updateModeState()
{
    const bool edit = processor.apvts.getRawParameterValue (ids::editMode)->load() > 0.5f;
    editToggle.setToggleState (edit, juce::dontSendNotification);

    if (auto* rp = processor.apvts.getRawParameterValue (ids::releaseMode))
    {
        const int id = juce::jlimit (0, 2, juce::roundToInt (rp->load())) + 1;
        if (releaseBox.getSelectedId() != id)
            releaseBox.setSelectedId (id, juce::dontSendNotification);
    }

    if (auto* sp = processor.apvts.getRawParameterValue (ids::slotMode))
    {
        const int id = juce::jlimit (0, 1, juce::roundToInt (sp->load())) + 1;
        if (slotBox.getSelectedId() != id)
            slotBox.setSelectedId (id, juce::dontSendNotification);
    }

    if (auto* pp = processor.apvts.getRawParameterValue (ids::polyphonic))
    {
        const bool on = pp->load() > 0.5f;
        if (polyToggle.getToggleState() != on)
            polyToggle.setToggleState (on, juce::dontSendNotification);
    }

    if (editVeil.isVisible() != edit)
    {
        editVeil.setVisible (edit);
        if (edit) editVeil.toFront (false);
    }

    editCaption.setColour (juce::Label::textColourId,
                           edit ? tmTheme::warn() : tmTheme::textDim().brighter (0.35f));
    editLabel.setColour (juce::Label::textColourId, edit ? tmTheme::warn() : tmTheme::textDim());

    // The F-key rule is written once, under the keyboard. The status line only
    // speaks when it has something to report: it used to repeat that same rule
    // for the whole session.
    // The rule is written once, under the keyboard; the status line only
    // speaks when it has something to report.
    if (edit)
        hintLabel.setText ("EDIT: hold an F-key and play a chord to store it",
                           juce::dontSendNotification);
    else if (hintLabel.getText().startsWith ("EDIT:"))
        hintLabel.setText ({}, juce::dontSendNotification);
    hintLabel.setColour (juce::Label::textColourId, edit ? tmTheme::warn().brighter (0.25f)
                                                             : tmTheme::text().withMultipliedAlpha (0.85f));

    repaint();
}

// -----------------------------------------------------------------------------
void DiscordMemoryEditor::shiftOctave (int delta)
{
    setVisibleLowest (keyboard.getLowestKey() + delta);
}

void DiscordMemoryEditor::setVisibleLowest (int note)
{
    keyboard.setLowestKey (note);
    refreshOctaveLabel();
    repaint();
}

void DiscordMemoryEditor::refreshOctaveLabel()
{
    const int low = keyboard.getLowestKey();
    const int high = juce::jmin (127, low + dm::kVisibleKeys - 1);
    octaveLabel.setText (dm::noteName (low) + " – " + dm::noteName (high),
                         juce::dontSendNotification);
    octaveDown.setEnabled (low > dm::kMinLowestKey);
    octaveUp.setEnabled (low < dm::kMaxLowestKey);
}

// -----------------------------------------------------------------------------
void DiscordMemoryEditor::rollRandom()
{
    if (! processor.isEditMode())
    {
        hintLabel.setText ("Dice works in Edit mode: hold an F-key, then press it",
                           juce::dontSendNotification);
        hintLabel.setColour (juce::Label::textColourId, tmTheme::warn());
        return;
    }

    const int activeSlot = processor.viewActiveSlot.load();
    int target = activeSlot >= 0 ? activeSlot : slotList.getSelected();
    if (target < 0 || ! processor.slots.isFunctional (target))
    {
        hintLabel.setText ("Select a slot in the list, or hold an F-key",
                           juce::dontSendNotification);
        hintLabel.setColour (juce::Label::textColourId, tmTheme::warn());
        return;
    }

    auto& rnd = juce::Random::getSystemRandom();
    const int count = 3 + rnd.nextInt (2);
    const int span  = rnd.nextBool() ? 12 : 24;
    const int centre = juce::jlimit (24, 96, target);

    dm::Chord c;
    std::array<int, 4> pitch {};
    int used = 0, guard = 0;

    while (used < count && guard++ < 400)
    {
        const int n = juce::jlimit (0, 127, centre + rnd.nextInt (span + 1) - span / 2);
        bool dup = false;
        for (int i = 0; i < used; ++i) if (pitch[(size_t) i] == n) dup = true;
        if (dup || processor.slots.isFunctional (n)) continue;
        pitch[(size_t) used++] = n;
    }
    if (used < 2) return;

    std::sort (pitch.begin(), pitch.begin() + used);
    for (int i = 0; i < used; ++i)
    {
        c.interval[(size_t) i] = (int8_t) (pitch[(size_t) i] - pitch[0]);
        c.velocity[(size_t) i] = 1.0f;
    }
    c.count = used;

    processor.slots.setChord (target, c);
    slotList.setSelected (target);
    slotList.refresh();
    diceButton.roll();
    hintLabel.setColour (juce::Label::textColourId, tmTheme::textDim());
    hintLabel.setText ("Random " + juce::String (used) + "-note chord stored in slot "
                           + dm::noteName (target), juce::dontSendNotification);
}

void DiscordMemoryEditor::clearAll()
{
    int filled = 0;
    for (int k = 0; k < 128; ++k)
        if (processor.slots.isFunctional (k) && ! processor.slots.getChord (k).isEmpty()) ++filled;

    int marked = processor.slots.countFunctional();

    confirm ("Clear everything?",
             "All " + juce::String (filled) + " stored chord(s) and all "
             + juce::String (marked) + " functional key(s) will be erased.\n"
             "The keyboard returns to a plain state.",
             "Clear all", "Cancel",
             [this] (bool ok)
             {
                 if (! ok) return;
                 processor.slots.clearAllChords();
                 processor.slots.clearAllFunctional();
                 slotList.setSelected (-1);
                 slotList.refresh();
                 keyboard.repaint();
                 repaint();
             });
}

// -----------------------------------------------------------------------------
void DiscordMemoryEditor::timerCallback()
{
    // A preset here also stands for a set of chords. The preset classes keep
    // their own bookkeeping, so the set is written when the current preset
    // changes rather than by replacing their callbacks.
    if (presets != nullptr)
    {
        const int current = presets->getCurrent();
        if (current != lastPresetIndex)
        {
            lastPresetIndex = current;
            applyChordPreset (current);

            // A preset carries the sound, never the recording state.
            if (auto* p = processor.apvts.getParameter (ids::editMode))
                if (p->getValue() > 0.5f)
                {
                    p->beginChangeGesture();
                    p->setValueNotifyingHost (0.0f);
                    p->endChangeGesture();
                }
        }
    }

    const int activeSlot = processor.viewActiveSlot.load();
    const int recordSlot = processor.viewRecordSlot.load();

    if (activeSlot != lastActiveSlot || recordSlot != lastRecordSlot)
    {
        lastActiveSlot = activeSlot;
        lastRecordSlot = recordSlot;
        slotList.repaint();
    }

    if (processor.slots.revision() != lastBankRevision)
    {
        lastBankRevision = processor.slots.revision();
        slotList.refresh();
        keyboard.repaint();
    }

    keyboard.repaint();
}

// -----------------------------------------------------------------------------
void DiscordMemoryEditor::paint (juce::Graphics& g)
{
    const bool edit = processor.isEditMode();

    g.fillAll (tmTheme::bg());

    // Edit mode: the whole plate is washed in red, not just the frame.
    if (edit)
    {
        g.setColour (tmTheme::warn().withAlpha (0.13f));
        g.fillAll();
    }

    // The header strip is drawn by surge::SurgeHeader, which owns the title,
    // the logo and the rule, so nothing here repeats it.

    // Every plate is expanded by the same amount, so the lower two always
    // look the same size even though one is narrower.
    tmTheme::paintPlate (g, keyboardArea.toFloat().expanded (6.0f), 9.0f);
    tmTheme::paintPlate (g, listArea.toFloat().expanded (6.0f), 9.0f);
    tmTheme::paintPlate (g, settingsArea.toFloat().expanded (6.0f), 9.0f);

    g.setColour (tmTheme::textDim().brighter (0.40f));
    g.setFont (uiFont (11.0f));
    g.drawText ("SETTINGS", settingsArea.getX() + 8, settingsArea.getY() + 3,
                settingsArea.getWidth() - 16, 13, juce::Justification::topLeft, true);

    if (edit)
    {
        g.setColour (tmTheme::warn().withAlpha (0.55f));
        g.drawRoundedRectangle (keyboardArea.toFloat().expanded (6.0f), 9.0f, 1.5f);
        g.setColour (tmTheme::warn().withAlpha (0.75f));
        g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (2.0f), 10.0f, 2.0f);
    }

    g.setColour (tmTheme::text().withMultipliedAlpha (0.80f));
    g.setFont (uiFont (12.0f));
    g.drawText ("Right-click a key to mark it as an F-key " + dot() + "  left-click a key to play / record",
                keyboardArea.getX() + 6, keyboardArea.getY() + 3,
                keyboardArea.getWidth() - 220, 15,
                juce::Justification::topLeft, true);

    g.setColour (tmTheme::textDim().brighter (0.40f));
    g.setFont (uiFont (11.0f));
    g.drawText ("SAVED SLOTS  " + dot() + "  double-click a chord to type it",
                listArea.getX() + 8, listArea.getY() + 3,
                listArea.getWidth() - 16, 14,
                juce::Justification::topLeft, true);
}

void DiscordMemoryEditor::resized()
{
    auto area = getLocalBounds();

    // Header: the canonical strip, title left, actions right, presets between.
    headerArea = area.removeFromTop (surge::HIG::headerHeight);
    header.setBounds (headerArea);

    if (presetBar != nullptr)
    {
        const int leftmost = juce::jmin (helpButton.getX(),
                                         juce::jmin (diceButton.getX(), clearButton.getX()));
        const int barLeft  = header.titleRight() + 16;
        const int barRight = leftmost - 16;
        if (barRight > barLeft + 120)
            presetBar->setBounds (barLeft, headerArea.getCentreY() - 16,
                                  barRight - barLeft, 32);
        else
            presetBar->setBounds (barLeft, headerArea.getCentreY() - 16, 0, 32);
    }

    auto body = area.reduced (14, 12);

    // The keyboard spans the full width, so the keys get a real piano shape:
    // a white key is roughly six times longer than it is wide.
    const float whiteW = (float) juce::jmax (260, body.getWidth() - 8) / 52.0f;
    const int keyH = juce::jlimit (86, 152, juce::roundToInt (whiteW * 6.2f));

    keyboardArea = body.removeFromTop (18 + keyH);
    body.removeFromTop (14);

    // Both lower plates end on the same line, so one never looks smaller.
    settingsArea = body.removeFromLeft (juce::jmax (300, body.getWidth() * 2 / 5));
    body.removeFromLeft (14);
    listArea = body;

    keyboard.setBounds (keyboardArea.withTrimmedTop (18));

    // Octave controls sit at the right of the keyboard caption line.
    {
        auto row = juce::Rectangle<int> (keyboardArea.getX(), keyboardArea.getY(),
                                         keyboardArea.getWidth(), 16);
        octaveUp.setBounds (row.removeFromRight (24));
        row.removeFromRight (4);
        octaveLabel.setBounds (row.removeFromRight (112));
        row.removeFromRight (4);
        octaveDown.setBounds (row.removeFromRight (24));
    }

    slotList.setBounds (listArea.withTrimmedTop (18));

    // Settings plate under the keyboard: control and its explanation next to it.
    {
        auto s = settingsArea.reduced (14, 10);
        s.removeFromTop (12);          // caption strip drawn in paint()

        // EDIT MODE first: it decides what the keyboard does, the rest tune
        // how a stored chord behaves.
        editCaption.setBounds (s.removeFromTop (14));
        s.removeFromTop (2);
        auto editRow = s.removeFromTop (24);
        editToggle.setBounds (editRow.removeFromLeft (46).withSizeKeepingCentre (44, 22));
        editRow.removeFromLeft (8);
        editLabel.setBounds (editRow);
        s.removeFromTop (2);
        editNote.setBounds (s.removeFromTop (16));

        s.removeFromTop (6);

        polyCaption.setBounds (s.removeFromTop (14));
        s.removeFromTop (2);
        auto polyRow = s.removeFromTop (24);
        polyToggle.setBounds (polyRow.removeFromLeft (46).withSizeKeepingCentre (44, 22));
        polyRow.removeFromLeft (8);
        polyLabel.setBounds (polyRow);
        s.removeFromTop (2);
        polyNote.setBounds (s.removeFromTop (30));

        s.removeFromTop (6);

        releaseCaption.setBounds (s.removeFromTop (14));
        s.removeFromTop (2);
        releaseBox.setBounds (s.removeFromTop (24).withWidth (juce::jmax (150, s.getWidth() - 10)));
        s.removeFromTop (2);
        releaseNote.setBounds (s.removeFromTop (40));

        s.removeFromTop (6);

        slotCaption.setBounds (s.removeFromTop (14));
        s.removeFromTop (2);
        slotBox.setBounds (s.removeFromTop (24).withWidth (juce::jmax (150, s.getWidth() - 10)));
        s.removeFromTop (2);
        slotNote.setBounds (s.removeFromTop (40));

        // Status line in the flow, not pinned over the last explanation: the
        // pinned copy used to be drawn on top of "Slot selection".
        s.removeFromTop (6);
        hintLabel.setBounds (s.removeFromTop (16));
    }

    editVeil.setBounds (headerArea);

    // Cards are placed by showIn() when they open; nothing to size here.
}

void DiscordMemoryEditor::showHelp()
{
    if (aboutCard != nullptr) aboutCard->setVisible (false);
    confirmCard.setVisible (false);
    confirmCard.backdrop().setVisible (false);
    helpCard.showIn (*this, 560, 300);
}

void DiscordMemoryEditor::confirm (const juce::String& title, const juce::String& message,
                                   const juce::String& ok, const juce::String& cancel,
                                   std::function<void (bool)> cb)
{
    if (aboutCard != nullptr) aboutCard->setVisible (false);
    helpCard.setVisible (false);
    confirmCard.ask (title, message, ok, cancel, std::move (cb));
}

bool DiscordMemoryEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (confirmCard.isVisible())
        {
            confirmCard.setVisible (false);
            confirmCard.backdrop().setVisible (false);
            confirmCard.cancelPending();
            return true;
        }
        if (presetCard != nullptr && presetCard->isVisible())
        {
            presetCard->setVisible (false);
            return true;
        }
        if (helpCard.isVisible())      { helpCard.setVisible (false); return true; }
        if (aboutCard != nullptr && aboutCard->isVisible())
        {
            aboutCard->setVisible (false);
            return true;
        }
    }
    if (key == juce::KeyPress::leftKey)  { shiftOctave (-12); return true; }
    if (key == juce::KeyPress::rightKey) { shiftOctave ( 12); return true; }
    return false;
}

// =============================================================================
//  Keyboard: SurgeUI's piano, wired to the processor.
// =============================================================================


int DiscordMemoryEditor::Keys::whiteCount() const
{
    int n = 0;
    const int low = getLowestKey();
    for (int i = 0; i < dm::kVisibleKeys; ++i)
        if (! dm::isBlackKey (low + i)) ++n;
    return n;
}

int DiscordMemoryEditor::Keys::whiteIndex (int note) const
{
    const int low = getLowestKey();
    int idx = 0;
    for (int i = low; i < note && i < low + dm::kVisibleKeys; ++i)
        if (! dm::isBlackKey (i)) ++idx;
    return idx;
}

float DiscordMemoryEditor::Keys::whiteW() const
{
    // The plate is filled edge to edge: 52 white keys across the full width.
    return (float) juce::jmax (1, getWidth()) / (float) juce::jmax (1, whiteCount());
}

int DiscordMemoryEditor::Keys::noteAt (juce::Point<float> p) const
{
    if (getWidth() <= 0) return -1;

    const int low = getLowestKey();

    // Black keys first: they sit on top and steal the click from the white key.
    for (int i = 0; i < dm::kVisibleKeys; ++i)
    {
        const int n = low + i;
        if (dm::isBlackKey (n) && blackRect (n).contains (p))
            return n;
    }

    const float w = whiteW();
    const int wi = juce::jlimit (0, juce::jmax (0, whiteCount() - 1), (int) (p.x / w));

    int seen = 0;
    for (int i = 0; i < dm::kVisibleKeys; ++i)
    {
        const int n = low + i;
        if (dm::isBlackKey (n)) continue;
        if (seen++ == wi) return n;
    }
    return -1;
}

juce::Rectangle<float> DiscordMemoryEditor::Keys::whiteRect (int note) const
{
    const float w = whiteW();
    return { whiteIndex (note) * w, 0.0f, w - 1.0f, (float) getHeight() };
}

juce::Rectangle<float> DiscordMemoryEditor::Keys::blackRect (int note) const
{
    const float w = whiteW();
    const float bw = w * 0.60f, bh = (float) getHeight() * 0.62f;

    int leftWhite = 0;
    const int low = getLowestKey();
    for (int i = low; i < note; ++i)
        if (! dm::isBlackKey (i)) ++leftWhite;

    return { leftWhite * w - bw * 0.5f, 0.0f, bw, bh };
}

void DiscordMemoryEditor::Keys::paint (juce::Graphics& g)
{
    if (getWidth() <= 0 || getHeight() <= 0) return;

    g.fillAll (tmTheme::metalLo().withAlpha (0.25f));

    // Two passes: white keys first, then black ones on top.
    for (int pass = 0; pass < 2; ++pass)
    {
        const int low = getLowestKey();
        for (int i = 0; i < dm::kVisibleKeys; ++i)
        {
            const int n = low + i;
            const bool black = dm::isBlackKey (n);
            if ((pass == 0) == black) continue;

            const auto st   = keyState ? keyState (n) : surge::PianoKeyboard::KeyState {};
            const bool isF  = isMarked && isMarked (n);
            const auto r    = black ? blackRect (n) : whiteRect (n);

            juce::Colour base = black
                ? tmTheme::bg().interpolatedWith (tmTheme::panelHi(), st.held ? 0.35f : 0.62f)
                : (st.held ? tmTheme::active().keyWhite.darker (0.22f) : tmTheme::active().keyWhite);

            if (isF)         base = st.active ? tmTheme::tremColour().darker (black ? 0.30f : 0.05f)
                                              : tmTheme::tremColour().darker (black ? 0.58f : 0.10f);
            if (st.sounding) base = isF ? tmTheme::tremColour()
                                        : tmTheme::panColour().darker (black ? 0.40f : 0.10f);
            if (st.recorded) base = tmTheme::warn().darker (black ? 0.25f : 0.05f);

            juce::ColourGradient gr (base.brighter (black ? 0.05f : 0.0f), r.getX(), r.getY(),
                                     base.darker (black ? 0.22f : 0.16f), r.getX(), r.getBottom(), false);
            g.setGradientFill (gr);
            g.fillRect (r);

            if (black)
            {
                g.setColour (isF ? tmTheme::tremColour().withAlpha (0.9f)
                                 : tmTheme::metalHi().withAlpha (0.16f));
                g.drawRect (r.reduced (0.5f), 1.0f);
            }
            else
            {
                g.setColour (tmTheme::metalLo().withAlpha (0.60f));
                g.drawVerticalLine (juce::roundToInt (r.getRight()), r.getY(), r.getBottom());

                if (n % 12 == 0)
                {
                    g.setColour ((isF || st.sounding) ? tmTheme::bg().withAlpha (0.85f)
                                                      : tmTheme::panelHi().withAlpha (0.80f));
                    g.setFont (uiFont (9.0f));
                    g.drawText (dm::noteName (n), r.withTrimmedBottom (2.0f).removeFromBottom (11.0f),
                                juce::Justification::centred, false);
                }
            }

            if (st.recorded)
            {
                g.setColour (tmTheme::warn());
                g.fillRect (r.withHeight (3.0f));
            }
        }
    }
}

DiscordMemoryEditor::Keyboard::Keyboard (DiscordMemoryProcessor& p) : proc (p)
{
    addAndMakeVisible (keys);
    keys.setBounds (getLocalBounds());
    keys.setVisibleKeys (dm::kVisibleKeys);
    keys.setLowestKey (dm::kDefaultLowestKey);

    keys.setInterceptsMouseClicks (true, false);

    keys.onNotePlayed = [this] (int note, bool on)
    {
        if (on) proc.uiNoteOn (note, 0.8f);
        else    proc.uiNoteOff (note);
    };

    keys.onKeyMarked = [this] (int note) { toggleFunctional (note); };

    keys.isMarked = [this] (int note) { return proc.slots.isFunctional (note); };

    // Everything the plugin used to paint by hand lives in the per-key state:
    // held keys, the output chord, the chord being recorded and the slot key.
    keys.keyState = [this] (int note)
    {
        auto st = stateFor (note);
        return st;
    };
}

void DiscordMemoryEditor::Keyboard::resized()
{
    keys.setBounds (getLocalBounds());
    keys.toFront (false);
}

void DiscordMemoryEditor::Keyboard::setLowestKey (int note)
{
    keys.setLowestKey (juce::jlimit (dm::kMinLowestKey, dm::kMaxLowestKey, note));
}

int DiscordMemoryEditor::Keyboard::getLowestKey() const
{
    return keys.getLowestKey();
}

surge::PianoKeyboard::KeyState DiscordMemoryEditor::Keyboard::stateFor (int note) const
{
    surge::PianoKeyboard::KeyState st;

    auto bit = [] (uint64_t lo, uint64_t hi, int n)
    {
        const auto m = (n < 64) ? lo : hi;
        return ((m >> (n & 63)) & 1u) != 0;
    };

    st.held     = bit (proc.viewHeld[0].load(),   proc.viewHeld[1].load(),   note);
    st.sounding = bit (proc.viewOutput[0].load(), proc.viewOutput[1].load(), note);
    st.recorded = bit (proc.viewRecord[0].load(), proc.viewRecord[1].load(),
                       note) || note == proc.viewRecordSlot.load();
    st.active   = (note == proc.viewActiveSlot.load());
    return st;
}

void DiscordMemoryEditor::Keyboard::toggleFunctional (int note)
{
    if (note < 0) return;

    if (proc.slots.isFunctional (note))
    {
        // Removing a mark as easily as it was made is what gets accidental.
        if (confirmRemove && ! confirmRemove (note))
            return;
        proc.slots.setFunctional (note, false);
    }
    else
    {
        proc.slots.setFunctional (note, true);
    }
    keys.repaint();
}

// =============================================================================
//  SlotList
// =============================================================================
DiscordMemoryEditor::SlotList::SlotList (DiscordMemoryProcessor& p) : proc (p)
{
    addAndMakeVisible (viewport);
    viewport.setViewedComponent (&rowHolder, false);
    viewport.setScrollBarsShown (true, false);
    rowHolder.setInterceptsMouseClicks (false, true);

    // Clicks land on the viewport and on the row labels, never on this
    // component itself, so the list listens to the whole subtree. Without it
    // a row could only be selected by pressing its F-key.
    viewport.addMouseListener (this, true);
    rowHolder.onPaint = [this] (juce::Graphics& g) { paintRows (g); };
    rowHolder.onPaint = [this] (juce::Graphics& g) { paintRows (g); };

    viewport.setColour (juce::ScrollBar::thumbColourId, tmTheme::textDim().withAlpha (0.45f));
}

void DiscordMemoryEditor::SlotList::setSelected (int note)
{
    selected = note;
    rowHolder.repaint();
}

void DiscordMemoryEditor::SlotList::refresh()
{
    // Do not rebuild under an open text editor, it would cancel the edit.
    for (auto* r : rows)
        if (r->chordLabel.isBeingEdited() || r->noteLabel.isBeingEdited())
            return;

    rebuildRows();
    rowHolder.repaint();
}

void DiscordMemoryEditor::SlotList::rebuildRows()
{
    rowHolder.removeAllChildren();
    rows.clear();

    const auto snap = proc.slots.takeSnapshot();
    const int width = juce::jmax (60, viewport.getMaximumVisibleWidth());
    int y = 0;

    for (int n = 0; n < 128; ++n)
    {
        if (! snap.functional[(size_t) n]) continue;

        auto* row = rows.add (new Row());
        row->note = n;
        row->chord = snap.chords[(size_t) n];
        row->area = { 0, y, width, kRowH };

        row->noteLabel.setText (dm::noteName (n), juce::dontSendNotification);
        row->noteLabel.setFont (serifFont (15.0f, true));
        row->noteLabel.setColour (juce::Label::textColourId, tmTheme::text());
        row->noteLabel.setBorderSize ({ 0, 0, 0, 0 });
        // The row is selected by a click on it, so the labels must let the
        // press through to the list. They used to take it and nothing was
        // selected unless an F-key was pressed.
        row->noteLabel.setInterceptsMouseClicks (false, false);
        row->noteLabel.setBounds (6, y, 54, kRowH);

        row->chordLabel.setText (row->chord.isEmpty() ? juce::String ("empty")
                                                      : chordToText (row->chord),
                                 juce::dontSendNotification);
        row->chordLabel.setFont (uiFont (13.5f));
        row->chordLabel.setColour (juce::Label::textColourId,
                                   row->chord.isEmpty() ? tmTheme::textDim() : tmTheme::text());
        row->chordLabel.setBorderSize ({ 4, 0, 4, 0 });
        row->chordLabel.setEditable (false, true, false);
        row->chordLabel.setInterceptsMouseClicks (false, false);
        row->chordLabel.setTooltip ("Double-click to type the chord: intervals (0 4 7) "
                                    "or note names (C E G)");
        row->chordLabel.setBounds (60, y, width - 66, kRowH);

        const int slotNote = n;
        row->chordLabel.onTextChange = [this, slotNote, label = &row->chordLabel]
        {
            commitText (slotNote, label->getText());
        };

        rowHolder.addAndMakeVisible (row->noteLabel);
        rowHolder.addAndMakeVisible (row->chordLabel);

        y += kRowH;
    }

    rowHolder.setSize (width, juce::jmax (y, 1));
}

void DiscordMemoryEditor::SlotList::commitText (int note, const juce::String& text)
{
    dm::Chord c;
    if (text.trim().isEmpty() || text.trim().equalsIgnoreCase ("empty"))
    {
        proc.slots.clearChord (note);
    }
    else if (parseChordText (text, c))
    {
        proc.slots.setChord (note, c);
    }
    else
    {
        // Unreadable input: put the stored value back rather than guessing.
        refresh();
        return;
    }
    refresh();
    repaint();
}

void DiscordMemoryEditor::SlotList::showMenu (int note)
{
    juce::Component::SafePointer<SlotList> safe (this);

    juce::PopupMenu m;
    m.addItem (1, "Clear slot");
    m.addItem (2, "Remove functional key");
    m.addSeparator();
    m.addItem (3, "Edit chord as text");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
        [safe, note] (int result)
        {
            if (safe == nullptr) return;
            if (result == 1)
            {
                safe->proc.slots.clearChord (note);
                safe->refresh();
            }
            else if (result == 2)
            {
                if (safe->onConfirmRequest)
                    safe->onConfirmRequest (note,
                        "Remove functional key?",
                        "Slot " + dm::noteName (note) + " will be removed.",
                        [safe, note] (bool ok)
                        {
                            if (safe == nullptr || ! ok) return;
                            safe->proc.slots.clearChord (note);
                            safe->proc.slots.setFunctional (note, false);
                            safe->refresh();
                            safe->repaint();
                        });
            }
            else if (result == 3)
            {
                for (auto* r : safe->rows)
                    if (r->note == note)
                        r->chordLabel.showEditor();
            }
        });
}

void DiscordMemoryEditor::SlotList::mouseDown (const juce::MouseEvent& e)
{
    const auto pos = e.getEventRelativeTo (&rowHolder).position;

    for (auto* r : rows)
    {
        if (! r->area.toFloat().contains (pos)) continue;

        selected = r->note;
        rowHolder.repaint();

        // A row is a slot choice, not only a highlight: its note is pushed
        // through the same path as a key press, so the chord sounds, and the
        // note is left down so the choice holds until the next one.
        if (! e.mods.isPopupMenu())
        {
            if (clickedNote >= 0 && clickedNote != r->note)
                proc.uiNoteOff (clickedNote);

            if (clickedNote != r->note)
            {
                // The processor emits the chord and keeps it sounding; no
                // synthetic key press is needed.
                proc.activateSlotFromList (r->note);
                clickedNote = r->note;
            }
        }

        if (e.mods.isPopupMenu())
        {
            showMenu (r->note);
        }
        else if (e.getNumberOfClicks() >= 2)
        {
            // The chord row is edited in place; the label no longer receives
            // the double-click itself, so it is opened here.
            r->chordLabel.showEditor();
        }

        return;
    }
}

void DiscordMemoryEditor::SlotList::resized()
{
    viewport.setBounds (getLocalBounds());
    rebuildRows();
}

void DiscordMemoryEditor::SlotList::paint (juce::Graphics& g)
{
    // The viewport covers this component, so the rows are painted by
    // rowHolder (paintRows). Anything drawn here would be hidden behind it —
    // which is exactly why the selection was invisible.
    juce::ignoreUnused (g);
}

// Row backgrounds, the active slot, the recording slot and the selection, in
// the holder's own coordinates: no viewport offset to apply.
void DiscordMemoryEditor::SlotList::paintRows (juce::Graphics& g)
{
    if (rows.isEmpty())
    {
        g.setColour (tmTheme::textDim());
        g.setFont (uiFont (13.0f));
        g.drawFittedText ("No functional keys yet.\n\nRight-click a key on the keyboard "
                          "to mark it, then switch on EDIT and play a chord.",
                          rowHolder.getLocalBounds().reduced (14, 12),
                          juce::Justification::topLeft, 8);
        return;
    }

    const int active = proc.viewActiveSlot.load();
    const int recSlot = proc.viewRecordSlot.load();

    for (auto* r : rows)
    {
        const auto area = r->area;
        const bool isActive = r->note == active;
        const bool isRec    = r->note == recSlot;
        const bool isSel    = r->note == selected;

        if (isActive || isSel)
        {
            g.setColour ((isActive ? tmTheme::tremColour() : tmTheme::panColour()).withAlpha (0.15f));
            g.fillRoundedRectangle (area.toFloat().reduced (2.0f, 1.0f), 3.0f);
        }
        if (isRec)
        {
            g.setColour (tmTheme::warn().withAlpha (0.20f));
            g.fillRoundedRectangle (area.toFloat().reduced (2.0f, 1.0f), 3.0f);
            g.setColour (tmTheme::warn());
            g.fillEllipse ((float) area.getRight() - 12.0f,
                           (float) area.getCentreY() - 3.0f, 6.0f, 6.0f);
        }
    }
}

// =============================================================================
//  Buttons and About
// =============================================================================
void DiscordMemoryEditor::PlatedButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    // Same plate as every header button and the DICE: SurgeLookAndFeel's
    // buttonPlate(), radius 7 and the btn gradient. Only the caption differs.
    const auto t = surge::ThemeManager::get().getTheme();
    const auto b = surge::SurgeLookAndFeel::buttonPlate (*this);

    juce::ColourGradient bg (t.btn.brighter (over ? 0.18f : 0.05f), b.getX(), b.getY(),
                             t.btn.darker (down ? 0.35f : 0.10f), b.getX(), b.getBottom(), false);
    g.setGradientFill (bg);
    g.fillRoundedRectangle (b, 7.0f);
    g.setColour (t.stroke);
    g.drawRoundedRectangle (b, 7.0f, 1.0f);
    g.setColour (t.metalHi.withAlpha (0.08f));
    g.drawRoundedRectangle (b.reduced (1.5f), 6.0f, 1.0f);

    g.setColour (t.text.withMultipliedAlpha (over ? 1.0f : 0.88f));
    g.setFont (uiFont (12.0f));
    g.drawFittedText (text, b.toNearestInt(), juce::Justification::centred, 1, 0.9f);
}

void DiscordMemoryEditor::Veil::paint (juce::Graphics& g)
{
    // The header paints itself now, so the wash that used to be drawn in the
    // editor's paint() no longer reached it. This overlay restores the old
    // look: the strip tinted red from the top, the body wash stays where it
    // always was.
    const auto b = getLocalBounds();
    juce::ColourGradient gr (tmTheme::warn().withAlpha (0.30f), 0.0f, 0.0f,
                             tmTheme::warn().withAlpha (0.10f), 0.0f, (float) b.getBottom(),
                             false);
    g.setGradientFill (gr);
    g.fillRect (b);

    g.setColour (tmTheme::warn().withAlpha (0.55f));
    g.drawHorizontalLine (b.getBottom() - 1, 0.0f, (float) b.getWidth());
}

// A preset is a set of chords, one per F-key, written into the slot bank:
// presets that only flipped the three switches would all sound the same.
void DiscordMemoryEditor::applyChordPreset (int index)
{
    struct Set
    {
        const char* name;
        std::array<std::vector<int>, 3> chords;
    };

    static const std::array<Set, 4> sets {{
        { "Triads",       {{ std::vector<int> { 0, 4, 7 }, { 0, 3, 7 }, { 0, 3, 8 } }} },
        { "Minor triads", {{ std::vector<int> { 0, 3, 7 }, { 0, 4, 7 }, { 0, 3, 8 } }} },
        { "Sevenths",     {{ std::vector<int> { 0, 4, 7, 11 }, { 0, 3, 7, 10 }, { 0, 3, 6, 10 } }} },
        { "Power chords", {{ std::vector<int> { 0, 7 }, { 0, 5, 7 }, { 0, 7, 12 } }} }},
    };

    if (index < 0 || index >= (int) sets.size()) return;

    processor.slots.clearAllChords();
    processor.slots.clearAllFunctional();

    const int keys[3] { 48, 50, 52 };          // C3, D3, E3
    for (int k = 0; k < 3; ++k)
    {
        dm::Chord c;
        for (int iv : sets[(size_t) index].chords[(size_t) k])
            if (c.count < dm::kMaxChordNotes)
                c.interval[(size_t) c.count++] = (int8_t) iv;

        processor.slots.setFunctional (keys[k], true);
        processor.slots.setChord (keys[k], c);
    }

    slotList.setSelected (-1);
    slotList.refresh();
    keyboard.repaint();
    repaint();
}

DiscordMemoryEditor::IconButton::IconButton (const juce::String& name, const juce::String& g)
    : juce::Button (name), glyph (g)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void DiscordMemoryEditor::IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    const bool enabled = isEnabled();

    g.setColour (tmTheme::panelHi().withAlpha (down ? 0.95f : (over ? 0.85f : 0.55f)));
    g.fillRoundedRectangle (b, 3.0f);
    g.setColour (tmTheme::stroke().brighter (over && enabled ? 0.35f : 0.10f));
    g.drawRoundedRectangle (b, 3.0f, 1.0f);

    g.setColour ((enabled ? tmTheme::text() : tmTheme::textDim()).withAlpha (enabled ? 0.95f : 0.45f));
    g.setFont (serifFont (14.0f, true));
    g.drawText (glyph, b, juce::Justification::centred, false);
}



// =============================================================================
//  ConfirmCard — a modal question in the plugin palette.
// =============================================================================
DiscordMemoryEditor::ConfirmCard::ConfirmCard() : surge::CardOverlay ("Discord Memory confirm")
{
    shade.setInterceptsMouseClicks (true, false);
    shade.setVisible (false);
    addChildComponent (shade);

    titleLabel.setFont (serifFont (16.0f, true));
    titleLabel.setColour (juce::Label::textColourId, tmTheme::text());
    titleLabel.setBorderSize ({ 0, 0, 0, 0 });
    titleLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (titleLabel);

    messageLabel.setFont (uiFont (13.0f));
    messageLabel.setColour (juce::Label::textColourId, tmTheme::text().withMultipliedAlpha (0.9f));
    messageLabel.setJustificationType (juce::Justification::topLeft);
    messageLabel.setBorderSize ({ 0, 0, 0, 0 });
    messageLabel.setInterceptsMouseClicks (false, false);
    addAndMakeVisible (messageLabel);

    addAndMakeVisible (okButton);
    addAndMakeVisible (cancelButton);

    okButton.onClick = [this]
    {
        auto cb = callback;
        callback = {};
        setVisible (false);
        shade.setVisible (false);
        if (cb) cb (true);
    };
    cancelButton.onClick = [this]
    {
        auto cb = callback;
        callback = {};
        setVisible (false);
        shade.setVisible (false);
        if (cb) cb (false);
    };
}

void DiscordMemoryEditor::ConfirmCard::ask (const juce::String& title, const juce::String& message,
                                            const juce::String& ok, const juce::String& cancel,
                                            std::function<void (bool)> cb)
{
    titleLabel.setText (title, juce::dontSendNotification);
    messageLabel.setText (message, juce::dontSendNotification);
    callback = std::move (cb);

    okButton.setCaption (ok);
    cancelButton.setCaption (cancel);
    cancelButton.setVisible (cancel.isNotEmpty());

    // The shade is a sibling of the card, not its child: as a child it was
    // raised above the buttons in order to dim the editor, and every press
    // landed on it — the dialog looked alive and answered nothing.
    auto* parent = getParentComponent();
    if (parent == nullptr) return;

    parent->addAndMakeVisible (shade);
    shade.setBounds (parent->getLocalBounds());
    shade.toFront (false);          // above the editor, below the card
    showIn (*parent, 380, 170);     // showIn raises the card to the very top
}

void DiscordMemoryEditor::ConfirmCard::layoutContent (juce::Rectangle<int> area)
{
    area = area.reduced (4, 0);
    titleLabel.setBounds (area.removeFromTop (24));
    area.removeFromTop (6);
    messageLabel.setBounds (area.removeFromTop (54));

    auto buttons = area.removeFromBottom (30);
    cancelButton.setBounds (buttons.removeFromRight (96));
    buttons.removeFromRight (8);
    okButton.setBounds (buttons.removeFromRight (96));
}

void DiscordMemoryEditor::ConfirmCard::paintContent (juce::Graphics& g)
{
    // Confirmation is the one card that says "this cannot be undone".
    auto b = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (tmTheme::warn().withAlpha (0.85f));
    g.drawRoundedRectangle (b, surge::Defaults::cardCorner, 1.4f);
}

bool DiscordMemoryEditor::ConfirmCard::handleClick (const juce::Point<int>& p)
{
    // Clicks on the buttons are the only ones the card keeps for itself.
    return okButton.getBounds().contains (p)
        || (cancelButton.isVisible() && cancelButton.getBounds().contains (p));
}

// =============================================================================
//  HelpCard — the whole workflow in one plate.
// =============================================================================
DiscordMemoryEditor::HelpCard::HelpCard (DiscordMemoryProcessor&)
    : surge::CardOverlay ("Discord Memory help")
{
    body.setFont (uiFont (13.0f));
    body.setColour (juce::Label::textColourId, tmTheme::text().withMultipliedAlpha (0.94f));
    body.setJustificationType (juce::Justification::topLeft);
    body.setBorderSize ({ 0, 0, 0, 0 });
    body.setInterceptsMouseClicks (false, false);
    body.setText ("1.  Right-click a key: it becomes a functional key (F-key) and gets a slot.\n"
                  "2.  Switch on EDIT MODE (the plate turns red).\n"
                  "3.  Hold an F-key with the mouse and play the chord with left clicks.\n"
                  "4.  Release the F-key: the chord is stored in its slot.\n"
                  "5.  Switch EDIT MODE off. Hold any F-key and play any note:\n"
                  "      the note turns into that slot's chord.\n\n"
                  "Double-click a chord in the list to type it (0 4 7 or C E G).\n"
                  "Right-click a row for Clear / Remove.\n\n"
                  "SLOT SELECTION (Settings): Hold keeps a slot active only while its\n"
                  "F-key is down; Toggle selects it with one press, and it stays active\n"
                  "until another F-key is pressed.\n\n"
                  "DICE (the die button, top right): in EDIT mode it writes 3\u20134 random\n"
                  "notes within one or two octaves of the held F-key, or of the slot\n"
                  "selected in the list. Outside EDIT mode it does nothing.",
                  juce::dontSendNotification);
    addAndMakeVisible (body);
}

void DiscordMemoryEditor::HelpCard::paintContent (juce::Graphics& g)
{
    auto head = contentArea().removeFromTop (30);
    g.setColour (tmTheme::tremColour());
    g.setFont (serifFont (17.0f, true));
    g.drawText ("How to use Discord Memory", head, juce::Justification::centredLeft, false);

    g.setColour (tmTheme::textDim().brighter (0.35f));
    g.setFont (uiFont (11.0f));
    g.drawText ("click anywhere to close",
                getLocalBounds().reduced (18, 10).removeFromBottom (14),
                juce::Justification::centredRight, false);
}

void DiscordMemoryEditor::HelpCard::layoutContent (juce::Rectangle<int> area)
{
    area.removeFromTop (30);
    area.removeFromBottom (6);
    body.setBounds (area);
}

// About is the library card now: the plugin supplies its identity only, and
// version and framework are read from the build, so the number in the plate
// cannot drift from CMake the way a hand-written string did.
// The plugin's own mark, rendered once into an image for the header. The
// About card gets the same drawing through Info::brand, so one routine paints
// both and they cannot drift apart.
juce::Image DiscordMemoryEditor::makeMandalaImage()
{
    const int px = 128;
    juce::Image img (juce::Image::ARGB, px, px, true);
    juce::Graphics g (img);
    paintMandala (g, juce::Rectangle<float> (0.0f, 0.0f, (float) px, (float) px), 1.0f);
    return img;
}

void DiscordMemoryEditor::toggleAbout()
{
    if (aboutCard == nullptr)
    {
        surge::AboutCard::Info info;
        info.name         = "Discord Memory";
        info.tagline      = "Chord memory for function keys.";
        info.author       = "Eoin Gairleog aka Omega9";
        info.version      = JucePlugin_VersionString;

        // Info::brand is the library's hook for a plugin that draws its own
        // block: it gets the card's header area and paints mark and name
        // together, the same way the header does.
        info.brand = [] (juce::Graphics& g, juce::Rectangle<float> area)
        {
            const auto mark = area.removeFromLeft (area.getHeight());
            paintMandala (g, mark.reduced (2.0f), 1.0f);

            area.removeFromLeft (12.0f);
            g.setColour (tmTheme::text());
            g.setFont (serifFont (juce::jlimit (26.0f, 40.0f, area.getHeight() * 0.46f), true));
            g.drawText ("Discord Memory", area, juce::Justification::centredLeft, false);
        };

        info.website      = "https://omega9.web.app";
        info.websiteLabel = "omega9.web.app";

        aboutCard = std::make_unique<surge::AboutCard> (info);
        // Info carries the identity; the site is a link row, added through the
        // card's own API so it is clickable like every other link.
        if (info.website.isNotEmpty())
            aboutCard->addLink (info.websiteLabel.isNotEmpty() ? info.websiteLabel
                                                               : info.website,
                                info.website);
        aboutCard->onClose = [this] { aboutCard->setVisible (false); };
        addChildComponent (*aboutCard);
    }

    if (aboutCard->isVisible())
    {
        aboutCard->setVisible (false);
        return;
    }

    helpCard.setVisible (false);
    confirmCard.setVisible (false);
    confirmCard.backdrop().setVisible (false);

    aboutCard->showIn (*this, 460, aboutCard->preferredHeight());
    aboutCard->toFront (true);

}

