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
| Batteri | x 0–50, y 182–197 (Antonio 16) |
| Værikon | x 55, y 160, 17×17 |
| Værtilstand | x 74–121, y 159–174 |
| Temperatur | x 74–121, y 200–216 |
| Puls | x 147–198, y 159–174 |
| Skritt | x 147–198, y 200–216 |
| LINK (BT) | x 0–50, y 4–19 (Antonio 16) |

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

Batteriet ligger i den **røde** blokka (y 174–200), ikke den nederste — det er
langt lettere å lese mot den fargen. De to venstre verdiene deler x74 og de to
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

## Palett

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
| `FONT_ANTONIO_16` | batteriprosent, LINK, AM/PM, NEXT ALM | `[0-9%AEIKLMNPRTX-]` |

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

## Neste alarm (dobbelttrykk)

Dobbelttrykk på klokka bytter datofeltet med neste alarm i fem sekunder, og
`STARDATE`-etiketten med `NEXT ALM`. Av/på i innstillingspanelet, default på —
et dobbelttrykk gjorde ingenting før, så den endrer ingenting før man trykker.

Krever **SDK 4.44** for `alarm_service_peek_next()`, som ikke finnes i 4.17.

**Utløseren er akselerometeret, ikke touchskjermen.** Touch ble prøvd først og
virker ikke: Pebbles Touch-guide sier at «touch input is currently not supported
in watchfaces … touch is intentionally restricted to watchapps». Bekreftet på
klokka med et diagnosebygg — abonnementet gikk gjennom,
`touch_service_is_enabled()` svarte `true`, og det kom **null** hendelser.
SDK-headeren villeder her: den dokumenterer `non_navigational` som «unarmed
contact on the idle watchface», altså som om urskiver får trykk. At baklyset
tenner er heller ikke noe tegn — systemet gjør det uansett.

Å banke på skjermen registreres like fullt, bare gjennom akselerometeret. Gesten
er den samme; det er sensoren som leser den som er byttet.

**Bekreftet på klokka:** et ekte alarmklokkeslett vises. Det var det siste som
ikke kunne prøves noe annet sted — emulatoren kan ikke sette en alarm.

Verdt å vite om gesten: på `Firm` krever et bank mot kassen hardt trykk, men to
raske håndleddsvipp utløser den lett. Akselerometerets tap-detektor reagerer på
begge. To vipp innenfor 500 ms er en bevisst bevegelse, så vanlig bruk skal ikke
treffe den — men viser det seg at kikket dukker opp av seg selv, er filtrering
på z-aksen neste steg: et bank på urskiven treffer vinkelrett, mens vipp og
armbevegelser i hovedsak er x og y.

### Følsomhet

Firmware-detektoren har fast terskel, og SDK-en eksponerer ingen måte å endre
den på — `accel_tap_service_subscribe()` tar bare en handler. Den krever et
bestemt bank. Derfor er innstillingen firetrinns:

| Nivå | Hvordan | Kostnad |
|---|---|---|
| Off | — | — |
| **Firm** (standard) | firmwarens egen detektor | ingen |
| Medium | rådata, 1500 mG over hvile | vekker facet 4×/sek |
| Light | rådata, 900 mG over hvile | vekker facet 4×/sek |

De to myke leser akselerometeret selv ved 100 Hz. Det tar facet fra én vekking
i minuttet til fire i sekundet, så kostnaden er noe man velger, ikke noe alle
betaler. Terskelen måles på avviket fra hvilegravitasjon, ikke på absoluttverdi,
så gesten virker uansett hvilken vinkel håndleddet står i.

Prøvene dateres **bakover fra batchens ankomst**, ikke fra
`AccelData.timestamp`. En batch på 25 ved 100 Hz spenner 240 ms — halve
dobbelttrykk-vinduet — og emulatoren fyller ikke feltet med noe brukbart for
injiserte data. Utregning fra ankomst er deterministisk og avhenger ikke av at
SDK-en fyller et felt.

