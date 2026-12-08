# Lägg upp RUT på GitHub

Packa upp ZIP-filen och öppna Terminal i mappen `rut-seglingsklocka`, där
`README.md`, `.github` och `firmware` ligger. Skapa ett tomt repository på
GitHub.com och kopiera dess HTTPS-adress. Kör följande och byt ut adressen:

```bash
git init -b main
git add .
git status --short
git diff --cached --stat
git commit -m "Importera RUT Seglingsklocka 1-3 och Gotlandssimulatorn"
git remote add origin https://github.com/DITT-KONTO/rut-seglingsklocka.git
git push -u origin main
```

Kontrollera före commit att `wifi_config.h` saknas i den listade ändringen.
Efter push finns kontrollerna under **Actions → Verifiera RUT**. Jobbet
`package` kontrollerar arkivet och testmottagaren. Jobbet `firmware`
installerar ESP32 3.3.12, hämtar Arduino-biblioteken och kompilerar klockan med Wi-Fi-mallen.

Om repositoryt redan innehåller projektet, börja från en klon och en ny
gren. Kopiera in uppdateringen, ersätt den tidigare firmwaremappen och
ta bort de tidigare bibliotekskopiorna under `dependencies/` och granska
`git status` innan du gör en commit. Rensa bort supersederad
GitLab-konfiguration och gamla GitLab-uppdateringsguider om grenen ska
motsvara denna distribution. Använd en vanlig push och en pull request.

[GitHubs guide för import av lokal kod](https://docs.github.com/en/migrations/importing-source-code/using-the-command-line-to-import-source-code/adding-locally-hosted-code-to-github)
