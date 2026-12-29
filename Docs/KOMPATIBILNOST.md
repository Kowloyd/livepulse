# Kompatibilnost i ograničenja

## Šta je zaista provjereno

- Linux x64, GCC 13, Release: oba VST3 plagina se prevode, učitavaju u JUCE VST3 hostu, obrađuju signal i vraćaju stanje.
- Automatski testovi jezgra i JUCE sloja (vidi `Tests/`).

**Nije provjereno:** macOS i Windows verzije, AU formati i rad u konkretnim DAW programima. Kod za njih postoji, ali ga treba
prevesti i isprobati prije objavljivanja. Tabela ispod opisuje očekivano rutiranje, ne rezultate testiranja.

## Očekivano rutiranje

| DAW | AUDIO FX | MIDI FX |
|---|---|---|
| Logic Pro | Audio FX slot. Za MIDI okidanje i Learn: *AUDIO FX (MIDI)* kao AU MIDI-controlled Effect | AU, MIDI FX slot ispred instrumenta |
| Ableton Live | VST3 na kanalu; MIDI sa drugog kanala preko *MIDI To* | VST3 kao instrument na MIDI kanalu; na kanalu sa sintom *MIDI From* izaberi plagin |
| Cubase | VST3 insert; MIDI kanal usmjeri na plagin | VST3 kao instrument; njegov izlaz izaberi kao MIDI ulaz drugog kanala |
| Reaper | VST3 u FX lancu, MIDI stiže automatski | VST3 u FX lancu ispred instrumenta |
| Studio One | VST3 insert | VST3 kao instrument; izlaz kao ulaz drugog instrument kanala |
| Bitwig Studio | VST3 uređaj; MIDI preko Note Receiver | VST3 ispred instrumenta |

## Tehnička ograničenja

- VST3 nema tip „MIDI efekat”. Zato je MIDI FX prijavljen kao Instrument sa tihim stereo izlazom.
- CC je poruka za cijeli kanal: nezavisna modulacija po notama moguća je samo preko Poly Aftertouch ili odvojenih kanala.
- VST3 hostovi ne prosljeđuju MIDI Clock i neke ne prosljeđuju sve CC poruke. Tempo se čita od hosta, a MIDI Clock služi kao rezerva.
- WIDTH, BALANCE, MONO, LOW/HIGH CUT, INPUT i MIX nemaju MIDI ekvivalent, pa se u MIDI FX verziji ne prikazuju.
- Oversampling se ne koristi: modulacija do 200 Hz pomjera spektar za najviše nekoliko stotina Hz, a ivice talasa su zaobljene na oko 1 ms.
- LIVE NOW reprodukuje zadate brojeve (35 Hz, 3,1 Hz, 1,3 s, dubina 85 % do 0 %). Sličnost sa originalnim VOXERA zvukom nije mjerena,
  jer za to treba originalni snimak.
