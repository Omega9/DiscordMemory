#pragma once

#include <SurgeUI/Theme.h>

// Discord Memory used to carry its own palette (tmTheme) copied from TrePan.
// It now reads the shared SurgeUI theme, so a recolor in the library reaches
// the plugin without touching this file. The old names stay as thin accessors
// so every drawing site keeps reading like before.
namespace tmTheme
{
inline const surge::Theme& active() { return surge::ThemeManager::get().getTheme(); }

inline juce::Colour bg()        { return active().bg; }
inline juce::Colour panel()     { return active().panel; }
inline juce::Colour panelHi()   { return active().panelHi; }
inline juce::Colour stroke()    { return active().stroke; }
inline juce::Colour text()      { return active().text; }
inline juce::Colour textDim()   { return active().textDim; }
inline juce::Colour metalHi()   { return active().metalHi; }
inline juce::Colour metalLo()   { return active().metalLo; }
inline juce::Colour warn()      { return active().warn; }
inline juce::Colour tremColour(){ return active().trem; }
inline juce::Colour panColour() { return active().pan; }
inline juce::Colour polColour() { return active().dop; }
inline juce::Colour dopplerColour() { return active().dop; }

/** The next scheme in the library's list; also tells the ThemeManager. */
inline void toggleScheme()
{
    // The library's list is built at runtime (default + theme folders), so it
    // grows or shrinks without this file knowing.
    auto& tm = surge::ThemeManager::get();
    const auto& all = tm.getThemes();
    if (all.isEmpty()) return;

    const auto current = tm.getTheme().name;
    int index = 0;
    for (int i = 0; i < all.size(); ++i)
        if (all[i].name == current) index = i;

    tm.setTheme (all[(index + 1) % all.size()]);
}

/** Plate used by the keyboard, the slot list and the settings block. */
inline void paintPlate (juce::Graphics& g, juce::Rectangle<float> r, float corner)
{
    g.setColour (panel().withAlpha (0.92f));
    g.fillRoundedRectangle (r, corner);
    g.setColour (stroke().withAlpha (0.9f));
    g.drawRoundedRectangle (r.reduced (0.5f), corner, 1.0f);
}

inline void setSchemeByName (const juce::String& name) { surge::ThemeManager::get().setThemeByName (name); }
} // namespace tmTheme
