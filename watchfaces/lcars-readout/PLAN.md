# LCARS Readout — design og status

| Lys (standard) | Mørk |
|---|---|
| ![](screenshot.png) | ![](screenshot_dark.png) |

Tatt rett fra emulatoren. Puls og skritt står som `--`/`0` fordi emulatoren ikke
har helsedata, og værtilstanden er injisert fordi Open-Meteo ratebegrenset
containeren; resten er live.

## Konsept

LCARS-inspirert urskive for Pebble Time 2 (Emery, 200×228 px, farge), bygget
etter en mockup fra brukeren. Lys bakgrunn, svarte tall og pastellfargede
LCARS-former — det motsatte av klassisk LCARS, og hele poenget: tallene skal
være lette å lese i dagslys på en reflektiv skjerm.

Inspirert av LCARS-tradisjonen generelt og av layout-ideene i
`AKlitbo/pebble-watchfaces`. All kode her er egenutviklet — det prosjektet er
lisensiert PolyForm Noncommercial og ingenting derfra er kopiert.

## Layout (200×228)

Rammen — former, overskrifter og de tre faste ikonene (termometer, hjerte,
fotspor) — er **ett bakgrunnsbilde**, håndtegnet av brukeren:
`resources/images/LCARS-readout_background_7.png`. Koden tegner bare verdiene
oppå. Alle koordinater i `src/c/lcars_theme.h` er målt mot det bildet, så de
må måles om hvis illustrasjonen endres.

| Felt | Posisjon |
|---|---|
| Klokkeslett | x 52–198, y 16–72 (Antonio 58) |
| AM/PM (kun 12t) | rett etter sifrene, y 59–75 (Antonio 16) |
| Dato | x 52–198, y 109–141 (Antonio 30) |
| Batteri | x 0–50, y 209–224 (Antonio 16, hvit) |
| Værikon | x 55, y 160, 17×17 |
| Værtilstand | x 74–121, y 159–174 |
| Temperatur | x 74–121, y 200–216 |
| Puls | x 147–198, y 159–174 |
| Skritt | x 147–198, y 200–216 |
| LINK (BT) | x 0–50, y 4–19 (Antonio 16) |
| QUIET (Quiet Time) | x 0–50, y 181–196 (Antonio 16) |

Klokkeslett og dato er sentrert ved å måle faktisk avstand fra sifrene til
nærmeste grafikk over og under, ikke mot hullet i illustrasjonen: klokka står
5 px fra begge, datoen 6 over og 5 under (mellomrommet er 11 px, så det lar
seg ikke dele likt).

## Lys og mørk modus

Facet har to temaer, valgbart i innstillingspanelet, med **lys som standard**.
Skjermen på Time 2 er reflektiv — svart bunn kaster tilbake mindre av lyset den
er avhengig av, så lys modus er den mest lesbare i sollys, og mørk modus sparer
ingen strøm slik den ville gjort på OLED. Derfor er den et valg, ikke et bytte.

**Det er ikke en global invertering.** Målt bunnfarge under hvert tekstfelt:

| Felt | Bunn | I mørk modus |
|---|---|---|
| `LINK` | `#AAAAFF` | **forblir svart** — hvit på denne blokka er 2,12:1 |
| Batteri `%` | `#FF5555` | **forblir svart** — hvit er 3,14:1 |
| alle øvrige | `#FFFFFF` | blir hvit |

De to venstre feltene ligger *oppå* fargeblokker som ikke snur. Derfor har
`lcars_theme.h` to tekstfarger, ikke én.

Den mørke bakgrunnen utledes maskinelt av `prep_background.py` fra den **ferdige
lyse bitmapen**, ikke fra kilden på nytt: fryns-foldingen er da alt gjort, så
fargetallet kan ikke sprekke 16-grensen for `4BitPalette`. Bunn og blekk bytter
plass; LCARS-fargene står, bortsett fra de to mørkeste som går i ett med svart:

| Fra | Til | Kontrast mot svart |
|---|---|---|
| `#5555AA` | `#AAAAFF` | 3,27:1 → 9,90:1 |
| `#000055` | `#5555AA` | ~1,3:1 → 3,27:1 |

Værikonene er de eneste som måtte dubleres: alle ni er ren svart på
gjennomsiktig og ville vært usynlige. `make_icons.py` skriver nå både `icon_*.png`
og `icon_*_w.png` fra samme render og samme alfa-terskel, så maskene er
identiske piksel for piksel og ikonene ikke kan drive fra hverandre. Termometer,
hjerte og fotspor er malt inn i bakgrunnen og snur gratis med den.

Bare det aktive temaets bitmaps holdes i minnet, så heapen er uendret — én
bakgrunn og ett ikonsett om gangen. `apply_theme()` frigjør før den allokerer,
så toppbruken aldri holder to bakgrunner.

## Look to Light

Tenner skjermen når du løfter håndleddet for å lese klokka. Systemets egen
«wake on motion» krever et skarpt rykk, så et rolig blikk i halvmørke kan ende
med mørk skjerm.

**Dette er ikke klokkas egen bevegelsesbaklys.** Den ligger under Settings på
klokka, krever et rykk, og settes uavhengig av dette. Panelet og
butikkbeskrivelsen sier det begge steder, fordi de to ellers er lette å blande.

