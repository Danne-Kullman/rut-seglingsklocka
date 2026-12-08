# Installera och köra simulatorn

## Förutsättningar för full demo

Den befintliga miljön är Raspberry Pi 5 med Debian 13, Python 3, systemd, sudo och globalt installerad Signal K som kan köras av tjänsteanvändaren `signalksim`. Grundskriptet skapar den användaren. Signal K-serverns installation och de externa Node.js-paketen ingår inte i ZIP-filen.

Pi:n behöver annonseras som `rut.local` och erbjuda Wi-Fi-nätet som du anger i klockans lokala `wifi_config.h`. I demomiljön heter nätet RUT. Adressplanen är `192.168.50.0/24`, med Pi:n på `192.168.50.1`. Installationsskripten konfigurerar varken operativsystem, accesspunkt eller mDNS.

Installationsskripten ändrar systemtjänster och konfiguration på Pi:n. Kör dem vid ny installation eller avsiktlig ominstallation. En redan fungerande demo startas med driftkommandona nedan.

## Ny installation

Kopiera repositoryt till Pi:n. Kör från repositoryts rot i denna ordning:

```bash
sudo bash simulator/install/install-rut-simulator.sh
sudo bash simulator/install/install-rut-gotland.sh
```

Grundskriptet kräver kommandot `signalk-server` i en systemgemensam sökväg. Gotlandsskriptet säkerhetskopierar befintlig konfiguration i `/var/backups/rut-gotland-*`, installerar generatorn, ställer in Signal K:s UDP-ingång och kontrollerar karta, Signal K-webb och NMEA TCP. Tjänsterna aktiveras för start vid boot.

## Starta och stoppa befintlig demo

```bash
rut-simulator start
rut-simulator status
rut-gotland status
```

```bash
rut-gotland logs
rut-simulator logs
rut-gotland reset
```

`rut-gotland stop` stoppar bara generatorn och kartan. `rut-simulator stop` stoppar Signal K och Gotlandsgeneratorn. Stoppen tar inte bort automatisk start vid nästa boot.

Tidsfaktor ändras i `/etc/default/rut-gotland`. Kör sedan `rut-gotland restart`. `TIME_SCALE=120` är snabb demo; `TIME_SCALE=1` är verklig förflyttningstid.

## Kontrollera datakedjan

Anslut datorn till RUT och öppna `http://rut.local:8088` och `http://rut.local:3000`. Testa NMEA med:

```bash
nc rut.local 10110
```

Rader som `$GPRMC,...` ska komma löpande. Avsluta med Ctrl+C. Klockan läser denna TCP-ström; Python-generatorns UDP-port är en annan anslutning.

## Direkt Python-körning

`simulator/gotland.py` är extraherad exakt ur installationsskriptets `GOTLAND_PY`-block. Filen kan läsas och köras utan installation på en vanlig dator:

```bash
python3 simulator/gotland.py --preview
python3 simulator/gotland.py --state .local/gotland-state.json --web-port 8088 --udp-host 127.0.0.1 --udp-port 10111 --time-scale 120
```

Använd inte den fristående körningen samtidigt med den installerade tjänsten på samma HTTP-port. Installationsskriptet använder fortfarande sin inbäddade Python-kod. Vid framtida ändringar ska båda kopiorna hållas lika; paketkontrollen upptäcker avvikelser.

Generatorn skickar RMC, GGA, VTG, HDT, VHW, MWV för sann och skenbar vind, MWD, DPT och MTW. Den saknar modell för ström och avdrift; heading motsvarar COG och STW motsvarar SOG. Vattentemperaturen är konstant 15 °C.

## Instrumentlayout och offlinekartor

`config/ip-settings-rut.local-klocka.json` är den sparade layoutfilen. Den innehåller nycklar med prefixet `instrumentpanel`; använd importfunktionen i den instrumentapp som exporterade filen. Den är inte en komplett Signal K-serverkonfiguration och ska inte ersätta `settings.json` på servern.

Den tidigare Word-guiden innehåller instruktioner för Freeboard och nedladdning av MBTiles. Kartpaketen, som tillsammans angavs till cirka 8,6 GB, ingår inte här. Den schematiska kartan på 8088 behöver inga externa kartfiler. Täckning och detaljnivå i nedladdade sjökartsbakgrunder måste kontrolleras lokalt inför offlinevisning.

## Lokal tid

Chrony/NTP har bekräftats fungera i Daniels befintliga miljö. Konfigurationsexempel finns i `config/chrony/`; de installeras inte av de två medföljande skripten. Använd Word-guidens instruktioner när Chrony behöver sättas upp på en ny Pi.

```bash
chronyc tracking
chronyc sources -v
```

Klienter kan ange `192.168.50.1` som NTP-server på UDP 123. Utan extern tidskälla delar Pi:n sin egen klocka; reservdriften garanterar inte korrekt UTC. Klockans instrumentsida använder UTC från NMEA och kräver ingen separat NTP-klient.

## AP-debug parallellt

AP-mottagaren körs separat enligt AUTOPILOT_DEBUG.md på **TCP 10111**.
Generatorn använder **UDP 10111**. Det är ingen portkonflikt.
