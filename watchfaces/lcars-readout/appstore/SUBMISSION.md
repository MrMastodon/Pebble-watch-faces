# Innsending til Rebble

<https://dev-portal.rebble.io/submit>

Alt skjemaet ber om ligger i denne mappa. Feltene under er i den rekkefølgen
portalen viser dem.

## Felt

| Felt | Verdi |
|---|---|
| Watchface Name | `LCARS Readout` |
| App Type | Watchface |
| App Category | Daily |
| Special Permissions | **ikke** kryss av for timeline — facet bruker den ikke |
| Description | lim inn `description.txt` (1401 av 1600 tegn) |
| Website | `https://github.com/MrMastodon/Pebble-watch-faces` |
| Source URL | `https://github.com/MrMastodon/Pebble-watch-faces` |
| Hide my app | la stå av |
| Release Notes | lim inn `release-notes.txt` |
| App Binary | `../dist/lcars-readout.pbw` (nå **1.0.3**) |

## Bilder

| Felt | Fil | Mål |
|---|---|---|
| Large icon | `largeicon.png` | 576×576 |
| Small icon | `smallicon.png` | 192×192 |
| Appstore Banner | `banner.png` | 720×320 (valgfritt for watchfaces) |
| Screenshots → Emery | `screenshots/emery-1` … `emery-5` | 200×228 hver |

Bare **Emery**-fanen skal fylles. Facet bygges ikke for andre plattformer, så
la de andre stå tomme — en tom fane er ikke en feil.

Målene er hentet fra portalens egne malbilder, som oppgir dem selv:
`dev-portal.rebble.io/res/img/{largeicon,smallicon,newappbanner}.png`.

Skjermbildene er usminkede PNG-er rett fra emulatoren i full oppløsning.
Veiledningen krever at de **ikke** har ramme rundt, og det har de ikke.

## Hvis du alt har lastet opp en versjon

Da er det en **ny utgivelse** på den samme appen, ikke en ny innsending. Tre
felt skal røres:

| Felt | Hva |
|---|---|
| App Binary | `../dist/lcars-readout.pbw`, nå 1.0.3 |
| Description | `description.txt` på nytt — den har fått avsnittet om Look to Light og krediteringen |
| Release Notes | `release-notes.txt` på nytt |

**Ikonene, banneret og skjermbildene er uendret** og skal ikke lastes opp igjen.
Look to Light endrer ingenting på skjermen, så de fem bildene stemmer fortsatt.

Utgivelsesnotatet beskriver hele spranget fra 1.0.0, ikke bare siste finpuss.
Har du aldri fått lastet opp noe, er dette i stedet den første innsendingen —
da gjelder tabellen øverst, og notatet kan begynne med «First release.»

## Kreditering

Beskrivelsen krediterer **John Metsn** for blikk-gjenkjenningen, som er
`look-to-light` under MIT. Den linja må bli stående — MIT krever at
opphavsmerket følger med når koden distribueres, og en `.pbw` bærer ikke
lisensfiler selv. Lisensteksten ligger i `../third-party/`.

## Det du bør vite før du sender

**Versjonen kan ikke brukes om igjen.** Rebble godtar en utgivelse bare hvis
versjonen er høyere enn alle tidligere publiserte. Pakka står nå på `1.0.3`.
Har du ikke lastet opp en tidligere enda, laster du bare opp denne — tallet trenger ikke være sammenhengende, bare stigende.

**UUID-en er `c5b28b21-c964-45e1-89ae-f9dff105b461`** og må være unik i
butikken. Den er generert for dette prosjektet, ikke arvet fra en SDK-mal.

**Skjermbilde 2 viser kikket**, altså tilstanden etter dobbelt håndleddsvipp.
Den varer i fem sekunder på klokka, så bildet er tatt med et bygg som holder
den framme. Tilstanden er ekte; bare varigheten er endret for å fange den.

**Navnet.** LCARS og Star Trek er varemerker som tilhører Paramount. Beskrivende
bruk i en gratis fan-laget watchface er vanlig i Pebble-butikken, og `Star Trek`
står ikke i tittelen eller på banneret — men det er din avgjørelse, ikke min.
Palettnavnene er skipsklasser av samme grunn.

## Etter innsending

Facet er bygget for SDK 4.44 og krever firmware 4.44.3 eller nyere, altså en
Pebble Time 2. Det er verdt å nevne hvis noen spør hvorfor den ikke dukker opp
på eldre klokker.
