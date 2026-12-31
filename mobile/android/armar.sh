#!/usr/bin/env bash
# Builds an APK without Gradle: armar.sh OUTPUT.apk KEYSTORE ABI...
set -euo pipefail
OUT=$(realpath -m "$1"); KEY=$(realpath "$2"); shift 2
HERE=$(cd "$(dirname "$0")" && pwd); ROOT=$(cd "$HERE/../.." && pwd)
SDK=${ANDROID_HOME:?}; NDK=${ANDROID_NDK_LATEST_HOME:-${ANDROID_NDK_HOME:-$ANDROID_NDK}}
TOOLS=$(ls -d "$SDK"/build-tools/3[4-6].* | sort -V | tail -1); JAR=$SDK/platforms/android-35/android.jar
WORK=$ROOT/build-android; STAGE=$WORK/apk-$(basename "$OUT" .apk); rm -rf "$STAGE"; mkdir -p "$STAGE/assets" "$STAGE/lib" "$STAGE/classes" "$(dirname "$OUT")"
for ABI in "$@"; do
  cmake -S "$ROOT/mobile" -B "$WORK/$ABI" -G Ninja -DCMAKE_TOOLCHAIN_FILE="$NDK/build/cmake/android.toolchain.cmake" -DANDROID_ABI="$ABI" -DANDROID_PLATFORM=android-24 -DANDROID_STL=c++_static -DCMAKE_BUILD_TYPE=Release
  cmake --build "$WORK/$ABI"
  mkdir -p "$STAGE/lib/$ABI"; cp "$WORK/$ABI/libarena.so" "$STAGE/lib/$ABI/"
done
cp -r "$ROOT/media" "$STAGE/assets/"; (cd "$STAGE/assets" && find media -type f > lista.txt)
VERSION=$(head -1 "$ROOT/version.txt" | tr -d '\r'); CODE=$(( $(date +%s) / 60 ))
"$TOOLS/aapt2" compile --dir "$HERE/res" -o "$STAGE/res.zip"
"$TOOLS/aapt2" link -o "$STAGE/base.apk" -I "$JAR" --manifest "$HERE/AndroidManifest.xml" -A "$STAGE/assets" --min-sdk-version 24 --target-sdk-version 35 --version-code "$CODE" --version-name "$VERSION" "$STAGE/res.zip"
javac -source 8 -target 8 -nowarn -classpath "$JAR" -d "$STAGE/classes" $(find "$HERE/java" -name '*.java')
"$TOOLS/d8" --release --min-api 24 --lib "$JAR" --output "$STAGE" $(find "$STAGE/classes" -name '*.class')
(cd "$STAGE" && zip -q base.apk classes.dex && zip -q -r base.apk lib)
"$TOOLS/zipalign" -f -P 16 4 "$STAGE/base.apk" "$STAGE/aligned.apk"
"$TOOLS/apksigner" sign --ks "$KEY" --ks-pass pass:arenacoliseum --out "$OUT" "$STAGE/aligned.apk"
"$TOOLS/apksigner" verify "$OUT"; ls -l "$OUT"
