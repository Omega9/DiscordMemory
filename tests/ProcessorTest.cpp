#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_basics/juce_audio_basics.h>

#include "../Source/PluginProcessor.h"

static int failures = 0;
#define CHECK(cond)                                            \
    do {                                                       \
        if (! (cond))                                          \
        {                                                      \
            juce::String m;                                    \
            m << "FAIL line " << __LINE__ << ": " << #cond;   \
            juce::Logger::writeToLog (m);                      \
            ++failures;                                        \
        }                                                      \
    } while (0)

static void countNotes (const juce::MidiBuffer& buf, int& ons, int& offs)
{
    ons = offs = 0;
    for (auto meta : buf)
    {
        auto m = meta.getMessage();
        if (m.isNoteOn()) ++ons;
        else if (m.isNoteOff()) ++offs;
    }
}

static void pressF (DiscordMemoryProcessor& p, int note)
{
    p.uiNoteOn (note, 1.0f);
}

static void releaseF (DiscordMemoryProcessor& p, int note)
{
    juce::AudioBuffer<float> ab (2, 512);
    juce::MidiBuffer in, out;
    p.uiNoteOff (note);
    juce::ignoreUnused (note);
}

static void runPassThrough (DiscordMemoryProcessor& p)
{
    p.prepareToPlay (48000.0,512);

    // --- 1. Empty slots: pass-through -------------------------------
    {
        juce::AudioBuffer<float> ab (2,512);
        juce::MidiBuffer in, out;
        in.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100),10);
        in.addEvent (juce::MidiMessage::noteOff (1, 60, (juce::uint8)0), 200);
        p.processBlock (ab, in);
        out.swapWith (in);
        int ons=0,offs=0; countNotes (out, ons, offs);
        CHECK (ons == 1);
        CHECK (offs == 1);
    }
}

static void runChord (DiscordMemoryProcessor& p)
{
    p.prepareToPlay (48000.0,512);

    // --- 2. Chord expansion ------------------------------------------

    {
        dm::Chord c;
        c.count = 3;
        c.interval[0] = 0;  c.velocity[0] = 1.0f;
        c.interval[1] = 4;  c.velocity[1] = 1.0f;
        c.interval[2] = 7;  c.velocity[2] = 1.0f;
        p.slots.setFunctional (36, true);
        p.slots.setChord (36, c);
        pressF (p, 36);
        {
            juce::AudioBuffer<float> ab (2,512);
            juce::MidiBuffer in, out;
            in.addEvent (juce::MidiMessage::noteOn (1, 60, (juce::uint8) 100), 5);
            p.processBlock (ab, in);
            out.swapWith (in);
            int ons=0,offs=0; countNotes (out, ons, offs);
            CHECK (ons == 3);
            bool saw60=false,saw64=false,saw67=false;
            for (auto meta : out)
            {
                auto m = meta.getMessage();
                if (m.isNoteOn())
                {
                    if (m.getNoteNumber()==60) saw60=true;
                    if (m.getNoteNumber()==64) saw64=true;
                    if (m.getNoteNumber()==67) saw67=true;
                }
            }
            CHECK (saw60 && saw64 && saw67);
        }
    }

}
static void runOverflow (DiscordMemoryProcessor& p)
{
    p.prepareToPlay (48000.0,512);

    // --- 3. Overflow: 120 note-ons before any note-off saturates the 64 voices
    {
        juce::AudioBuffer<float> ab (2,512);
        juce::MidiBuffer in, out;
        const int nNotes =120;
        for (int n=0; n<nNotes; ++n)
        {
            const int pitch = 24 + (n % 104);
            in.addEvent (juce::MidiMessage::noteOn (1, pitch, (juce::uint8)90), 0);
        }
        for (int n=0; n<nNotes; ++n)
        {
            const int pitch = 24 + (n % 104);
            in.addEvent (juce::MidiMessage::noteOff (1, pitch, (juce::uint8)0), 2);
        }
        p.processBlock (ab, in);
        out.swapWith (in);
        int ons=0,offs=0; countNotes (out, ons, offs);
        juce::Logger::writeToLog (juce::String ("T3 ons=") + juce::String (ons) + " offs=" + juce::String (offs));
        CHECK (ons == offs);
    }
}

int main (int argc, char* argv[])
{
    juce::ignoreUnused (argc, argv);

    DiscordMemoryProcessor p1;
    runPassThrough (p1);

    DiscordMemoryProcessor p2;
    runChord (p2);

    DiscordMemoryProcessor p3;
    runOverflow (p3);

    juce::Logger::writeToLog (juce::String ("ProcessorTest failures: ") + juce::String (failures));
    if (failures != 0) std::exit (1);
    juce::Logger::writeToLog ("ProcessorTest: all checks passed");
    return 0;
}
