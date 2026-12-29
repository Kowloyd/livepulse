# Prevođenje i instalacija

Potrebno: CMake 3.22+, Git, internet pri prvom konfigurisanju (JUCE 9.0.7). Za lokalni JUCE dodaj `-DLIVEPULSE_JUCE_DIR=/putanja/do/JUCE`.

## macOS (Apple Silicon i Intel)

Potreban je Xcode.

```
cmake -S . -B Builds/mac -G Xcode
cmake --build Builds/mac --config Release
ctest --test-dir Builds/mac -C Release --output-on-failure
```

Rezultat je univerzalan (arm64 + x86_64), za macOS 12 ili noviji. Kopiraj ga u:

- `~/Library/Audio/Plug-Ins/VST3`
- `~/Library/Audio/Plug-Ins/Components`

Provjera AU verzija: `auval -v aufx LpAu Lvpl`, `auval -v aumf LpAm Lvpl`, `auval -v aumi LpMi Lvpl`.
Za druge računare plagin mora biti potpisan (`codesign`, Developer ID) i notarizovan (`notarytool`).

## Windows x64

Potreban je Visual Studio 2022 ili noviji sa „Desktop development with C++”.

```
cmake -S . -B Builds/win -A x64
cmake --build Builds/win --config Release
ctest --test-dir Builds/win -C Release --output-on-failure
```

Kopiraj `.vst3` u `C:\Program Files\Common Files\VST3`.

## Linux x64

```
sudo apt install build-essential cmake ninja-build git libfreetype-dev libfontconfig1-dev libx11-dev libxext-dev \
  libxrandr-dev libxinerama-dev libxcursor-dev libxi-dev
cmake -S . -B Builds/linux -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build Builds/linux
xvfb-run -a ctest --test-dir Builds/linux --output-on-failure
```

Kopiraj `.vst3` u `~/.vst3`.

## Opcije

| Opcija | Početno | Značenje |
|---|---|---|
| `LIVEPULSE_COPY_AFTER_BUILD` | OFF | instaliraj plagine odmah poslije prevođenja |
| `LIVEPULSE_BUILD_TESTS` | ON | testovi |
| `LIVEPULSE_AU_MIDI_CONTROLLED` | ON | dodatna AU verzija za Logic |
| `LIVEPULSE_COMPANY_NAME`, `LIVEPULSE_COMPANY_ID`, `LIVEPULSE_MANUFACTURER_CODE` | | podaci proizvođača |

Prije objavljivanja postavi svoje ime i četvoroslovni kod i više ih ne mijenjaj: po njima DAW prepoznaje plagin u projektima.

## Licenca

JUCE je dostupan pod AGPLv3 ili komercijalnom licencom. Za prodaju zatvorenog plagina potrebna je komercijalna JUCE licenca.
