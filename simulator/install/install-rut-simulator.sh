#!/usr/bin/env bash
# Installera Signal K:s inbyggda NMEA 0183-testuppspelning som systemtjanst.
# Kor: sudo bash install-rut-simulator.sh
set -euo pipefail

if [[ $EUID -ne 0 ]]; then
  echo 'Kor med: sudo bash install-rut-simulator.sh' >&2
  exit 1
fi

SIGNALK_BIN=$(command -v signalk-server || true)
if [[ -z "$SIGNALK_BIN" ]]; then
  echo 'signalk-server saknas. Installera Signal K globalt forst.' >&2
  exit 1
fi
if [[ "$SIGNALK_BIN" == *[[:space:]\"\\]* ]]; then
  echo 'Signal K maste vara installerat i en sokvag utan blanksteg eller citattecken.' >&2
  exit 1
fi
for tool in systemctl ss runuser; do
  command -v "$tool" >/dev/null || { echo "Kommandot $tool saknas." >&2; exit 1; }
done
if ! command -v sudo >/dev/null || ! command -v visudo >/dev/null; then
  apt-get update
  apt-get install -y sudo
fi

# Tillat omkorning om det ar var egen tjanst som redan anvander portarna.
if ! systemctl is-active --quiet signalk-simulator.service; then
  if ss -H -ltn '( sport = :3000 or sport = :10110 )' | grep -q .; then
    echo 'Port 3000 eller 10110 anvands redan. Stoppa Signal K och kor skriptet igen.' >&2
    echo 'Manuell korning: Ctrl+C i dess terminal.' >&2
    echo 'Befintlig standardtjanst: sudo systemctl disable --now signalk.socket signalk.service' >&2
    exit 1
  fi
fi

if ! id signalksim >/dev/null 2>&1; then
  useradd --system --user-group --home-dir /var/lib/signalk-simulator \
    --shell /usr/sbin/nologin signalksim
fi
install -d -m 0750 -o signalksim -g signalksim /var/lib/signalk-simulator
if ! runuser -u signalksim -- test -x "$SIGNALK_BIN"; then
  echo 'Tjanstens anvandare kan inte kora signalk-server. Anvand en global installation i /usr eller /usr/local.' >&2
  exit 1
fi
runuser -u signalksim -- env PATH=/usr/local/bin:/usr/bin:/bin node --version

cat > /etc/systemd/system/signalk-simulator.service <<EOF
[Unit]
Description=RUT Signal K simulator with NMEA 0183 output
After=network.target

[Service]
Type=simple
User=signalksim
Group=signalksim
WorkingDirectory=/var/lib/signalk-simulator
Environment=HOME=/var/lib/signalk-simulator
Environment=PATH=/usr/local/bin:/usr/bin:/bin
Environment=PORT=3000
ExecStart=$SIGNALK_BIN -c /var/lib/signalk-simulator --sample-nmea0183-data
Restart=on-failure
RestartSec=5
TimeoutStopSec=30
UMask=0027

[Install]
WantedBy=multi-user.target
EOF

install -d -m 0755 /usr/local/bin /etc/sudoers.d
cat > /usr/local/bin/rut-simulator <<'EOF'
#!/bin/sh
set -eu
if [ "$#" -ne 1 ]; then
  echo 'Anvand: rut-simulator {start|stop|restart|status|logs}' >&2
  exit 2
fi
case "$1" in
  start|stop|restart)
    exec /usr/bin/sudo -n /usr/bin/systemctl "$1" signalk-simulator.service
    ;;
  status)
    exec /usr/bin/systemctl --no-pager status signalk-simulator.service
    ;;
  logs)
    exec /usr/bin/sudo -n /usr/bin/journalctl --no-pager -n 80 -u signalk-simulator.service
    ;;
  *)
    echo 'Anvand: rut-simulator {start|stop|restart|status|logs}' >&2
    exit 2
    ;;
esac
EOF
chown root:root /usr/local/bin/rut-simulator
chmod 0755 /usr/local/bin/rut-simulator

# Alla lokala anvandare far bara dessa avgransade administrationskommandon.
SUDOERS_TMP=$(mktemp)
trap 'rm -f "$SUDOERS_TMP"' EXIT
cat > "$SUDOERS_TMP" <<'EOF'
ALL ALL=(root) NOPASSWD: /usr/bin/systemctl start signalk-simulator.service, /usr/bin/systemctl stop signalk-simulator.service, /usr/bin/systemctl restart signalk-simulator.service, /usr/bin/journalctl --no-pager -n 80 -u signalk-simulator.service
EOF
visudo -cf "$SUDOERS_TMP"
install -o root -g root -m 0440 "$SUDOERS_TMP" /etc/sudoers.d/rut-simulator

systemctl daemon-reload
systemctl enable signalk-simulator.service
systemctl restart signalk-simulator.service
echo
echo 'Installerat och start begard. Kontrollera uppstarten med rut-simulator status och rut-simulator logs.'
echo 'Automatisk start ar aktiverad. Egen konfiguration: /var/lib/signalk-simulator'
echo 'Webb: http://rut.local:3000'
echo 'Signal K: ws://rut.local:3000/signalk/v1/stream'
echo 'NMEA 0183: rut.local TCP 10110'
echo 'Kommandon: rut-simulator start | stop | restart | status | logs'
