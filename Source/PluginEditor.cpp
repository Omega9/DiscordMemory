#include "PluginEditor.h"
#include <juce_graphics/juce_graphics.h>

using namespace dm;

namespace
{
constexpr int kHeaderH = 76;
constexpr int kListW   = 340;
constexpr int kBaseW   = 1180;
constexpr int kBaseH   = 584;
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

bool bitSet (uint64_t a, uint64_t b, int note) noexcept
{
    if (note < 0 || note > 127) return false;
    return note < 64 ? ((a >> note) & 1ull) != 0ull
                     : ((b >> (note - 64)) & 1ull) != 0ull;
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

juce::String chordNoteNames (int root, const dm::Chord& c)
{
    if (c.isEmpty()) return "empty";
    juce::StringArray parts;
    for (int i = 0; i < c.count; ++i)
        parts.add (dm::noteName (juce::jlimit (0, 127, root + (int) c.interval[(size_t) i])));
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
    setResizeLimits (980, 576, 1800, 900);
    setSize (kBaseW, kBaseH);

    addAndMakeVisible (titleButton);
    titleButton.onClick = [this]
    {
        aboutCard.setVisible (! aboutCard.isVisible());
        if (aboutCard.isVisible()) aboutCard.toFront (true);
    };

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

    addAndMakeVisible (helpButton);
    helpButton.setTooltip ("Step-by-step guide");
    helpButton.onClick = [this] { showHelp(); };

    addAndMakeVisible (diceButton);
    diceButton.onClick = [this] { rollRandom(); };

    addAndMakeVisible (clearButton);
    clearButton.onClick = [this] { clearAll(); };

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
    polyNote.setText ("On: several notes at once, each becomes its own chord.\n"
                      "Off: a new note cuts the previous one.",
                      juce::dontSendNotification);
    addAndMakeVisible (polyNote);

    releaseNote.setFont (uiFont (11.5f));
    releaseNote.setColour (juce::Label::textColourId, tmTheme::text().withMultipliedAlpha (0.78f));
    releaseNote.setJustificationType (juce::Justification::topLeft);
    releaseNote.setText ("Latch: the chord holds until the played note goes up.\n"
                         "Fallback: upper voices stop, the played note stays.\n"
                         "Silence: the chord stops when the F-key is released.",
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
    slotNote.setText ("Hold: active while the F-key is down.\n"
                      "Toggle: one press selects the slot until\n"
                      "another F-key is pressed.",
                      juce::dontSendNotification);
    addAndMakeVisible (slotNote);

    addAndMakeVisible (hintLabel);
    hintLabel.setInterceptsMouseClicks (false, false);
    hintLabel.setFont (uiFont (12.0f));
    hintLabel.setJustificationType (juce::Justification::centredLeft);

    addChildComponent (confirmCard);
    confirmCard.onCancel = [this] { confirmCard.setVisible (false); };

    addChildComponent (helpCard);
    helpCard.onClose = [this] { helpCard.setVisible (false); };

    addChildComponent (aboutCard);
    aboutCard.onClose = [this] { aboutCard.setVisible (false); };
    aboutCard.onSchemeToggle = [this]
    {
        tmTheme::toggleScheme();
        lnf.refreshPalette();
        refreshColours();
        aboutCard.applyScheme();
        repaint();
    };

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
    lnf.refreshPalette();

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

    editLabel.setText ("EDIT MODE", juce::dontSendNotification);
    editLabel.setColour (juce::Label::textColourId, edit ? tmTheme::warn() : tmTheme::textDim());

    hintLabel.setText (edit ? "EDIT: hold an F-key and play a chord to store it"
                            : "Right-click a key to mark it as a functional (F) key",
                       juce::dontSendNotification);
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

    auto head = headerArea.toFloat();
    juce::ColourGradient gr (edit ? tmTheme::panelHi().interpolatedWith (tmTheme::warn(), 0.22f)
                                  : tmTheme::panelHi(),
                             head.getX(), head.getY(),
                             tmTheme::panel().darker (0.25f), head.getX(), head.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRect (head);

    g.setColour (tmTheme::metalHi().withAlpha (0.10f));
    g.drawHorizontalLine (0, 0.0f, (float) getWidth());
    g.setColour (edit ? tmTheme::warn() : tmTheme::stroke());
    g.drawHorizontalLine (head.getBottom() - 1.0f, 0.0f, (float) getWidth());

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

    headerArea = area.removeFromTop (juce::roundToInt ((float) kHeaderH * (float) getHeight() / kBaseH));
    {
        auto h = headerArea.reduced (18, 8);
        titleButton.setBounds (h.removeFromLeft (juce::jmin (360, h.getWidth() / 2)));
        h.removeFromLeft (10);

        // Right cluster, flush with the right margin: Help | Clear All | Dice.
        // Built right to left so the last item always touches the margin.
        // Widths stay as they were; only the height follows the Dice button.
        diceButton.setBounds (h.removeFromRight (38).reduced (2));
        // Dice paints a square inside its bounds (see DiceButton::paintButton),
        // so the two text buttons take that visible side as their height and
        // keep their own widths. Vertical size matches Dice, nothing else moves.
        const auto db = diceButton.getLocalBounds().toFloat().reduced (3.0f);
        const int faceH = juce::roundToInt (juce::jmin (db.getWidth(), db.getHeight()));
        h.removeFromRight (10);
        clearButton.setBounds (h.removeFromRight (100).withSizeKeepingCentre (100, faceH));
        h.removeFromRight (10);
        helpButton.setBounds (h.removeFromRight (68).withSizeKeepingCentre (68, faceH));

        // EDIT MODE sits in the gap between the wordmark and the buttons,
        // centred in that free space. The buttons above are untouched.
        const int buttonsLeft = diceButton.getX();
        auto titleFont = serifFont (juce::jlimit (24.0f, 42.0f, (float) h.getHeight() * 0.52f), true);
        const float titleTextW = (float) juce::GlyphArrangement::getStringWidthInt (titleFont, "Discord Memory");
        const int titleRight = 18 + 2 + 46 + juce::roundToInt (titleTextW);

        auto gap = juce::Rectangle<int> (titleRight, h.getY(),
                                         juce::jmax (0, buttonsLeft - titleRight - 20), h.getHeight());
        auto editCol = gap.withWidth (74)
                          .withX (gap.getX() + (gap.getWidth() - 74) / 2)
                          .withSizeKeepingCentre (74, 40);
        auto switchRow = editCol.removeFromBottom (22);
        editToggle.setBounds (switchRow.withSizeKeepingCentre (44, 22));
        editLabel.setBounds (editCol.withTrimmedBottom (2));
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

        polyCaption.setBounds (s.removeFromTop (14));
        s.removeFromTop (2);
        auto polyRow = s.removeFromTop (24);
        polyToggle.setBounds (polyRow.removeFromLeft (46).withSizeKeepingCentre (44, 22));
        polyRow.removeFromLeft (8);
        polyLabel.setBounds (polyRow);
        s.removeFromTop (2);
        polyNote.setBounds (s.removeFromTop (32));

        s.removeFromTop (10);

        releaseCaption.setBounds (s.removeFromTop (14));
        s.removeFromTop (2);
        releaseBox.setBounds (s.removeFromTop (24).withWidth (juce::jmax (150, s.getWidth() - 10)));
        s.removeFromTop (2);
        releaseNote.setBounds (s.removeFromTop (46));

        s.removeFromTop (10);

        slotCaption.setBounds (s.removeFromTop (14));
        s.removeFromTop (2);
        slotBox.setBounds (s.removeFromTop (24).withWidth (juce::jmax (150, s.getWidth() - 10)));
        s.removeFromTop (2);
        slotNote.setBounds (s.removeFromTop (46));

        // Status hint stays inside the plate, under the last explanation.
        hintLabel.setBounds (settingsArea.getX() + 14,
                             settingsArea.getBottom() - 20,
                             settingsArea.getWidth() - 28, 14);
    }

    aboutCard.setBounds (getLocalBounds().withSizeKeepingCentre (460, 250));
}


void DiscordMemoryEditor::showHelp()
{
    aboutCard.setVisible (false);
    helpCard.setBounds (getLocalBounds().withSizeKeepingCentre (560, 300));
    helpCard.setVisible (true);
    helpCard.toFront (true);
}

void DiscordMemoryEditor::confirm (const juce::String& title, const juce::String& message,
                                   const juce::String& ok, const juce::String& cancel,
                                   std::function<void (bool)> cb)
{
    aboutCard.setVisible (false);
    helpCard.setVisible (false);
    confirmCard.setBounds (getLocalBounds());
    confirmCard.show (title, message, ok, cancel, std::move (cb));
}

bool DiscordMemoryEditor::keyPressed (const juce::KeyPress& key)
{
    if (key == juce::KeyPress::escapeKey)
    {
        if (confirmCard.isVisible())   { confirmCard.setVisible (false); return true; }
        if (helpCard.isVisible())      { helpCard.setVisible (false); return true; }
        if (aboutCard.isVisible())     { aboutCard.setVisible (false); return true; }
    }
    if (key == juce::KeyPress::leftKey)  { shiftOctave (-12); return true; }
    if (key == juce::KeyPress::rightKey) { shiftOctave ( 12); return true; }
    return false;
}

// =============================================================================
//  PianoKeyboard
// =============================================================================
DiscordMemoryEditor::PianoKeyboard::PianoKeyboard (DiscordMemoryProcessor& p) : proc (p)
{
    setInterceptsMouseClicks (true, false);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void DiscordMemoryEditor::PianoKeyboard::setLowestKey (int note)
{
    lowestKey = juce::jlimit (dm::kMinLowestKey, dm::kMaxLowestKey, note);
    repaint();
}

int DiscordMemoryEditor::PianoKeyboard::whiteKeyCount() const
{
    int n = 0;
    for (int i = 0; i < dm::kVisibleKeys; ++i)
        if (! dm::isBlackKey (lowestKey + i)) ++n;
    return n;
}

int DiscordMemoryEditor::PianoKeyboard::whiteKeyIndex (int note) const
{
    int idx = 0;
    for (int i = lowestKey; i < note && i < lowestKey + dm::kVisibleKeys; ++i)
        if (! dm::isBlackKey (i)) ++idx;
    return idx;
}

juce::Rectangle<float> DiscordMemoryEditor::PianoKeyboard::whiteKeyArea (int note) const
{
    const int total = whiteKeyCount();
    if (total <= 0) return {};
    const float w = (float) getWidth() / (float) total;
    return { whiteKeyIndex (note) * w, 0.0f, w - 1.0f, (float) getHeight() };
}

juce::Rectangle<float> DiscordMemoryEditor::PianoKeyboard::blackKeyArea (int note) const
{
    const int total = whiteKeyCount();
    if (total <= 0) return {};
    const float w = (float) getWidth() / (float) total;
    const float bw = w * 0.60f;
    const float bh = getHeight() * 0.62f;

    int leftWhite = 0;
    for (int i = lowestKey; i < note; ++i)
        if (! dm::isBlackKey (i)) ++leftWhite;

    return { leftWhite * w - bw * 0.5f, 0.0f, bw, bh };
}

int DiscordMemoryEditor::PianoKeyboard::noteAt (juce::Point<float> p) const
{
    const int total = whiteKeyCount();
    if (total <= 0 || p.x < 0.0f || p.x > (float) getWidth()) return -1;
    const float w = (float) getWidth() / (float) total;

    for (int i = 0; i < dm::kVisibleKeys; ++i)
    {
        const int n = lowestKey + i;
        if (dm::isBlackKey (n) && blackKeyArea (n).contains (p))
            return n;
    }

    int wi = juce::jlimit (0, total - 1, (int) (p.x / w));
    for (int i = 0; i < dm::kVisibleKeys; ++i)
    {
        const int n = lowestKey + i;
        if (dm::isBlackKey (n)) continue;
        if (wi-- == 0) return n;
    }
    return lowestKey;
}

void DiscordMemoryEditor::PianoKeyboard::toggleFunctional (int note)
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
    repaint();
}

void DiscordMemoryEditor::PianoKeyboard::mouseDown (const juce::MouseEvent& e)
{
    const int note = noteAt (e.position);
    if (note < 0) return;

    if (e.mods.isPopupMenu())
    {
        toggleFunctional (note);
        return;
    }

    mouseNote = note;
    proc.uiNoteOn (note, 0.8f);
    repaint();
}

void DiscordMemoryEditor::PianoKeyboard::mouseDrag (const juce::MouseEvent& e)
{
    const int note = noteAt (e.position);

    if (note >= 0 && note != mouseNote)
    {
        if (mouseNote >= 0) proc.uiNoteOff (mouseNote);
        mouseNote = note;
        proc.uiNoteOn (note, 0.8f);
    }
    hoveredNote = note;
    repaint();
}

void DiscordMemoryEditor::PianoKeyboard::mouseUp (const juce::MouseEvent&)
{
    if (mouseNote >= 0) proc.uiNoteOff (mouseNote);
    mouseNote = -1;
    repaint();
}

void DiscordMemoryEditor::PianoKeyboard::mouseMove (const juce::MouseEvent& e)
{
    const int note = noteAt (e.position);
    if (note != hoveredNote) { hoveredNote = note; repaint(); }
}

void DiscordMemoryEditor::PianoKeyboard::mouseExit (const juce::MouseEvent&)
{
    if (hoveredNote >= 0) { hoveredNote = -1; repaint(); }
}

void DiscordMemoryEditor::PianoKeyboard::paint (juce::Graphics& g)
{
    const auto bounds = getLocalBounds().toFloat();
    if (bounds.isEmpty()) return;

    g.setColour (tmTheme::metalLo().withAlpha (0.25f));
    g.fillRoundedRectangle (bounds.expanded (2.0f), 4.0f);

    const auto held0 = proc.viewHeld[0].load(),   held1 = proc.viewHeld[1].load();
    const auto out0  = proc.viewOutput[0].load(), out1  = proc.viewOutput[1].load();
    const auto rec0  = proc.viewRecord[0].load(), rec1  = proc.viewRecord[1].load();

    const int active = proc.viewActiveSlot.load();
    const int recSlot = proc.viewRecordSlot.load();

    for (int i = 0; i < dm::kVisibleKeys; ++i)
    {
        const int n = lowestKey + i;
        if (dm::isBlackKey (n)) continue;

        auto r = whiteKeyArea (n);
        const bool isF     = proc.slots.isFunctional (n);
        const bool isOut   = bitSet (out0, out1, n);
        const bool isRec   = bitSet (rec0, rec1, n);
        const bool activeF = (n == active);
        const bool isHeld  = bitSet (held0, held1, n);

        juce::Colour top = tmTheme::text().withMultipliedBrightness (isHeld ? 0.72f : 0.93f);

        if (isF)   top = activeF ? tmTheme::tremColour()
                                 : tmTheme::tremColour().withMultipliedBrightness (0.66f);
        if (isOut) top = isF ? tmTheme::tremColour() : tmTheme::panColour().withMultipliedBrightness (0.80f);
        if (isRec) top = tmTheme::warn().withMultipliedBrightness (0.90f);
        if (n == hoveredNote) top = top.brighter (0.10f);

        juce::ColourGradient gr (top, r.getX(), r.getY(), top.darker (0.16f), r.getX(), r.getBottom(), false);
        g.setGradientFill (gr);
        g.fillRect (r);

        g.setColour (tmTheme::metalLo().withAlpha (0.60f));
        g.drawVerticalLine (juce::roundToInt (r.getRight()), r.getY(), r.getBottom());

        if (n % 12 == 0)
        {
            g.setColour ((isF || isOut) ? tmTheme::bg().withAlpha (0.85f)
                                        : tmTheme::panelHi().withAlpha (0.80f));
            g.setFont (uiFont (9.0f));
            g.drawText (dm::noteName (n), r.withTrimmedBottom (2.0f).removeFromBottom (11.0f),
                        juce::Justification::centred, false);
        }
    }

    for (int i = 0; i < dm::kVisibleKeys; ++i)
    {
        const int n = lowestKey + i;
        if (! dm::isBlackKey (n)) continue;

        auto r = blackKeyArea (n);
        const bool isF     = proc.slots.isFunctional (n);
        const bool isOut   = bitSet (out0, out1, n);
        const bool isRec   = bitSet (rec0, rec1, n);
        const bool activeF = (n == active);
        const bool isHeld  = bitSet (held0, held1, n);

        juce::Colour base = tmTheme::bg().interpolatedWith (tmTheme::panelHi(), isHeld ? 0.35f : 0.62f);
        if (isF)   base = activeF ? tmTheme::tremColour().darker (0.30f)
                                  : tmTheme::tremColour().darker (0.58f);
        if (isOut) base = isF ? tmTheme::tremColour().darker (0.30f)
                              : tmTheme::panColour().darker (0.40f);
        if (isRec) base = tmTheme::warn().darker (0.25f);
        if (n == hoveredNote) base = base.brighter (0.12f);

        juce::ColourGradient gr (base.brighter (0.05f), r.getX(), r.getY(),
                                 base.darker (0.22f), r.getX(), r.getBottom(), false);
        g.setGradientFill (gr);
        g.fillRoundedRectangle (r, 2.0f);
        g.setColour (isF ? tmTheme::tremColour().withAlpha (0.9f)
                         : tmTheme::metalHi().withAlpha (0.16f));
        g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
    }

    if (recSlot >= lowestKey && recSlot < lowestKey + dm::kVisibleKeys)
    {
        auto r = dm::isBlackKey (recSlot) ? blackKeyArea (recSlot) : whiteKeyArea (recSlot);
        g.setColour (tmTheme::warn());
        g.fillRect (r.withHeight (3.0f));
    }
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

    viewport.setColour (juce::ScrollBar::thumbColourId, tmTheme::textDim().withAlpha (0.45f));
}

void DiscordMemoryEditor::SlotList::setSelected (int note)
{
    selected = note;
    repaint();
}

void DiscordMemoryEditor::SlotList::refresh()
{
    // Do not rebuild under an open text editor, it would cancel the edit.
    for (auto* r : rows)
        if (r->chordLabel.isBeingEdited() || r->noteLabel.isBeingEdited())
            return;

    rebuildRows();
    repaint();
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
        row->noteLabel.setInterceptsMouseClicks (true, false);
        row->noteLabel.setBounds (6, y, 54, kRowH);

        row->chordLabel.setText (row->chord.isEmpty() ? juce::String ("empty")
                                                      : chordToText (row->chord),
                                 juce::dontSendNotification);
        row->chordLabel.setFont (uiFont (13.5f));
        row->chordLabel.setColour (juce::Label::textColourId,
                                   row->chord.isEmpty() ? tmTheme::textDim() : tmTheme::text());
        row->chordLabel.setBorderSize ({ 4, 0, 4, 0 });
        row->chordLabel.setEditable (false, true, false);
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
        repaint();

        if (e.mods.isPopupMenu())
            showMenu (r->note);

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
    if (rows.isEmpty())
    {
        g.setColour (tmTheme::textDim());
        g.setFont (uiFont (13.0f));
        g.drawFittedText ("No functional keys yet.\n\nRight-click a key on the keyboard to mark it, "
                          "then switch on EDIT and play a chord.",
                          getLocalBounds().reduced (14, 12),
                          juce::Justification::topLeft, 8);
        return;
    }

    const int active = proc.viewActiveSlot.load();
    const int recSlot = proc.viewRecordSlot.load();
    const int offset = viewport.getViewPositionY();

    for (auto* r : rows)
    {
        auto area = r->area.withTrimmedLeft (0).withHeight (kRowH);
        area.setY (r->area.getY() - offset);

        if (area.getBottom() < 0 || area.getY() > getHeight()) continue;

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
        }

        if (isRec)
        {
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
    auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (down ? tmTheme::metalLo().withAlpha (0.9f)
                      : tmTheme::panelHi().withAlpha (over ? 0.95f : 0.75f));
    g.fillRoundedRectangle (b, 4.0f);
    g.setColour (tmTheme::stroke().brighter (over ? 0.35f : 0.12f));
    g.drawRoundedRectangle (b, 4.0f, 1.0f);
    g.setColour (tmTheme::text().withMultipliedAlpha (over ? 1.0f : 0.85f));
    g.setFont (uiFont (12.0f));
    g.drawText (text, b, juce::Justification::centred, false);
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

void DiscordMemoryEditor::DiceButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto b = getLocalBounds().toFloat().reduced (3.0f);
    const float side = juce::jmin (b.getWidth(), b.getHeight());
    b = b.withSizeKeepingCentre (side, side);
    const float corner = side * 0.22f;

    juce::ColourGradient kg (tmTheme::metalHi().withAlpha (over ? 0.40f : 0.28f),
                             b.getX(), b.getY(),
                             tmTheme::metalLo().withAlpha (down ? 0.85f : 0.72f),
                             b.getRight(), b.getBottom(), false);
    g.setGradientFill (kg);
    g.fillRoundedRectangle (b, corner);
    g.setColour (tmTheme::stroke().brighter (over ? 0.42f : 0.18f));
    g.drawRoundedRectangle (b.reduced (0.5f), corner, 1.2f);

    const float dot = juce::jmax (1.6f, side * 0.11f);
    auto at = [&] (int col, int row)
    {
        return juce::Point<float> (b.getX() + b.getWidth() * (0.26f + 0.24f * (float) col),
                                   b.getY() + b.getHeight() * (0.26f + 0.24f * (float) row));
    };
    g.setColour (tmTheme::text().withMultipliedAlpha (over ? 1.0f : 0.88f));

    struct P { int c, r; };
    std::vector<P> pts;
    switch (face)
    {
        case 1: pts = { {1,1} }; break;
        case 2: pts = { {0,0}, {2,2} }; break;
        case 3: pts = { {0,0}, {1,1}, {2,2} }; break;
        case 4: pts = { {0,0}, {2,0}, {0,2}, {2,2} }; break;
        case 5: pts = { {0,0}, {2,0}, {1,1}, {0,2}, {2,2} }; break;
        default: pts = { {0,0}, {2,0}, {0,1}, {2,1}, {0,2}, {2,2} }; break;
    }
    for (auto& p : pts)
    {
        const auto c = at (p.c, p.r);
        g.fillEllipse (c.x - dot * 0.5f, c.y - dot * 0.5f, dot, dot);
    }
}

void DiscordMemoryEditor::TitleButton::paintButton (juce::Graphics& g, bool over, bool)
{
    paintTitle (g, getLocalBounds().toFloat(), over ? tmTheme::metalHi() : tmTheme::text(), over);
}


// =============================================================================
//  ConfirmCard — a modal question in the plugin palette.
// =============================================================================
DiscordMemoryEditor::ConfirmCard::ConfirmCard()
{
    titleLabel.setFont (serifFont (16.0f, true));
    titleLabel.setColour (juce::Label::textColourId, tmTheme::text());
    titleLabel.setBorderSize ({ 0, 0, 0, 0 });
    addAndMakeVisible (titleLabel);

    messageLabel.setFont (uiFont (13.0f));
    messageLabel.setColour (juce::Label::textColourId, tmTheme::text().withMultipliedAlpha (0.9f));
    messageLabel.setJustificationType (juce::Justification::topLeft);
    messageLabel.setBorderSize ({ 0, 0, 0, 0 });
    addAndMakeVisible (messageLabel);

    addAndMakeVisible (okButton);
    addAndMakeVisible (cancelButton);

    okButton.onClick = [this]
    {
        auto cb = callback;
        setVisible (false);
        if (cb) cb (true);
    };
    cancelButton.onClick = [this]
    {
        auto cb = callback;
        setVisible (false);
        if (cb) cb (false);
    };
}

void DiscordMemoryEditor::ConfirmCard::show (const juce::String& title, const juce::String& message,
                                             const juce::String& ok, const juce::String& cancel,
                                             std::function<void (bool)> cb)
{
    titleLabel.setText (title, juce::dontSendNotification);
    messageLabel.setText (message, juce::dontSendNotification);
    callback = std::move (cb);

    okButton.setCaption (ok);
    cancelButton.setCaption (cancel);
    okButton.setVisible (true);
    cancelButton.setVisible (cancel.isNotEmpty());
    setVisible (true);
    toFront (true);
    repaint();
}

void DiscordMemoryEditor::ConfirmCard::paint (juce::Graphics& g)
{
    // Dim the rest of the editor behind the card.
    g.setColour (juce::Colours::black.withAlpha (0.45f));
    g.fillRect (getLocalBounds());

    auto b = getLocalBounds().withSizeKeepingCentre (380, 170).toFloat().reduced (0.5f);
    juce::ColourGradient gr (tmTheme::panelHi(), b.getX(), b.getY(),
                             tmTheme::panel().darker (0.15f), b.getX(), b.getBottom(), false);
    g.setGradientFill (gr);
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (tmTheme::warn().withAlpha (0.85f));
    g.drawRoundedRectangle (b, 10.0f, 1.4f);
    g.setColour (tmTheme::stroke().brighter (0.2f));
    g.drawRoundedRectangle (b.reduced (1.5f), 9.0f, 1.0f);
}

void DiscordMemoryEditor::ConfirmCard::resized()
{
    auto card = getLocalBounds().withSizeKeepingCentre (380, 170).reduced (18, 14);
    titleLabel.setBounds (card.removeFromTop (24));
    card.removeFromTop (6);
    messageLabel.setBounds (card.removeFromTop (54));

    auto buttons = card.removeFromBottom (30);
    cancelButton.setBounds (buttons.removeFromRight (96));
    buttons.removeFromRight (8);
    okButton.setBounds (buttons.removeFromRight (96));
}

void DiscordMemoryEditor::ConfirmCard::mouseDown (const juce::MouseEvent& e)
{
    // A click outside the plate cancels, like an ordinary dialog.
    auto card = getLocalBounds().withSizeKeepingCentre (380, 170);
    if (! card.contains (e.getPosition()) && onCancel)
        onCancel();
}

// =============================================================================
//  HelpCard — the whole workflow in one plate.
// =============================================================================
DiscordMemoryEditor::HelpCard::HelpCard (DiscordMemoryProcessor&)
{
    body.setFont (uiFont (13.0f));
    body.setColour (juce::Label::textColourId, tmTheme::text().withMultipliedAlpha (0.94f));
    body.setJustificationType (juce::Justification::topLeft);
    body.setBorderSize ({ 0, 0, 0, 0 });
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
    setInterceptsMouseClicks (true, false);
}

void DiscordMemoryEditor::HelpCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (tmTheme::panelHi().withAlpha (0.99f));
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (tmTheme::stroke().brighter (0.25f));
    g.drawRoundedRectangle (b, 10.0f, 1.0f);

    g.setColour (tmTheme::tremColour());
    g.setFont (serifFont (17.0f, true));
    g.drawText ("How to use Discord Memory",
                getLocalBounds().reduced (20, 14).removeFromTop (24),
                juce::Justification::centredLeft, false);

    g.setColour (tmTheme::textDim().brighter (0.35f));
    g.setFont (uiFont (11.0f));
    g.drawText ("click anywhere to close", getLocalBounds().reduced (20, 10).removeFromBottom (14),
                juce::Justification::centredRight, false);
}

void DiscordMemoryEditor::HelpCard::resized()
{
    auto a = getLocalBounds().reduced (20, 14);
    a.removeFromTop (30);
    body.setBounds (a);
}

void DiscordMemoryEditor::HelpCard::mouseDown (const juce::MouseEvent&)
{
    if (onClose) onClose();
}

// -----------------------------------------------------------------------------
void DiscordMemoryEditor::LinkText::paint (juce::Graphics& g)
{
    g.setColour (colour.withMultipliedAlpha (hover ? 0.72f : 1.0f));
    g.setFont (font);
    g.drawText (text, getLocalBounds(), juce::Justification::topLeft, false);
}

// -----------------------------------------------------------------------------
DiscordMemoryEditor::AboutCard::AboutCard()
{
    info.setFont (uiFont (13.0f));
    info.setColour (juce::Label::textColourId, tmTheme::text());
    info.setJustificationType (juce::Justification::topLeft);
    info.setBorderSize ({ 0, 0, 0, 0 });
    info.setText (juce::String ("Version: ") + JucePlugin_VersionString + "\n"
                  "Author: Eoin Gairleog aka Omega9\n"
                  "Framework: JUCE " + juce::String (JUCE_MAJOR_VERSION) + "."
                                          + juce::String (JUCE_MINOR_VERSION) + "."
                                          + juce::String (JUCE_BUILDNUMBER) + " (C++17)",
                  juce::dontSendNotification);
    addAndMakeVisible (info);

    prefix.setFont (uiFont (13.0f));
    prefix.setColour (juce::Label::textColourId, tmTheme::text());
    prefix.setBorderSize ({ 0, 0, 0, 0 });
    prefix.setText ("Website:", juce::dontSendNotification);
    addAndMakeVisible (prefix);

    link.setStyle (uiFont (13.0f), tmTheme::tremColour());
    addAndMakeVisible (link);

    info.setInterceptsMouseClicks (false, false);
    prefix.setInterceptsMouseClicks (false, false);

    setInterceptsMouseClicks (true, true);
}

void DiscordMemoryEditor::AboutCard::applyScheme()
{
    info.setColour (juce::Label::textColourId, tmTheme::text());
    prefix.setColour (juce::Label::textColourId, tmTheme::text());
    link.setStyle (uiFont (13.0f), tmTheme::tremColour());
    repaint();
}

void DiscordMemoryEditor::AboutCard::paint (juce::Graphics& g)
{
    auto b = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (tmTheme::panelHi().withAlpha (0.99f));
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (tmTheme::stroke().brighter (0.25f));
    g.drawRoundedRectangle (b, 10.0f, 1.0f);

    // Logo block, same routine as the header, so the mark is always identical.
    auto logo = getLocalBounds().removeFromTop (84).reduced (20, 10).toFloat();
    paintTitle (g, logo, tmTheme::text(), false);
}

void DiscordMemoryEditor::AboutCard::resized()
{
    auto a = getLocalBounds().reduced (20, 16);
    a.removeFromTop (84);
    a.removeFromTop (4);

    info.setBounds (a.removeFromTop (64));

    const int lineH = 18;
    auto web = a.removeFromTop (lineH);
    const int prefixW = (int) juce::GlyphArrangement::getStringWidthInt (uiFont (13.0f), "Website:") + 8;
    prefix.setBounds (web.removeFromLeft (prefixW));
    link.setBounds (web);
}

void DiscordMemoryEditor::AboutCard::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        if (onSchemeToggle) onSchemeToggle();     // right-click: switch the palette
        return;
    }
    if (onClose) onClose();
}
