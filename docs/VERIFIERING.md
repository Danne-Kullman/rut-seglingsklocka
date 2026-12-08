# Testplan och status

## Kontroller i detta paket

`python3 tools/check_package.py` kontrollerar filer, Python/JSON, simulatorns NMEA-kontrollsummor,
överensstämmelse mellan fristående/inbäddad simulator samt Bash-syntax.
`python3 -m unittest discover -s tests -v` provar TCP-mottagaren lokalt: debugkommandon, simulerad status mellan anslutningar,
delade/sammanfogade rader, okända kommandon, för lång och ofullständig rad samt loggning.
GitHub Actions har ett jobb för dessa kontroller och ett separat jobb för ESP32-kompilering.

## Verifierat för RUT 1-3

Paketkontrollen och sex TCP-tester godkändes i en ren Git-kopia. Ett lokalt
prov tog emot tio NMEA-datagram med giltiga kontrollsummor och läste
position och bana från simulatorns `/api`.

ESP32-bygget för den samlade versionen, körning av arbetsflödet på GitHub,
installation på Pi med Signal K och prov på fysisk klocka återstår.

## Manuellt acceptanstest – återstår

| Test | Förväntat resultat |
|---|---|
| Verify i Arduino IDE | Kompilering utan fel med Arduino_DriveBus 1.0.1, GFX Library for Arduino 1.6.9 och ESP32 3.3.12 |
| RACE/CUISE | Samtliga värden syns; touchförstoring fungerar |
| PWR och BOOT | Ljusstyrka, lägesbyte, mute och klockläge fungerar |
| +1, −1, BABORD, STYRBORD | Exakt en COMMAND-loggrad per accepterat tryck och Loggat på skärmen |
| AUTO → BEKRÄFTA, STANDBY, KURS/VIND | Status i AP AV/PA följer den simulerade statusen i TCP-svaret |
| TACK → AVBRYT | Ingen COMMAND-loggrad |
| Snabba tryck | Tryck medan sändning pågår ignoreras; ingen efterföljande gammal kö |
| Stoppa TCP-mottagaren | Anslutningsfel, ingen automatisk omsändning |
| Förlorad kvittens | Okänt resultat visas; kontrollera Pi-loggen |
| Wi-Fi av/klockläge | Inga nya kommandon; gamla väntande kommandon återspelas inte |
| NMEA samtidigt | Instrument fortsätter uppdateras efter kort debugförsök |
| Fem sekunder gamla SOG/COG | Larm; mute fungerar |
| Långvarigt nätverksfel | Omstart/felsida/avstängning enligt dokumenterad logik |

Ingen fysisk klocka, EV100 eller gateway har provats här. Användarens tidigare fungerande
version är utgångspunkt, men bevisar inte att denna AP-debugrelease fungerar på hårdvaran.
