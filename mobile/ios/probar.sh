#!/usr/bin/env bash
# Opens the app in a virtual iPhone: probar.sh ArenaColiseum.app FOLDER
set -uo pipefail
APP=$1; OUT=$2; ID=com.yooko.arenacoliseum
PHONE=$(xcrun simctl list devices available | grep -E 'iPhone 1[5-7]' | head -1 | grep -oE '[0-9A-F-]{36}'); echo "telefono $PHONE"
xcrun simctl boot "$PHONE"; xcrun simctl bootstatus "$PHONE" -b >/dev/null
codesign -s - --force "$APP"
xcrun simctl install "$PHONE" "$APP" || exit 1
xcrun simctl launch --stdout="$PWD/$OUT/iphone-registro.txt" --stderr="$PWD/$OUT/iphone-errores.txt" "$PHONE" $ID; sleep 15
xcrun simctl io "$PHONE" screenshot "$OUT/iphone-1-inicio.png"
SALA=$(tr -d ' \r\n' < mobile/prueba/sala-iphone.txt 2>/dev/null)
if [ -n "$SALA" ]; then
  xcrun simctl terminate "$PHONE" $ID; SIMCTL_CHILD_ARENA_SALA=$SALA xcrun simctl launch --stdout="$PWD/$OUT/iphone-registro-2.txt" "$PHONE" $ID; sleep 25
  xcrun simctl io "$PHONE" screenshot "$OUT/iphone-2-sala.png"; sleep 15; xcrun simctl io "$PHONE" screenshot "$OUT/iphone-3-partida.png"
fi
xcrun simctl spawn "$PHONE" launchctl list | grep -q $ID || { echo "la app se cerro"; tail -40 "$OUT"/iphone-*.txt; ls ~/Library/Logs/DiagnosticReports | tail; head -80 ~/Library/Logs/DiagnosticReports/ArenaColiseum* 2>/dev/null; exit 1; }
