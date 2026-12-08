# Ändringslogg

## 2026-12-08 – RUT 1-3 för GitHub

- Aktuell ESP32-kod och kortprofil från arbetsytan RUT 1-3.
- Flyttbar VS Code-arbetsyta och Arduino CLI-byggning. Setup hämtar Arduino_DriveBus 1.0.1 och GFX Library for Arduino 1.6.9.
- AP-testmottagare med simulerad AUTO/STANDBY och KURS/VIND. Gotlandsgeneratorn och installationsskripten är oförändrade.
- GitHub Actions för paketkontroll, TCP-tester och firmwarebygge.
- Wi-Fi-mall med platshållare. Lokala inställningar och tidigare byggfiler ingår inte.

## 2026-12-03 – samlad AP-debugversion

- En aktuell sketch ersätter tre tidigare firmwareversioner i filstrukturen.
- AP-knappar skickar debugtext till rut.local TCP 10111; Pi loggar och kvitterar.
- TACK får babord/styrbord och avbryt. Ingen skarp EV100-styrning.
- Wi-Fi-konfiguration separat och Git-ignorerad, med exempelmall.
- Två använda bibliotek bevarade; ES8311-filer samlade bredvid .ino.
- README, installationsguide, testplan, Word-handledning och GitLab CI uppdaterade.
- Simulator, media och nätverkskonfiguration bevarade. Historik finns kvar i Git.
- Full ESP32-kompilering och prov på fysisk klocka återstår.
