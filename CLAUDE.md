# Pebble-watch-faces — notater for Claude Code

Dette repoet samler *alle* Pebble-watchfaces brukeren lager, ikke bare ett
prosjekt. Hold konvensjonen nedenfor når du legger til nye watchfaces.

## Konvensjon

- Ett watchface = én mappe under `watchfaces/<kebab-case-navn>/`, og er et
  helt selvstendig Pebble SDK-prosjekt (eget `package.json`, `wscript`,
  `src/`, `resources/`).
- Target-plattform er som hovedregel `emery` (Pebble Time 2, 200×228 px,
  farge, avrundede hjørner). Vurder ekstra plattformer
  (`basalt`/`chalk`/`diorite`) per prosjekt ved behov for
  bakoverkompatibilitet.
- Ikke kopiér kode/CSS/assets fra andre sin Pebble-watchface-repoer uten å
  sjekke lisens først — flere populære referanseprosjekter (f.eks.
  `AKlitbo/pebble-watchfaces`) er lisensiert PolyForm Noncommercial og er
  *ikke* fritt gjenbrukbare i andre prosjekter. Bruk dem kun som visuell
  inspirasjon, ikke som kildekode.

## Byggverktøy

- Bygges med [`pebble-tool`](https://github.com/pebble-dev/pebble-tool)
  (Rebble-forket), SDK 4.44. (LCARS Readout lå på 4.17 til og med v1-kandidaten
  før alarmvisningen; alarm- og touch-API-ene finnes bare fra 4.44.)
- Standard flyt: `pebble build`, deretter `pebble install --emulator emery`
  eller installasjon på fysisk klokke via Pebble-telefonappen.

### Kjente fallgruver ved oppsett (Linux)

- `pebble sdk install latest` kan rapportere feil-exit-kode selv om
  installasjonen faktisk lyktes ("already installed"-tilfellet) — sjekk
  faktisk SDK-status før du konkluderer med feil.
- Sjekk hvilken versjon `latest` gir før du bygger — den flytter seg (var 4.44 i
  desember 2026). Eldre versjoner installeres eksplisitt: `pebble sdk install 4.17`.
- Ufullstendige SDK-installasjoner (manglende toolchain-mappe) krever
  avinstallering + reinstallering.
- `pebble sdk activate <versjon>` skjer ikke alltid automatisk etter
  installasjon — kjør eksplisitt.
- Telefonsimulatoren (`pypkjs`) binder til IPv6 som standard, og
  `pebble install --emulator <platform>` feiler med "connection refused" på
  verter/kjerner uten IPv6. To steder må patches: `pypkjs/runner/websocket.py`
  (`WSGIServer(("", port))` → `("0.0.0.0", port)`) og
  `pebble_tool/util/phonesim.py` (`ws://localhost:` → `ws://127.0.0.1:`).
- Foreldede `qemu-pebble`-prosesser slåss om samme flash-fil og gir
  `TimeoutError` på alt. Drep alle før du starter en ny emulator.
- `pebble send-app-message` med **flere** `--int`-nøkler i samme kall kan stille
  droppes. Send én nøkkel per kall.
- Emulatoren kan **ikke** simulere touch. `emu-tap` er akselerometer; det finnes
  ingen `emu-touch`, og ingen måte å sette en alarm. `emu-permission` finnes, men
  bare for `WatchMicrophone`.
- **Touch virker ikke i watchfaces i det hele tatt** — firmware holder det
  tilbake med vilje («intentionally restricted to watchapps»). SDK-headeren
  villeder: den omtaler `non_navigational` som «unarmed contact on the idle
  watchface». `touch_service_is_enabled()` svarer `true` likevel, og baklyset
  tenner av systemet, så ingen av delene er tegn på at facet får trykket. Bruk
  `accel_tap_service_subscribe()` i stedet; den virker (verifisert med `emu-tap`).
- `pebble emu-accel custom` tar fila **posisjonelt**, ikke som `--file`, selv om
  kommandoens egen hjelpetekst sier `--file`. Den motsier seg selv.
- `emu-accel custom` lar akselerometeret bli stående på filas **siste** prøve.
  Ender fila i en spike, spiker den for alltid. Nullstill med
  `emu-accel gravity-z` mellom forsøk — ellers viser en før/etter-sammenligning
  null endring fordi tilstanden alt var utløst, ikke fordi den ikke ble det.
- Injiserte accel-prøver får ikke brukbare `AccelData.timestamp`. Dater prøver
  ut fra batchens ankomsttid hvis logikken er tidsavhengig.
- Emulatoren krever et aktivt X-display — headless miljøer kan bygge
  (`pebble build`), men ikke starte emulatorvinduet.

## Valgfritt akselerasjonsverktøy

[`coredevices/pebble-watchface-agent-skill`](https://github.com/coredevices/pebble-watchface-agent-skill)
er en offisiell Claude Code-skill fra Core Devices (Pebble) for å generere
komplette watchface-prosjekter fra en tekstbeskrivelse, bygge med QEMU og ta
skjermbilder automatisk. Den er *ikke* vendoret inn i dette repoet (mangler
eksplisitt lisensfil) — klon den separat i et eget miljø med SDK/QEMU
installert hvis du vil bruke den til å generere eller bygge et watchface,
og kopiér kun det ferdige, egenproduserte resultatet inn i
`watchfaces/<navn>/` her.
