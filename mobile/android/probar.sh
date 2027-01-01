#!/usr/bin/env bash
# Opens the app in a virtual phone and plays with real touches: probar.sh APP.apk FOLDER
set -uo pipefail
APK=$1; OUT=$2; mkdir -p "$OUT"; SDK=$ANDROID_HOME; PATH=$PATH:$SDK/platform-tools:$SDK/emulator:$SDK/cmdline-tools/latest/bin
export ANDROID_AVD_HOME=$HOME/avd; mkdir -p "$ANDROID_AVD_HOME"
IMAGE="system-images;android-34;google_apis;x86_64"
yes | sdkmanager --install "$IMAGE" emulator platform-tools >/dev/null 2>&1
echo no | avdmanager create avd -n prueba -k "$IMAGE" -d pixel_6 --force >/dev/null
emulator -list-avds; ls -l /dev/kvm; date; emulator -avd prueba -no-window -no-audio -no-boot-anim -no-snapshot -gpu swiftshader_indirect -memory 3072 > "$OUT/emulador.txt" 2>&1 &
timeout 600 adb wait-for-device shell 'while [ "$(getprop sys.boot_completed)" != 1 ]; do sleep 1; done' || { echo "no arranco"; tail "$OUT/emulador.txt"; exit 1; }
adb shell settings put global hide_error_dialogs 1; sleep 25  # a phone that has just started is slow
adb install -r "$APK" || exit 1
adb shell settings put secure immersive_mode_confirmations confirmed  # that notice of Android covers the game and eats the touches
adb() { timeout 60 adb "$@"; }  # a virtual phone that stops answering must not hold everything
APP=com.yooko.arenacoliseum; adb logcat -c
# Whatever happens, the log stays.
trap 'adb logcat -b crash -d | tail -120 > "$OUT/android-caidas.txt"; adb logcat -d | grep -iE "raylib|arenacoliseum|DEBUG  *:|AndroidRuntime|ANR in" | tail -400 > "$OUT/android-registro.txt"' EXIT
abre() { adb shell am start -W -n $APP/.Juego | tee "$OUT/abrir.txt"; grep -q 'Status: ok' "$OUT/abrir.txt"; }
rm -f "$OUT"/atorado*.txt
if ! abre; then  # where it is stuck, and once more: the virtual phone sometimes fails by itself
  echo "no abrio a la primera"; adb root >/dev/null; sleep 3; adb shell 'debuggerd -b $(pidof '$APP')' > "$OUT/atorado.txt" 2>&1
  adb logcat -d | tail -300 > "$OUT/atorado-registro.txt"; adb shell am force-stop $APP; sleep 5; abre || exit 1
fi
sleep 12
foto() { adb exec-out screencap -p > "$OUT/android-$1.png"; }
# The home page always moves: the same picture twice means that it is stuck. Where?
# Opened several times, because what starts at once in other threads is never the same.
VEZ=$(mktemp -d)
for N in $(seq 12); do
  [ "$(adb get-state 2>/dev/null)" = device ] || { echo "el telefono virtual dejo de responder, vez $N"; exit 1; }
  adb exec-out screencap -p > "$VEZ/a.png"; sleep 1; adb exec-out screencap -p > "$VEZ/b.png"; sleep 1; adb exec-out screencap -p > "$VEZ/c.png"
  if cmp -s "$VEZ/a.png" "$VEZ/b.png" && cmp -s "$VEZ/b.png" "$VEZ/c.png"; then
    echo "el inicio no se mueve, vez $N"; adb logcat -d | grep -E "raylib.*musica/" | tail -2; adb root >/dev/null; sleep 3; P=$(adb shell pidof $APP | tr -d '\r')
    for K in 1 2 3; do adb shell "top -H -b -n 1 -p $P | head -14; debuggerd -b $P" >> "$OUT/atorado.txt" 2>&1; sleep 2; done
    cp "$VEZ/c.png" "$OUT/android-1-inicio.png"; exit 1
  fi
  echo "vez $N: se mueve"; [ "$N" = 1 ] && cp "$VEZ/a.png" "$OUT/android-1-inicio.png"
  adb shell am force-stop $APP; sleep 3  # Android still closing the old one would take the new one with it
  [ $((N % 2)) = 1 ] && adb shell pm clear $APP >/dev/null  # half of them, as if just installed
  sleep 2; abre >/dev/null; sleep 9
