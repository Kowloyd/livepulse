# Uputstvo za upotrebu

## Za početak

1. Učitaj plagin i izaberi preset klikom na njegovo ime.
2. **RATE** određuje osnovnu brzinu, **DEPTH** ukupnu jačinu pulsiranja.
3. **WIDTH** širi ili sužava stereo sliku.
4. Klikni **MIDI LEARN** ispod RATE i pokreni potenciometar na kontroleru.

Dvoklik vraća kontrolu na početnu vrijednost, a klik na broj omogućava upis (`1.3 s`, `2k`, `30 L`).
Desni klik na bilo koju kontinuiranu kontrolu otvara MIDI Learn meni.

## PULSE

Poslije okidanja brzina klizi od **RATE START** do **RATE END** tokom **DECAY**, a dubina od Depth Start do Depth End
(stranica Advanced > PULSE). LIVE NOW je: 35 Hz do 3,1 Hz za 1300 ms, dubina 85 % do 0 %.

- **ATTACK**: postepeno pojavljivanje pulsa. Kod klavira sačuva udar čekića.
- **RELEASE**: povratak u mirovanje poslije DECAY-a ili Note Off poruke.
- **After Decay**: *Stop* (utišaj puls), *Maintain* (nastavi sa Depth End), *Repeat* (ponavljaj cijeli pokret).
- **Trigger**: *Input* (audio tranzijent, odnosno Note On u MIDI FX), *Free Running* (stalno), *MIDI Note*.
  Dugme **TRIGGER** okida ručno u svakom režimu.
- **SYNC**: osnovna brzina prati tempo; tada RATE nema uticaja. U režimu Free Running faza je zaključana za takt.
  Podjele pretpostavljaju 4/4.
- **Rate Extend**: dodaje do 100 Hz i diže gornju granicu na 200 Hz.
- **Custom Step 1-8**: tačke sopstvenog talasnog oblika.

### Kako se izvori brzine kombinuju

Uvijek istim redom:

`RATE (dugme, automatizacija, MIDI Learn ili SYNC) -> rate envelopa -> matrica -> Rate Extend -> ograničenje`

| Režim | Rate envelopa | Matrica (100 %) |
|---|---|---|
| Additive | RATE + (envelopa - RATE END) | ±50 Hz |
| Multiplicative | RATE x (envelopa / RATE END) | ±4 oktave |
| Override | envelopa preuzima brzinu, pa je vraća | matrica zamjenjuje brzinu |

U sva tri režima brzina se na kraju vraća tačno na RATE. Zato dugme reaguje i dok envelopa traje
(osim u režimu Override, gdje se to čuje tek u povratku).

## STEREO

- **PAN** premješta sadržaj suprotnog kanala, **BALANCE** ga samo utišava.
- **STEREO DEPTH** i **PHASE** pomjeraju puls desnog kanala u odnosu na lijevi: 180° daje kretanje lijevo-desno.
- **WIDTH** preko 100 % ne povećava ukupnu energiju. **Mono Guard** ograničava širenje kad bi bočni signal nadjačao sredinu.
- Mono snimak nema bočni signal, pa ga WIDTH ne može proširiti. Za širinu koristi STEREO DEPTH.
- Traka ispod prikaza je korelacija: žuta boja znači da se zvuk djelimično poništava u mono reprodukciji.

## MODULATION

Dva LFO-a, dvije ADSR envelope i matrica sa osam mjesta (Advanced > MATRIX). Jedan izvor može voditi na više odredišta i obrnuto.
*Bipolar* pomjera u oba smjera, *Unipolar* samo u jednom. Traka ispod reda prikazuje trenutnu vrijednost.
Raspon pri 100 %: Filter Frequency ±5 oktava, LFO Rate ±4 oktave, Output ±24 dB, Width ±200 %, ostalo pun opseg.

## TONE & LEVEL (AUDIO FX)

LOW CUT i HIGH CUT (6-24 dB/oct, Butterworth), zatim FREQUENCY filter (Low / High / Band Pass) sa rezonancom.
MIX miješa obrađeni signal sa ulaznim. Klik na mjerač briše zadržani vrh.

## Podešavanje audio okidača (Advanced > TRIGGER)

- Okida previše često: smanji **Trigger Sens** ili povećaj **Min Interval**.
- Propušta tihe note: spusti **Trigger Threshold** ili povećaj **Trigger Sens**.
- Za duge, legato zvukove isključi **Audio Retrigger**: novi okidač se čeka do kraja envelope.

## MIDI FX

- **Pulse CC**: puls kao CC poruka. Broj, kanal, opseg i smjer su na stranici MIDI OUT.
  *Down from Max* je za Volume/Expression, *Up from Min* za Mod Wheel, *Around Centre* za Pan.
- **Send Freq / Send Res / Send Pan CC / Level CC**: dodatni izlazi koje pokreću dugmad i matrica.
- **CC Max Rate** ograničava broj poruka u sekundi po izlazu. Poruka se šalje samo kad se vrijednost promijeni.
- **Neutral Value** se šalje kad puls miruje, kad ga isključiš i kad promijeniš CC ili kanal.
- **Voice Mode**: *Global* (sve note zajedno), *Mono* (prati posljednju notu), *Legato* (vezane note ne okidaju ponovo),
  *Poly* (svaka nota ima svoj puls, do 16).
- CC poruka važi za cijeli kanal, pa *Poly* po notama šalje **Poly Aftertouch**. Ako ga instrument ne podržava,
  izaberi *CC per Channel* i pošalji note na različite kanale.
- CC koji plagin sam generiše ne propušta se sa ulaza i ne može se naučiti kao kontroler. Tako nema povratne petlje.

## Preseti

Korisnički preseti (`.lppreset`, čitljiv JSON) su u:

- macOS: `~/Library/Application Support/LIVE PULSE/Presets`
- Windows: `%APPDATA%\LIVE PULSE\Presets`
- Linux: `~/.config/LIVE PULSE/Presets`

*Save MIDI map in presets* upisuje i MIDI mape. Preseti bez mape ne diraju postojeća mapiranja.
