# Discord Memory

**Beta.** The plugin works, but its behaviour and file format may still change
between releases: expect rough edges and back up a project before upgrading.
Bug reports are welcome.

![Discord Memory interface](docs/screenshot.webp)

A **chord memory** MIDI effect: mark a few keys as *functional* (F-keys),
store a chord on each of them, then play single notes and hear whole chords.

Its main purpose is to sit **before the instrument** — in Reaper that position is
called **Input FX** — so that what you play in the piano roll is recorded as a
full chord instead of one note.

## How it works

- **F-key** — a key you mark as functional with a right-click on the keyboard.
  F-keys never sound. They select a *slot*.
- **Slot** — one stored chord per F-key. Intervals are stored relative to the
  **lowest recorded note** (that note is the root, interval 0).
- **Playing** — while an F-key is held, any note outside the F-keys is expanded
  into that slot's chord, transposed so the played note becomes the chord root.
- **Recording** — switch on **EDIT MODE** (the interface turns red). Hold an
  F-key, play the chord, release the F-key: the chord is written to that slot.
  Doing it again overwrites the slot the same way.
- **F-keys inside a chord** are ignored, otherwise a chord would swallow its own
  trigger key.

## Interface

| Area | What it does |
|---|---|
| Keyboard | 88 keys, clickable. Right-click marks/unmarks an F-key. Black keys and white keys both work. |
| SAVED SLOTS list | Every marked F-key with its chord (relative intervals). The active slot is highlighted, the slot being recorded shows a red dot. Double-click a row clears that one slot; click selects it for the dice. |
| EDIT MODE | Switches recording on/off. The whole plate turns slightly red. |
| Dice | In Edit mode: random 3–4-note chord within one or two octaves around the F-key (or the selected slot). Outside Edit mode it only shows a hint — it never changes a slot unasked. |
| Clear All | Asks for confirmation, then erases every chord. F-key marks stay. |
| Polyphonic input | Allows several notes at once, each becoming its own chord. |
| On slot release | What happens to a held note when its F-key goes up. |
| Slot selection | **Hold** (default): the slot is active only while its F-key is down. **Toggle**: one press selects the slot, and it stays active until another F-key is pressed. |
| Octave | Which 88-key window is visible; F-keys are bound to absolute MIDI numbers, so an F-key set at C1 stays at C1 while the window scrolls. |

### On slot release

1. **Latch (chord holds)** — default. The chord keeps sounding until the played
   note itself goes up, even after the F-key was released.
2. **Fallback to note** — releasing the F-key drops the chord voices above the
   played note and keeps the one at the played pitch, so there is no repeated
   attack.
3. **Silence** — releasing the F-key stops the chord.

The mode applies only to voices that belong to the slot being released; other
held chords are unaffected.

### Slot selection

- **Hold (while pressed)** — default. Play with the F-key held; releasing the
  key applies the *On slot release* rule above.
- **Toggle (latched)** — tap the F-key once and the slot stays selected: every
  note you play is turned by that chord until you tap another F-key. Releasing
  the F-key changes nothing; leaving Edit mode, Clear All or loading a preset
  drops the latch.

An empty slot keeps the notes untouched, and the latched slot is remembered
while polyphonic input plays several notes at once.

## Reaper: Input FX Chain

This is the intended workflow.

1. Select the track and open **FX chain**.
2. Right-click the top of the chain → **FX chain → Input FX chain** (or
   *Show input FX chain*, depending on the Reaper version).
3. Add **Discord Memory** there, **before** the instrument.
4. Arm the track, press record, and play single notes with an F-key held. The
   piano roll now receives the full chord.

Notes on this placement:

- Only effects that run in the input position work this way; Discord Memory does
  no audio processing, only MIDI rewriting, which is exactly what is needed here.
- The recorded notes are the *output* of the plugin. Enabling *Fallback to note*
  changes what you hear and what is recorded from the moment the F-key is let
  go, but it never rewrites notes that are already in the track.
- If the chords must also drive the instrument live while the transport runs,
  put Discord Memory in the ordinary FX chain (before the instrument) and use
  the same workflow; the piano roll will then not contain the chords.

## Build

Requirements: CMake ≥ 3.22, Ninja, a C++17 compiler, JUCE 9.0.6 (fetched
automatically).

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

Output:

- `build/DiscordMemory_artefacts/Release/VST3/Discord Memory.vst3`
- `build/DiscordMemory_artefacts/Release/Standalone/Discord Memory`

Use your own JUCE checkout: `-DJUCE_DIR=/path/to/JUCE`.

Windows / macOS presets are in `CMakePresets.json` (`vs2022`, `xcode`).

## Storage

Parameters **and** the F-key marks and chords are stored in the plugin state
(`getStateInformation` / `setStateInformation`), so saving the project or a
preset keeps the chords. Nothing is written to disk next to the plugin.

## Behaviour details

- The note-on matching the played key is *not* re-sent when switching release
  mode; the sounding voice is retuned only by adding/removing the other voices.
- Pressing a second F-key while the first is held commits the first key's
  unfinished recording and makes the new key active; releasing it returns to the
  first one. Notes already sounding keep their original chord.
- Leaving Edit mode drops an unfinished recording; it does not touch the slots.
- Bypass passes MIDI through untouched, but already held chords are released
  first so nothing gets stuck.
- The plugin releases its own notes on transport stop, on transport jumping
  backwards (loop wrap) and on all-notes-off from the host.

## Known limitations

- Audio is not touched; this is a MIDI-only effect. It must be placed before an
  instrument.
- Fallback and silence modes act on live monitoring and on what is recorded from
  that moment on; notes already written to the track are not rewritten.
- If the plugin is removed from a chain while its chords are still sounding, the
  host may keep those voices until it stops playback.

## About this project

Discord Memory is a personal side project, not a commercial product, and it was
not written by a professional software developer. Its code, user interface and
documentation were produced in collaboration with large language models —
GigaChat (Reasoning) among them, which is credited as a co-author. Every change
went through review and manual testing, but the codebase has not been audited by
an experienced C++ or MIDI engineer.

## License

GNU General Public License v3.0 — see `LICENSE`. JUCE is used under its GPLv3
option.

## Disclaimer

The plugin is provided as is, without warranty; test it on a copy of your
session before relying on it in production.