Pebble har ingen dobbelttrykk-gjenkjenner, så paringen ligger i
`src/c/alarm_peek.h` som en ren funksjon med **500 ms** vindu — romsligere enn
de 300 en touchskjerm ville fått, fordi to bank på en klokke lander lenger fra
hverandre enn to fingertrykk, og akselerometeret legger på egen deteksjonstid.
Den nullstiller seg ved treff, så et raskt trippelbank gir ett par og ikke to.

Etiketten er malt inn i illustrasjonen, så kikket maler over den: nøyaktig
`x63..126, y92..103`. Det er null klaring — den oransje blokka slutter på x62
og den røde baren starter på x127 — så rektangelet må treffe eksakt. Målt i
emulatoren: null piksler endres utenfor feltet.

`NEXT ALM` ble valgt fordi `NEXT ALARM` er 65 px i et 64 px felt. 51 px er
praktisk talt samme bredde som `STARDATE` (50 px), så etiketten har samme
visuelle vekt som den den erstatter.

Alarmtiden formateres gjennom `clock_format_12h()`, samme vei som klokka, så
kikket følger 12/24-timersvalget i stedet for å finne på sitt eget. Uten alarm
satt vises `--:--`.

Touch-abonnementet holdes bare mens funksjonen er på, og
`touch_service_is_enabled()` sjekkes først, så vi aldri abonnerer på en klokke
uten touchskjerm. Sensoren skanner uansett kontinuerlig for å slå på baklyset,
så abonnementet legger ikke til en sensor som ellers ville vært av.

Hele veien er verifisert i emulatoren. Med `emu-tap` for firmware-veien og
`emu-accel custom` for den myke: to bank på 2200 mG — under firmware-terskelen —
utløste kikket på Light. To tap utløste kikket,
`NEXT ALM` og `--:--` ble tegnet, og etter fem sekunder var datoen tilbake med
null pikslers avvik. Tidsvinduet måtte settes midlertidig vidt under den testen,
siden to `emu-tap`-kall ikke rekker 500 ms — selve paringen dekkes i stedet av
`tools/test_alarm_peek.c` på verten.

**Det emulatoren ikke kan:** sette en alarm, så bare `--:--`-grenen er sett her.
Den daterer heller ikke injiserte prøver troverdig, så paringen måtte prøves med
to separate `emu-accel`-kall og et midlertidig vidt vindu; selve
tidsberegningen dekkes av verttesten.

**Fallgruve ved testing:** `emu-accel custom` lar akselerometeret bli stående på
filas siste prøve. Ender fila i en spike, spiker den for alltid, kikket blir
hengende, og en før/etter-sammenligning viser null endring — som ser ut som at
ingenting ble utløst. Nullstill med `emu-accel gravity-z` mellom forsøk, og
sjekk at «før»-bildet faktisk viser datoen.

Touch brukes ikke fordi Pebble ennå ikke leverer touch-hendelser til urskiver.
Blir det tilgjengelig, flyttes gesten til et dobbelttrykk på skjermen —
innstillingspanelet sier det samme til brukeren.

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
krever `enableMultiJS` — den var allerede på. Seks innstillinger:

| Innstilling | Valg | Virker |
|---|---|---|
| Datoformat | `31.12.2026` / `12.31.2026` / `2026-12-31` | klokka bytter `strftime`-mønster |
| Temperatur | Celsius / Fahrenheit | telefonen ber Open-Meteo om enheten |
| Vibrering ved brudd | av / kort / lang | `buzz()` på klokka |
| Timesignal | av / på | sjekk på `tm_min == 0` i tick-handleren |
| Dark mode | av / på | bytter bakgrunn, ikonsett og tekstfarger |
| Dobbelttrykk for alarm | av / på | abonnerer på touch, viser alarm i 5 s |

12/24-timers visning står med vilje **ikke** her — den leses av klokkas egen
innstilling, se avsnittet over.

Alle seks persisteres på klokka (`PKEY_DATE_FORMAT` og utover), så de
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
