# AP-debug och loggning

RUT 1-3 skickar testsignaler via TCP 10111 till `scripts/ap_debug_server.py`
på `rut.local`. Mottagaren loggar dem och simulerar AUTO/STANDBY och
KURS/VIND i minnet. Vid start är status STANDBY/KURS. Servern har ingen
gatewayanslutning och skickar inga styrsignaler till båten.

| Knapp eller åtgärd | Rad på TCP, avslutad med LF |
| --- | --- |
| +1 / −1 | `AP_DEBUG COURSE +1` / `AP_DEBUG COURSE -1` |
| TACK → BABORD / STYRBORD | `AP_DEBUG TACK PORT` / `AP_DEBUG TACK STARBOARD` |
| AUTO → BEKRÄFTA | `AP_DEBUG ENGAGE` |
| STANDBY | `AP_DEBUG STANDBY` |
| KURS / VIND | `AP_DEBUG MODE COMPASS` / `AP_DEBUG MODE WIND` |
| Läs status | `AP STATUS` |

Kurs- och slagkommandon kvitteras med `OK LOGGED`. Ändring av simulerat läge
ger exempelvis `OK LOGGED ON=1 MODE=0`. Statusfrågan ger `OK STATUS ON=1 MODE=0`.
`ON=0/1` betyder STANDBY/AUTO och `MODE=0/1` betyder KURS/VIND. Kvittensen
avser testmottagaren. Visad COG kommer från NMEA-instrumentdata.

## Starta mottagaren

Kör från projektroten på Pi:n:

```bash
python3 scripts/ap_debug_server.py
```

Följ loggen med `tail -f scripts/ap_commands.log`. Servern lyssnar på TCP 10111
och använder Python 3:s standardbibliotek. Klistra vid behov in Pi:ns lokala
gränssnitts-IP som värde till `--host`. Loggen roteras vid 5 MB. Ctrl+C
stoppar mottagaren. Simulatorns UDP 10111 kan köras samtidigt.

## Prova utan klocka

```bash
printf 'AP STATUS\nAP_DEBUG ENGAGE\nAP STATUS\nAP_DEBUG STANDBY\n' | nc -w 2 rut.local 10111
```

På klockan ligger TCP-sändningen i nätverkstasken. Ett försök åt gången
kan pågå. Ett uteblivet svar kan betyda att raden nådde Pi:n men att
kvittensen försvann. Kontrollera loggen innan du upprepar provet.
