# LIVE PULSE

Univerzalni audio i MIDI modulator: JUCE 9 / C++20, bez zavisnosti od VOXERA ili bilo kog drugog plagina.

| Plagin | Formati | Namjena |
|---|---|---|
| **LIVE PULSE AUDIO FX** | VST3, AU (`aufx`) | insert efekat na bilo kom audio ili instrument kanalu |
| **LIVE PULSE AUDIO FX (MIDI)** | AU (`aumf`), samo macOS | isti efekat za Logic, koji MIDI šalje samo ovom tipu |
| **LIVE PULSE MIDI FX** | VST3, AU (`aumi`) | MIDI procesor koji generiše i pretvara CC poruke |

## Brzo prevođenje

```
cmake -S . -B Builds/release -DCMAKE_BUILD_TYPE=Release
cmake --build Builds/release --config Release --parallel
ctest --test-dir Builds/release -C Release --output-on-failure
```

JUCE 9.0.7 se preuzima automatski. Detalji za macOS, Windows i Linux su u [Docs/BUILD.md](Docs/BUILD.md).
Bez instaliranog kompajlera: GitHub Actions pri svakom slanju koda pravi i testira Windows x64 verziju. Gotovi plagini su u
kartici **Actions**, u posljednjem uspješnom pokretanju, pod **Artifacts**.

![LIVE PULSE AUDIO FX](Docs/interfejs.png)

## Dokumentacija

- [Docs/UPUTSTVO.md](Docs/UPUTSTVO.md): upotreba svih modula
- [Docs/MIDI_LEARN.md](Docs/MIDI_LEARN.md): kontroleri i mapiranje
- [Docs/BUILD.md](Docs/BUILD.md): prevođenje, instalacija, potpisivanje
- [Demo](Demo): pet MP3 primjera na padovima, prvo suvo pa sa efektom
- [Docs/KOMPATIBILNOST.md](Docs/KOMPATIBILNOST.md): DAW rutiranje, ograničenja i šta je testirano

## Struktura

```
Source/Parameters   jedna tabela svih parametara za oba plagina
Source/DSP          pulse, stereo i filter algoritmi (bez JUCE-a)
Source/Modulation   LFO, ADSR, follower, detektor tranzijenata, matrica (bez JUCE-a)
Source/Midi         MIDI Learn, mapiranje, praćenje nota, MIDI clock (bez JUCE-a)
Source/Core         ControlEngine: zajedničko jezgro; zajednička osnova procesora
Source/AudioFX      audio putanja i AUDIO FX plagin
Source/MidiFX       MIDI putanja i MIDI FX plagin
Source/State        verzionisani JSON zapis
Source/Presets      preset menadžer
Source/GUI          zajednički editor
Resources           15 fabričkih preseta (JSON)
Tests               testovi jezgra i testovi gotovih VST3 plagina
```

Pravila za dalji razvoj: ID parametra u `ParameterDefs.cpp` se nikad ne mijenja, novi parametri se dodaju
i u `enum P` i u tabelu na isto mjesto (kompajler provjerava redosljed), a `Source/DSP` ne smije da uključuje JUCE.