**John Metsn krediteres i butikkbeskrivelsen.** MIT krever at opphavsmerket
følger med når koden distribueres, og en `.pbw` bærer ikke lisensfiler selv.

Koden er [JohnMetsn/look-to-light](https://github.com/JohnMetsn/look-to-light)
v1.0.2, **MIT-lisensiert** — to headere på til sammen ~90 linjer, kopiert
uendret inn i `src/c/`. Lisens og begrunnelse i `third-party/`.

**Av som standard, og det er ikke forsiktighet.** Den krever
`accel_data_service` på 10 Hz, som etter bibliotekets egen måling er **2,6
oppvåkninger i sekundet** mot den ene i minuttet facet ellers lever på. Det er
samme bytte som ble avvist da tap-følsomheten ble forenklet bort. Forskjellen
er hva man får: den gangen duplisterte rådata-veien noe firmware alt gjorde,
mens dette gjør noe firmware ikke kan.

Verifisert at strømmen faktisk forsvinner når bryteren står av — telleren
frøs på samme tall gjennom en hel bevegelsessekvens.

### Hvor bevisst et blikk må være

`look.h` fyrer på **første** prøve som lander i lesestillingen, så en arm som
feier gjennom den vinkelen på vei et annet sted er nok. `src/c/look_gate.h`
ligger oppå og krever at stillingen holdes, i et strammere vindu enn
biblioteket bruker:

| Nivå | y maks | x maks | holdes |
|---|---|---|---|
| High | 150 | 550 | — (bibliotekets eget vindu) |
| **Medium** (standard) | 120 | 450 | ~0,3 s |
| Low | 90 | 350 | ~0,5 s |

Panelet kalte dette først «How deliberate a look» med nivåene Prompt, Steady og
Firm. Det er en setningsstump, ikke en etikett, og nivåene beskrev *måten*
framfor hvor villig den er til å fyre. Nå heter det `Sensitivity`, med
`High`/`Medium`/`Low` — enumverdiene er uendret, så et lagret valg peker samme
sted.

De vendorerte headerne er **ikke** rørt — porten leser de samme prøvene
detektoren alt leverer, så den koster ingenting.

Et rapportert blikk som ennå ikke er bekreftet fortsetter å telle, så det
hjelper å holde stillingen et øyeblikk til. Uten det ville en nesten-treff bli
stående mørk til armen gikk ned igjen, siden `look.h` ikke rapporterer samme
løft to ganger.

Verifisert i emulatoren med en konstruert gjennomdrags-sekvens — to prøver i
lesestilling og så videre: den tenner på Prompt og forblir mørk på Steady.

**Den sameksisterer med vippet.** Kikket bruker `accel_tap_service`, denne
bruker `accel_data_service`, og SDK-headeren sier ingenting om kombinasjonen —
bare at `accel_service_peek()` ikke kan brukes mens data er abonnert, og vi
peeker aldri. Målt med begge abonnert: tre emulerte tap kom fram ved siden av
196 samples.

Biblioteket hopper selv over Quiet Time og søvn, som facet alt gjør for
vibrering, og `look_shaken()` forkaster samples tatt mens klokka vibrerer —
denne klokka vibrerer ved frakobling og på hel time.

## Soloppgang og solnedgang

Samme håndleddsvipp som viser neste alarm tar også over `SENSORS`/`VITALS`-raden
i fem sekunder: etikettene blir `RISE` og `SET`, og værforkortelsen og pulsen
blir to klokkeslett. Hver halvdel har sin egen bryter i panelet.

### Henting

`&daily=sunrise,sunset&timezone=auto&timeformat=unixtime&forecast_days=2`.
`timezone` er påkrevd når `daily` brukes — Open-Meteo avviser kallet uten.
`unixtime` holder verdiene absolutte, så klokka formaterer med sin egen
`localtime()` og sommertid ordner seg selv. Ingenting vi leste fra før er et
tidsstempel, så formatbyttet rører ikke værkoden.

**To døgn, ikke ett.** Mellom soloppgang og solnedgang er *neste* soloppgang
morgendagens. Viste vi dagens, ville raden stå med et klokkeslett som er
passert — den ene feilen denne visningen ikke har lov til å gjøre.
`sun_pair()` i `src/c/sun_peek.h` velger paret, og `tools/test_sun_peek.c`
dekker nettopp det tilfellet.

**Polarnatt og midnattssol er ikke en feiltilstand.** Nord for polarsirkelen
returnerer Open-Meteo `null`, og store deler av Norge ligger der. Null sendes
som 0, og raden viser `--:--`.

### To mål som bommet

`SUNSET` målte 40 px i et 41 px felt i PIL — og kom ut av klokka som `SUNS…`.
Firmware-rasterizeren er ikke PIL, og én piksel margin er ingen margin. Derfor
`RISE`/`SET`, som er den vanlige astronomiske paringen uansett, med 29 og 23 px
å gå på.

Verdiene måtte få **egne, bredere felt enn etikettene**: bredeste `HH:MM` i
Antonio 22 er `20:00` på 47 px, som ikke får plass i gapet `VITALS` står i.
Båndet males over fra kant til kant, så det er ingenting i veien for å gå
bredere enn etiketten.

### Overmaling

Etikettene er malt inn i illustrasjonen, så de må males over — samme trekk som
`NEXT ALM` gjør på `STARDATE`. Feltene er gapene mellom de fargede
endekapslene, målt på bitmapen: `x62..114` og `x135..175`. Båndet `y154..181`
inneholder bare det innmalte hjertet; alt annet er bunn, og neste malte element
starter på y182.

Verifisert mot et skjermbilde uten vipp: **null piksler** endret utenfor de tre
feltene, og alle fem endekapsler urørt.

## Quiet Time

Facet har alltid respektert Quiet Time — `buzz()` sjekker
`quiet_time_is_active()` før hver vibrering — men sa det aldri. Nå står `QUIET`
i blokka batteriet forlot (innside y 174–200) så lenge den er på.

**Egen blokk, ikke delt med `LINK`.** `LINK`-blokka er 19 px høy, altså én linje
Antonio 16, så en delt blokk ville betydd å miste tilkoblingsvisningen hele
natta. Blokka under elbuen stod tom etter at batteriet flyttet ned, så dette
fyller et hull i stedet for å legge til støy.

Det finnes ingen hendelsestjeneste for Quiet Time, så den leses ved tegning.
Minuttikket tegner uansett om, og Quiet Time slår bare over på et
minuttskille — noe finere trengs ikke.

`Q` og `U` måtte legges til i `FONT_ANTONIO_16`, med `rm -rf build`.
Etiketten er tredje oppføring i den genererte blekk-tabellen, så den følger
paletten som de to andre. Laveste etikettkontrast over alle ti varianter er nå
5,07:1.

## Stjernedato

Banneret har alltid sagt `STARDATE` mens feltet under viste `29.12.2026`.
Etiketten var altså usann. Standardformatet er nå en stjernedato, bygget i
TNG-formen — fem siffer, punktum, ett til:

```
    YY DDD . T      26364.2
    │  │     └ tidel av døgnet, så den flytter seg hver 2t24m
    │  └────── dag i året, 1..366
    └───────── siste to siffer av året
```

Hvert siffer er utledet av faktisk dato og klokkeslett. Skjermkanon forankrer
stjernedato 41000 til år 2364, som blir negativt for ethvert virkelig årstall,
så fankalkulatorer velger en vilkårlig forskyvning for å unngå det. Denne gjør
ikke det — ingenting er funnet på, og den leses likevel som en stjernedato.

Krever ingen nye glyfer: siffer og punktum er alt i `FONT_ANTONIO_30`. Målt til
89 px av feltets 146.

Panelet forklarer formatet under valget, med et gjennomregnet eksempel.
Uten det er feltet bare siffer: enhver stjernedatokonvensjon er noens påfunn,
så det må stå hvilken dette er, og leseren kan ikke utlede nøkkelen av én prøve.

De tre Gregorianske formatene står igjen som valg. Enumverdien er **lagt til
som 3**, ikke satt inn foran, siden de tre andre er verdiene som alt ligger
persistert på klokka og sendes fra panelet.

`tools/test_stardate.c` dekker døgnets tideler, årsskifter, skuddår og at
feltet alltid er sju tegn — det siste fordi en feil nevner ville gitt `.10` og
sprengt bredden uten å gi feil ellers.

## 12- og 24-timers visning

Facet følger klokkas egen 12/24t-innstilling via `clock_is_24h_style()`. Det er
**ingen bryter for dette i innstillingspanelet** — den ville vært et duplikat av
systeminnstillingen, og de to kunne kommet i utakt.

I 24t tegnes `%H:%M` sentrert i kolonnen, som før. I 12t regnes klokkeslettet ut
i `src/c/clock_format.h` — ikke med `strftime`:

- `%I` gir ledende null (`09:05` i stedet for `9:05`).
- `%p` avhenger av locale. Returnerer den `am` med små bokstaver, tegnes det som
  *ingenting*, siden Antonio-ressursene bare har store bokstaver. En helt taus
  feil. `tm_hour < 12` gir svaret uten å spørre om locale.

`tools/test_timefmt.c` kjører nøyaktig samme funksjon på verten gjennom alle
1440 minutter i døgnet. Midnatt og middag er der `% 12` går galt, og de hører
hjemme i en test framfor et øyekast på emulatoren.

Sifrene og AM/PM måles med `graphics_text_layout_get_content_size()` og
**sentreres som én blokk**. Med et fast suffiksfelt ville klokka flyttet seg
sidelengs hver gang bredden endret seg — `1:11 AM` er 92 px og `12:00 PM` 139 px.

Suffikset er Antonio 16, ikke 22. Målt på 22 ble verste tilfelle (`12:00`, den
eneste timen med to fullbredde sifre) 148 px i en kolonne på 146, ble klemt, og
`M` havnet klistret mot kanten. På 16 blir det 139 px med 3–4 px margin.

Merk at `FONT_ANTONIO_16` måtte få `A`, `M` og `P` i `characterRegex` for dette.
Waf invaliderer **ikke** fontcachen når regexet endres — bygget blir grønt med
gammelt tegnsett, og de nye tegnene blir usynlige. `rm -rf build` er påkrevd.

Batteriet ligger i den **nederste** blokka (innside y 204–226), der skinna er
mørkest. Det er feltets eneste hvite tekst: `#AA0000` gir 7,75:1 mot hvit og
bare 2,71:1 mot svart, så det leser bedre der enn det gjorde på den lysere
blokka over (6,68:1). De to venstre verdiene deler x74 og de to
høyre deler x147, så kolonnene står i flukt selv om ikonene har ulik bredde.

Venstre kolonne slutter på x122 (høyre begynner på x127). Det gir værtilstand
og temperatur 48 px hver — `CLEAR` er den bredeste teksten og tegnes 47 px, så
marginen er 1 px. Nye forkortelser må derfor måles, ikke antas.

Værikonet er det eneste ikonet som tegnes i kode, siden det er det eneste som
bytter. Det er 17×17 for å matche hjertet (17×15) og fotsporene (17×16) i
illustrasjonen, og y-en settes slik at det står sentrert på hjertet. Når
ikonene i illustrasjonen flytter seg, følger derfor værikonet etter — mens
verdiene blir stående. Ikonrekka og tekstrekka er to uavhengige linjer.

Skillestreken mellom vær- og temperaturraden (y 185–190) er ren dekor. Den er
tegnet smalere enn kolonnen (x 55–119), så kolonnegrensen leses av
`SENSORS`-raden (endekapsel x 116–122), ikke av streken.

Bakgrunnen klargjøres av `tools/prep_background.py`, som selv plukker den
høyest nummererte `LCARS-readout_background*.png`. Alfa flates ut mot hvitt,
og hver piksel snappes til Pebble-64. Deretter skilles designfarger fra
antialiasing-frynser, slik at fargetallet holder seg under 16 og bitmapen kan
lagres som `4BitPalette` — 22 KB heap i stedet for 45 KB.

Skillet gjøres på **lengste sammenhengende stripe**, ikke på pikselantall
eller tetthet. Begge de enklere målene tar feil her: en liten solid blokk kan
være sjeldnere enn en frynse, og pills og endekapsler er solide men spredt
over hele flaten, så de ser like tynne ut som støy målt på omriss. Stripelengde
stiller spørsmålet som faktisk betyr noe — fyller fargen en solid strekning
noe sted, eller er den alltid en tynn kant?

Ekte gråtoner (`#555555`, `#AAAAAA`) håndteres for seg og løses mot svart
eller hvitt etter lyshet. Nærmeste-farge ville sendt dem et kromatisk sted:
mellomgrå ligger bare 85 fra `#005555` men 255 fra svart målt per kanal.

### Nedre albue mørkner nedover

Den loddrette delen under albuekurven går ett trinn mørkere per blokk:

| Blokk | Farge | Kontrast |
|---|---|---|
| y 92–128 | `#FFAA55` | svart 11,13:1 |
| y 130–171 | `#FF5555` | svart 6,68:1 |
| y 173–201 | `#FF0000` | svart 5,25:1 |
| y 203–227 | `#AA0000` | **hvit 7,75:1** |

Illustrasjonen tegner de to øverste like og de to nederste lysere; rampen
settes på i `prep_background.py`. Den er **områdebegrenset til venstre skinne
under y92**, ikke en ren fargeombytting slik dark mode-reglene er: `#FF5555`
brukes også av `VITALS`-pilla, baren på y142 og et element ved y78, og ingen av
dem skal flytte seg. Verifisert: null piksler endres ved x ≥ 52.

Pebble-64 har nesten ingen varme mellomtoner — under `#FF0000` faller alt til
4,14:1 og 2,71:1 mot svart. Derfor snur batteriet til hvit tekst i stedet for å
lete etter en mørk farge som fungerer med svart. Paletten går fra 13 til 14
farger, godt under 16-grensen for `4BitPalette`.

## Paletter

Navnene er skipsklasser og tilstander — en klasse er beskrivende og låner ikke
en serietittel direkte. Fargen står i etiketten likevel, for navnet alene sier
ikke hva du velger. `Emergency Power` gir sort-hvit en forklaring i fiksjonen:
fargene er borte fordi strømmen er det.

Fem fargepaletter, hver i lys og mørk — ti bakgrunnsbilder, alle utledet av
`tools/prep_background.py` fra den samme håndtegnede illustrasjonen.

![](palettes.png)

**Det finnes ingen autoritativ LCARS-palett.** Kildene på nett spriker, og ingen
er knyttet til Okudas produksjonsmateriale. Det betyr mindre enn man skulle tro:
Pebble-64 har fire nivåer per kanal, så `#FF8800` og `#FFCE63` — de to verdiene
kildene er mest enige om — snapper **begge** til `#FFAA55`, nøyaktig den
oransjen illustrasjonen alt bruker. Palettene er derfor bygget *innenfor*
Pebble-64, ikke hentet som hex-verdier.

Bunn og blekk hører til temaet, ikke paletten. Det paletten flytter er de
**tolv designfargene**, som deler seg rent i to roller målt på lengste
sammenhengende stripe — samme spørsmål fryns-analysen stiller:

| Rolle | Stripe | Behandling i mørk modus |
|---|---|---|
| Blokk (8 farger) | 48–95 px | står; de har eget omriss og bærer tekst |
| Dekor (4 farger) | 9–10 px | lysnes hvis under 4:1 mot svart |

Det erstattet den håndlagde TNG-regelen (`#5555AA`→`#AAAAFF`,
`#000055`→`#5555AA`), som ikke ville overført til de andre palettene.

**Sort-hvit er unntaket.** Pebble-64 har bare fire gråtoner, og to av dem *er*
bunnen og blekket — en gråskala kan ikke holde formene klar av dem. Den bruker
derfor alle fire, og mørk modus inverterer hele bildet i stedet for å bytte bunn
og blekk. Det er også det alle mener med å invertere et svart-hvitt-bilde.

### Tekstfargene kan ikke være konstanter

`LINK` og batteriet sitter på skinneblokker som bytter farge med paletten.
`prep_background.py` måler derfor hver variant og skriver
`src/c/palette_ink.h` med beste blekk per palett og tema. Den gjør reelt
arbeid: batteriet trenger **svart** i oker/mørk og hvit overalt ellers, og i
sort-hvit snur både `LINK` og batteriet mellom temaene. Det er lett å misse for
hånd.

Laveste målte etikettkontrast over alle ti varianter er 5,24:1, godt over
AA-grensen på 4,5.

## Palett (kildeillustrasjonen)

Illustrasjonen er tegnet direkte på Pebble-paletten, så den overlever
konverteringen nesten intakt — bare 2,6 % av pikslene flytter seg, og det er
utelukkende antialiasing langs kanter. Sluttresultatet er 13 farger: åtte
designfarger pluss svart og hvit, og tre frynsefarger som er små nok til å
ikke telle visuelt.

| Element | Farge | Pebble-navn |
|---|---|---|
| Elbow | `#AA55AA` | Purpureus |
| Oransje blokker | `#FFAA55` | Rajah |
| Lyse barer | `#AAAAFF` | BabyBlueEyes |
| Pills og endekapsler | `#5555AA` | Liberty |
| Rød blokk | `#FF5555` | SunsetOrange |
| Rød aksent | `#FF0000` | Red |
| Rosa segment | `#FF55AA` | BrilliantRose |
| Lyse kapsler | `#FFAAFF` | RichBrilliantLavender |

Til sammenligning traff den første illustrasjonen ingen av palettfargene, og
33 % av pikslene flyttet seg — de lyse barene forsvant helt mot hvit bakgrunn.

## Typografi

**Antonio** (Google Fonts, SIL Open Font License — `resources/fonts/OFL.txt`),
i fire størrelser. Den kondenserte formen er det som gjør at `22.06.2026` i det
hele tatt får plass i en 146 px kolonne. Hver størrelse er begrenset med
`characterRegex` til akkurat de tegnene den bruker, så alle fire til sammen
veier lite.

| Ressurs | Bruk | Tegn |
|---|---|---|
| `FONT_ANTONIO_58` | klokkeslett | `[0-9:]` |
| `FONT_ANTONIO_30` | dato, alarmtid | `[0-9.:-]` |
| `FONT_ANTONIO_22` | avlesningsverdier | `[0-9A-Z%°.:?!-]` |
| `FONT_ANTONIO_16` | batteri, LINK, QUIET, AM/PM, NEXT ALM | `[0-9%AEIKLMNPQRTUX-]` |

## Ikoner

Ni værikoner ligger som ressurser — termometer, hjerte og fotspor er malt inn
i bakgrunnen, siden de aldri endrer seg. Alle er 17×17 px sort-på-transparent
fra **Material Symbols** (Google, **Apache-2.0** — lisenstekst i
`resources/images/LICENSE-material-symbols.txt`).

Klart vær og delvis skyet har egne nattvarianter (måne i stedet for sol);
resten ser like ut etter mørkets frembrudd, så en måne ville ikke tilført noe.
Telefonen sender `is_day` fra Open-Meteo, som styrer valget.

Kilde-SVG-ene ligger i `resources/images/src/`, og PNG-ene bygges av
`tools/make_icons.py`.

## Neste alarm (dobbelt håndleddsvipp)

To raske vipp med håndleddet bytter datofeltet med neste alarm i fem sekunder,
og `STARDATE`-etiketten med `NEXT ALM`. Av/på i innstillingspanelet, default på
— gesten gjorde ingenting før, så den endrer ingenting før man vipper.

Krever **SDK 4.44** for `alarm_service_peek_next()`, som ikke finnes i 4.17.

**Hvorfor vipp og ikke trykk på skjermen.** Touch ble prøvd først og virker
ikke: Pebbles Touch-guide sier at «touch input is currently not supported in
watchfaces … touch is intentionally restricted to watchapps». Bekreftet på
klokka med et diagnosebygg — abonnementet gikk gjennom,
`touch_service_is_enabled()` svarte `true`, og det kom **null** hendelser.
SDK-headeren villeder: den dokumenterer `non_navigational` som «unarmed contact
on the idle watchface», altså som om urskiver får trykk. At baklyset tenner er
heller ikke noe tegn — systemet gjør det uansett.

Akselerometerets tap-detektor skiller ikke et vipp fra et bank på kassen. Et
bank må være hardt før firmwarens faste terskel merker det, og SDK-en
eksponerer ingen måte å senke den på — `accel_tap_service_subscribe()` tar bare
en handler. Et vipp er langt lettere å få til, og er derfor gesten.

En mellomversjon leste rådata ved 100 Hz for å fange svakere bank, med
følsomhet i tre trinn. Den er fjernet igjen: vippet løser det samme uten å ta
facet fra én vekking i minuttet til fire i sekundet.

Pebble har ingen dobbelt-gjenkjenner, så paringen ligger i
`src/c/alarm_peek.h` som en ren funksjon med **500 ms** vindu. Den nullstiller
seg ved treff, så tre raske vipp gir ett par og ikke to.

Etiketten er malt inn i illustrasjonen, så kikket maler over den: nøyaktig
`x63..126, y92..103`. Det er null klaring — den oransje blokka slutter på x62
og den røde baren starter på x127 — så rektangelet må treffe eksakt. Målt i
emulatoren: null piksler endres utenfor feltet.

`NEXT ALM` ble valgt fordi `NEXT ALARM` er 65 px i et 64 px felt. 51 px er
praktisk talt samme bredde som `STARDATE` (50 px), så etiketten har samme
visuelle vekt som den den erstatter.

Alarmtiden formateres gjennom `clock_format_12h()`, samme vei som klokka, så
kikket følger 12/24-timersvalget. Uten alarm satt vises `--:--`.

Hele veien er verifisert i emulatoren med `emu-tap`: to tap utløste kikket,
`NEXT ALM` og `--:--` ble tegnet, og etter fem sekunder var datoen tilbake med
null pikslers avvik. Vinduet måtte settes midlertidig vidt under den testen,
siden to `emu-tap`-kall ikke rekker 500 ms — selve paringen dekkes i stedet av
`tools/test_alarm_peek.c` på verten.

**Bekreftet på klokka:** et ekte alarmklokkeslett vises. Emulatoren kan ikke
sette en alarm, så bare `--:--`-grenen er sett her.

**Fallgruve ved testing:** `emu-accel custom` lar akselerometeret bli stående på
filas siste prøve. Ender fila i en spike, spiker den for alltid, kikket blir
hengende, og en før/etter-sammenligning viser null endring — som ser ut som at
ingenting ble utløst. Nullstill med `emu-accel gravity-z` mellom forsøk, og
sjekk at «før»-bildet faktisk viser datoen.

## Tillatelser

Pebble-appen har en tillatelsesmodell, og facet vises der som **«Legacy App»** —
bygget før den fantes, så det får alle fem tillatelser automatisk, inkludert to
vi aldri rører (varsler og timeline-pins) og ubegrenset nettilgang når vi bare
snakker med én vert.

`package.json` deklarerer derfor `usesPermissions` med akkurat det vi bruker:

| Tillatelse | Hvorfor | `required` |
|---|---|---|
| `Internet` (`api.open-meteo.com`) | værdata | nei |
| `Location` | posisjon for været | nei |
| `Health` | skritt og puls | nei |

Ingen er påkrevd — klokke, dato og batteri virker uten alle tre.

`manifestVersion: 2` i samme blokk er det som avgjør Legacy-statusen: uten den
regnes appen som bygget før tillatelser fantes og får alt automatisk.

**Begge nøklene er håndsatt, ikke SDK-genererte.** Verifisert mot begge
installerbare SDK-er: `grep -rl usesPermissions` gir null treff i
byggeverktøyene til 4.17 og 4.44, `generate_appinfo.py` er funksjonelt identisk
i de to, og 4.44 er nyeste på alle kanaler — en SDK-oppgradering ville ikke
hjulpet. Men SDK-en kopierer ukjente nøkler i `pebble`-blokka rett videre, så
begge **havner ordrett i `appinfo.json` i `.pbw`-en**. Bekreftet ved å pakke ut
bygget.

Det betyr at vi stempler et flagg SDK-en selv ikke lager. Kommer en SDK som
genererer `manifestVersion` på egen hånd, skal vår håndsatte linje ut — ellers
risikerer vi å overstyre den. Og siden emulatoren ikke har tillatelsesmodellen,
er telefonen eneste sted dette kan prøves på ordentlig.

### Når noe nektes

Et avslag er ikke det samme som en feil: det endrer seg ikke av seg selv, og det
er noe brukeren kan gjøre noe med. Derfor skiller facet dem, og slutter å prøve
på nytt når svaret er nei.

| Vises | Betyr |
|---|---|
| `GPS?` | ingen posisjonsfiks ennå — prøver videre |
| `LOC!` | posisjon **nektet** — gir seg |
| `NET?` | nettet svarer ikke — prøver videre |
| `NET!` | nettilgang **nektet** — gir seg |
| `PERM` (puls/skritt) | helsedata nektet |
| `--` (puls/skritt) | helsedata utilgjengelig av andre grunner |

`?` er noe å vente ut, `!` er noe å gå og fikse. `!` måtte legges til i
`FONT_ANTONIO_22` sitt tegnsett — uten `rm -rf build` ville etikettene blitt
tegnet som `LOC` og `NET`, helt stille, siden waf ikke invaliderer fontcachen.

Der telefonappen støtter det, spør JS-siden med
`Pebble.permissions.query()` **før** den bruker radio på en forespørsel som
likevel blir blokkert. Kallet er funksjonsdetektert, så eldre telefonapper er
upåvirket.

`tools/test_permissions.js` kjører de seks veiene på verten — avslag og feil,
for både posisjon og nett. Emulatoren kan ikke nå dem: `pypkjs` har ingen
tillatelsesmodell, så et avslag inntreffer aldri der.

## Datakilder

| Felt | Kilde | Status |
|---|---|---|
| Tid, dato | `tick_timer_service` (MINUTE_UNIT) | live |
| Batteri | `battery_state_service` | live |
| Puls, skritt | `HealthService` | live på klokka, tomt i emulator |
| Vær | `src/pkjs/index.js` → Open-Meteo | live, verifisert i emulator |

Bluetooth vises som `LINK` i den **øverste** blokka når telefonappen er
tilkoblet, og blokka står helt tom når den ikke er det — et brutt samband
leser da som et fravær i stedet for enda en etikett å tolke.

Ved brudd vibrerer klokka, hvis innstillingen tillater det. Den utløses bare
på overgangen tilkoblet → frakoblet, og `s_connected` seedes fra
`connection_service_peek_pebble_app_connection()` *før* abonnementet, slik at
urskiva ikke vibrerer når den lastes mens telefonen allerede er utenfor
rekkevidde.

Første forsøk brukte 60 ms, og brukeren merket ingenting. Antagelsen om at
motoren trengte tid på å komme opp i turtall gjaldt en roterende ubalansert
masse; Time 2 bruker en **lineær resonansaktuator**, som når full amplitude
langt raskere. 60 ms er derfor ikke umulig i prinsippet, men det gir bare noen
titalls millisekunder på full styrke — lett å gå glipp av på en løs reim.
`kort` er nå 150 ms og `lang` bruker `vibes_short_pulse()`, så brukeren kan
skru opp selv i stedet for at vi gjetter én riktig verdi.

`buzz()` er det ene stedet som avgjør om klokka får vibrere, så både
BT-varselet og timesignalet arver Quiet Time-regelen SDK-en ber om.

Det er ingen debounce: et kort brudd som straks kobler seg opp igjen gir en
vibrering. Blir det støyende i praksis er en AppTimer-debounce en liten
tilleggsendring.

## Innstillinger

Panelet er bygget med **Clay** (`pebble-clay`, `src/pkjs/config.js`), som
krever `enableMultiJS` — den var allerede på. Sju innstillinger:

| Innstilling | Valg | Virker |
|---|---|---|
| Datoformat | **stjernedato** (standard) / `DD.MM.YYYY` / `MM.DD.YYYY` / `YYYY-MM-DD` | klokka bytter format |
| Temperatur | Celsius / Fahrenheit | telefonen ber Open-Meteo om enheten |
| Vibrering ved brudd | av / kort / lang | `buzz()` på klokka |
| Timesignal | av / på | sjekk på `tm_min == 0` i tick-handleren |
| Fargepalett | Galaxy Class / Intrepid Class / Cardassian / Red Alert / Emergency Power | bytter bakgrunn og tekstfarger |
| Dark mode | av / på | bytter bakgrunn, ikonsett og tekstfarger |
| Dobbelt håndleddsvipp | av / på | viser neste alarm i 5 s |

12/24-timers visning står med vilje **ikke** her — den leses av klokkas egen
innstilling, se avsnittet over.

Alle sju persisteres på klokka (`PKEY_DATE_FORMAT` og utover), så de
overlever en omstart uten å vente på telefonen. Clay sender select-verdier som
strenger og toggles som byte, så mottakssiden godtar begge former i stedet for
å anta én.

Temperaturen konverteres av Open-Meteo via `temperature_unit` i URL-en, ikke på
klokka — ett felt i stedet for regnestykke og avrundingsregel i C. Enheten
sendes med som egen nøkkel så klokka vet hvilken suffiks den skal skrive.

Timesignalet trenger ikke eget abonnement: `tick_handler()` kjører allerede på
`MINUTE_UNIT`.

Værhentingen bruker Open-Meteo, som ikke krever API-nøkkel, og henter hver
30. minutt. Siste måling lagres med `persist_write_int`, så den overlever en
omstart av urskiven i stedet for å blanke ut.

Værtilstanden vises som en forkortelse på maks fem tegn ved siden av ikonet.
Elleve tilstander skilles: `CLEAR`, `PTCLD`, `CLDY`, `FOG`, `DRIZL`, `RAIN`,
`FZRN`, `SNOW`, `SHWR`, `SNSH`, `STRM`. Ikonet er signalet man leser i et
øyekast; teksten er det som faktisk skiller yr fra underkjølt regn.

Forkortelsene er valgt etter **målt bredde, ikke tegnantall** — `W` er nesten
dobbelt så bred som `I` i Antonio, så `SHWRS` (53 px) og `SNSHW` (54 px) ble
avkuttet mens fem-tegns `CLEAR` (46 px) står fint. `tools/measure_text.py`
måler en kandidat mot 48 px-budsjettet før den tas i bruk.

WMO-kodene fra Open-Meteo mappes i `src/pkjs/index.js`, og
`tools/test_conditions.js` går gjennom alle 28 dokumenterte koder pluss
udokumenterte verdier. Mappingen er et dusin tallintervaller, altså akkurat
den formen der en av-med-én feiler stille: den krasjer ikke, den viser bare
regn når det snør.

Feilene er synlige på klokka i stedet for å se ut som «ingen data ennå»:
`GPS?` betyr at posisjon ikke kunne hentes, `NET?` at Open-Meteo ikke svarte,
og `--` at ingenting har kommet inn ennå. Feiltilstander lagres ikke, så de
kommer ikke tilbake etter en omstart og utgir seg for å være dagens vær.

Telefonsiden prøver på nytt tre ganger med ett minutts mellomrom før den gir
opp, og husker siste posisjon i `localStorage` — en halvtimegammel posisjon er
mer enn presis nok for vær, og slår å stå uten. Tidsavbruddet for posisjon er
30 s, siden en kald GPS-fiks innendørs sjelden rekker 15.

Været er nå verifisert ende-til-ende i emulatoren: `pypkjs` kjører
telefonkoden, henter posisjon og svar fra Open-Meteo, og verdiene lander på
skjermen. Puls og skritt er fortsatt tomme der, siden emulatoren ikke har
helsedata.

## Robusthet

Gjennomgått for stabilitet og sikkerhet. Det som ble funnet og fikset:

**Manglende bakgrunn tok ned urskiva.** `graphics_draw_bitmap_in_rect()` med
en `NULL`-bitmap krasjer — verifisert ved å tvinge `s_background` til `NULL`
og se at emulatoren sluttet å svare, mot en kontroll med ekte bakgrunn som
virket. Bakgrunnen er den største allokeringen på heapen (~22 KB) og dermed
den som først feiler under press. Nå tegnes hvit bunn i stedet, så verdiene
er fortsatt lesbare. Fontene har tilsvarende fallback til systemfonter.

**Urimelig temperatur tømte feltet.** `°` er to byte i UTF-8, så en sekssifret
verdi ble avkuttet midt i tegnet og etterlot ugyldig UTF-8 — som renderen
dropper stille, slik at feltet ble stående tomt. Verdien klemmes nå til
−99…199. Grensen er satt etter hva som faktisk rendres, ikke etter `int32`:
`100°C` er 48 px av 49, mens `999°C` flyter over, fordi `1` er en smal glyf i
Antonio og `9` ikke er det.

**`layer_mark_dirty()` uten `NULL`-sjekk** i tre av fem tilbakekall. Vanskelig
å nå i praksis, men inkonsekvent med de to som sjekket. Nå sjekker alle.

**AppMessage-innboksen** er hevet fra 128 til 256 byte. 128 holdt til dagens
meldinger, men Clay sender alle innstillingene i én ordbok, så et større
panel ville begynt å droppe meldinger stille i stedet for å feile høylytt.
`app_message_deregister_callbacks()` er lagt til i `deinit()`.

Sikkerhetsmessig er angrepsflaten liten: URL-en bygges av tall som er
`parseFloat`-et og `isNaN`-sjekket, så ingen injeksjon; trafikken går over
HTTPS; det finnes ingen API-nøkkel å lekke. Innstillinger fra telefonen
`atoi`-es og faller tilbake til trygge standardverdier ved søppel. Posisjonen
lagres i `localStorage` på telefonen og sendes kun til Open-Meteo — det er
iboende i det å ha vær i det hele tatt, men verdt å vite.

## Bygg

```bash
cd watchfaces/lcars-readout
pebble build                      # -> build/lcars-readout.pbw
pebble install --emulator emery   # krever X-display
```

Sist bygde `.pbw` ligger i `dist/lcars-readout.pbw` og kan installeres direkte
på klokka via Pebble-telefonappen.

Bygget med `pebble-tool` 5.0.39 og Pebble SDK 4.17, target `emery`.
Ressurser 14 444 B / 256 KB, statisk RAM 4 508 B / 128 KB
(pluss ~22 KB heap for bakgrunnsbitmapen).

### Fallgruve: `enableMultiJS` og navnet på JS-bunten

Uten `"enableMultiJS": true` i `package.json` — og et `wscript` som sender
`js_entry_file` til `pbl_bundle` — havner telefonkoden i `.pbw`-en som
`src/pkjs/index.js`. Telefonen ser etter `pebble-js-app.js`, finner den ikke,
og **kjører aldri JS-en i det hele tatt**. Alt annet fungerer, så symptomet er
at bare vær mangler mens klokke, batteri og helse er i orden.

Byggeloggen sier det rett ut — `enableMultiJS is not enabled for this project
and pebble-js-app.js does not exist` — men den drukner blant andre advarsler.
Sjekk `unzip -l build/*.pbw`: ligger det en `pebble-js-app.js` der, kjører
JS-en; ligger det en `index.js`, gjør den det ikke.

`wscript` må være SDK-ens JS-variant (`pebble new-project --javascript`), som
bruker `pbl_build(..., bin_type='app')` og `js_entry_file='src/pkjs/index.js'`.

### Fallgruve: `characterRegex` og waf-cachen

Endrer du `characterRegex` på en font i `package.json`, ser ikke waf det som
en grunn til å bygge fonten på nytt — TTF-en er jo uendret. Bygget lykkes, men
med den gamle glyffsamlingen, og tegn du nettopp la til rendres som ingenting.
Kjør `rm -rf build` etter slike endringer. Her gikk ressursbudsjettet fra
13 688 til 13 797 B først etter et rent bygg, som var beviset på at fire nye
glyffer faktisk kom med.

### Fallgruve på Linux uten IPv6

`pebble install --emulator` feiler med `[Errno 111] Connection refused` fordi
`pypkjs` binder websocket-serveren til IPv6. Fiks ved å endre
`pywsgi.WSGIServer(("", self.port), ...)` til `("0.0.0.0", self.port)` i
`pypkjs/runner/websocket.py`. Må gjentas etter hver reinstallasjon av
`pebble-tool`.