done
echo "abre y se mueve $N veces"
# Canvas of 640x360 centred on the landscape screen.
read -r W H < <(adb shell wm size | grep -oE '[0-9]+x[0-9]+' | tail -1 | tr x ' '); [ "$W" -lt "$H" ] && { T=$W; W=$H; H=$T; }
# A finger stays for a moment: a touch of no length can fall between two pictures of a slow virtual phone.
toca() { local X=$(( W / 2 + ($1 - 320) * H / 360 )) Y=$(( $2 * H / 360 )); adb shell input swipe $X $Y $X $Y 150; sleep "${3:-1}"; }
adb shell pidof $APP || echo "se cerro sola en el inicio"
toca 90 268; foto 2-controles; adb shell pidof $APP || { echo "se cerro al abrir los controles"; adb logcat -d | tail -150 > "$OUT/caida-registro.txt"; exit 1; }; toca 370 260
toca 140 155 2; foto 3-tres-modos; toca 120 304 2; foto 3-arenas; toca 360 50 2; foto 3-duelo; toca 60 50; toca 520 312 4; foto 4-juego
cmp -s "$OUT/android-1-inicio.png" "$OUT/android-4-juego.png" && { echo "los toques no llegan al juego"; exit 1; }
# Both sticks: walk to the right, then aim up and shoot.
adb shell input swipe $((W / 2 - 320 * H / 360)) $((266 * H / 360)) $((W / 2 - 270 * H / 360)) $((266 * H / 360)) 1500 & sleep 1; foto 5-caminar; wait $!
SALA=$(tr -d ' \r\n' < mobile/prueba/sala.txt 2>/dev/null)
if [ -n "$SALA" ]; then
  # Join, with the keyboard of the phone, a room open on a real PC far from here.
  adb shell am force-stop $APP; adb shell am start -W -n $APP/.Juego; sleep 8
  toca 140 155; toca 520 304; toca 465 141 3
  # Without the hyphen: the game writes it by itself.
  C=${SALA//-/}; adb shell input text "${C,,}"; sleep 2; foto 6-teclado
  adb shell dumpsys input_method | grep -m1 mInputShown
  adb shell input keyevent 66; sleep 2; foto 6-codigo; toca 465 188 12; foto 7-sala; sleep 14; foto 8-partida
  adb shell input swipe $((W / 2 - 320 * H / 360)) $((266 * H / 360)) $((W / 2 - 270 * H / 360)) $((266 * H / 360)) 4000; foto 9-partida
fi
# A newer version appears: the game has to download it and install it by itself.
if [ -f "${3:-}" ]; then
  WEB=$(mktemp -d); cp "$3" "$WEB/nueva.apk"; echo '{"tag_name":"v99.0.0","assets":[{"name":"nueva.apk","browser_download_url":"http://10.0.2.2:8123/nueva.apk"}]}' > "$WEB/ultima.json"
  (cd "$WEB" && exec python3 -m http.server 8123 >/dev/null 2>&1) & SERVIDOR=$!
  adb shell appops set $APP REQUEST_INSTALL_PACKAGES allow
  adb shell am force-stop $APP; adb shell am start -W -n $APP/.Juego; sleep 7; foto 10-version-nueva; sleep 6; foto 11-bajando
  for K in $(seq 20); do adb shell dumpsys package $APP | grep -q 'versionName=99.0.0' && break; sleep 3; done
  foto 12-actualizada; adb shell dumpsys package $APP | grep -m1 versionName; kill $SERVIDOR
  adb shell dumpsys package $APP | grep -q 'versionName=99.0.0' || { echo "no se actualizo sola"; adb logcat -d | grep -i arenacoliseum | tail -40; exit 1; }
  adb shell am start -W -n $APP/.Juego; sleep 8; foto 13-abierta-otra-vez
fi
adb shell pidof $APP || { echo "la app se cerro"; exit 1; }
