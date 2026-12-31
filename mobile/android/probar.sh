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
adb install -r "$APK" || exit 1
adb shell settings put secure immersive_mode_confirmations confirmed  # that notice of Android covers the game and eats the touches
APP=com.yooko.arenacoliseum; adb logcat -c; adb shell am start -W -n $APP/.Juego; sleep 12
foto() { adb exec-out screencap -p > "$OUT/android-$1.png"; }
foto 1-inicio
# Canvas of 640x360 centred on the landscape screen.
read -r W H < <(adb shell wm size | grep -oE '[0-9]+x[0-9]+' | tail -1 | tr x ' '); [ "$W" -lt "$H" ] && { T=$W; W=$H; H=$T; }
toca() { adb shell input tap $(( W / 2 + ($1 - 320) * H / 360 )) $(( $2 * H / 360 )); sleep "${3:-1}"; }
toca 90 268; foto 2-controles; toca 370 260
toca 140 155 2; foto 3-arenas; toca 520 312 4; foto 4-juego
cmp -s "$OUT/android-1-inicio.png" "$OUT/android-4-juego.png" && { echo "los toques no llegan al juego"; exit 1; }
# Both sticks: walk to the right, then aim up and shoot.
adb shell input swipe $((W / 2 - 320 * H / 360)) $((266 * H / 360)) $((W / 2 - 270 * H / 360)) $((266 * H / 360)) 1500 & sleep 1; foto 5-caminar; wait $!
SALA=$(tr -d ' \r\n' < mobile/prueba/sala.txt 2>/dev/null)
if [ -n "$SALA" ]; then
  # Join, with the keyboard of the game, a room open on a real PC far from here.
  adb shell am force-stop $APP; adb shell am start -W -n $APP/.Juego; sleep 8
  toca 140 197; toca 465 141
  for (( i = 0; i < ${#SALA}; i++ )); do K=${SALA:$i:1}; K=${K,,}; R=0; for FILA in 1234567890 qwertyuiop asdfghjkl _zxcvbnm-; do P=${FILA%%"$K"*}; if [ "$P" != "$FILA" ]; then toca $((50 + ${#P} * 60)) $((230 + R * 28)) 0.3; fi; R=$((R + 1)); done; done
  foto 6-codigo; toca 560 342; toca 465 188 12; foto 7-sala; sleep 14; foto 8-partida
  adb shell input swipe $((W / 2 - 320 * H / 360)) $((266 * H / 360)) $((W / 2 - 270 * H / 360)) $((266 * H / 360)) 4000; foto 9-partida
fi
adb logcat -d | grep -iE 'raylib|arenacoliseum|DEBUG  *:|AndroidRuntime' | tail -300 > "$OUT/android-registro.txt"
adb shell pidof $APP || { echo "la app se cerro"; tail -60 "$OUT/android-registro.txt"; exit 1; }
