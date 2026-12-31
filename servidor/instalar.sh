#!/bin/bash
# Installs or updates the server on Ubuntu or Debian. As root, in this folder:  bash instalar.sh
set -e
cd "$(dirname "$0")"
[ "$(id -u)" = 0 ] || { echo "Corre esto como root"; exit 1; }
install -d /opt/arena
install -m 755 ArenaServidor /opt/arena/ArenaServidor.nuevo && mv -f /opt/arena/ArenaServidor.nuevo /opt/arena/ArenaServidor
install -m 644 arena.service /etc/systemd/system/arena.service
if command -v ufw >/dev/null; then ufw allow OpenSSH; ufw allow 7777/udp; ufw --force enable; fi
systemctl daemon-reload; systemctl enable arena; systemctl restart arena; sleep 2
systemctl --no-pager --lines=5 status arena
