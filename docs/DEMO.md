# Demonstrera aktuell version

1. Starta befintlig simulator/Signal K. Kontrollera NMEA på rut.local TCP 10110.
2. Starta `python3 scripts/ap_debug_server.py` på Pi:n.
3. Starta klockan med Wi-Fi-uppgifterna i wifi_config.h.
4. Kontrollera RACE/CUISE, instrumentförstoring och status/debug.
5. Växla till AP med kort BOOT-tryck. Tryck +1 och −1 en gång var och invänta Loggat.
6. Tryck TACK, välj BABORD respektive STYRBORD. Kontrollera motsvarande loggrader.
7. Prova TACK → AVBRYT; inga kommandorader ska tillkomma.
8. Växla till AP AV/PA. Prova AUTO med bekräftelse, STANDBY, KURS och VIND. Kontrollera simulerad status och logg.
9. Prova PWR-ljusstyrka och håll BOOT cirka två sekunder för klockläge med Wi-Fi av.

Klocktid måste först ha synkats från NMEA. Vid kallstart utan data är tid inte tillgänglig.
Datalarmet övervakar SOG/COG med fem sekunders gräns och maxvolym; kort BOOT tystar larmet.
Utan nätverk/data i 60 sekunder begär programmet en omstart. Vid fortsatt fel efter omstart visas
felsida; fem minuters inaktivitet i felsäkert läge leder till avstängning enligt firmware.
Klockläge pausar nätverksbevakning och datalarm. Verifiera dessa beteenden på hårdvaran.
