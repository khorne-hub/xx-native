#!/bin/sh
# Builds the app's APK from this tree: libmain.so (app_native/ with the runtime in mhxn/), libadrenotools' hook
# libraries and SDL3's library (scripts/build_sdl3.sh first), the code library ids the app checks (one per version of
# the game), the on-phone builder's two launchers (libpyrun.so, libzigcc.so) and its tools (mhxn's tools/ and config/,
# zipped by scripts/pack_builder_tools.py), then Gradle.
#
#   sh scripts/build_apk.sh
#
# The APK is android/app/build/outputs/apk/release/app-release.apk when android/keystore.properties (storePassword,
# keyAlias, keyPassword) and android/mhxx.keystore hold your own signing key; without them it builds a debug APK
# (android/app/build/outputs/apk/debug/app-debug.apk) signed with your Android debug key. Either way it can't replace
# an installed APK signed with another key: Android asks to uninstall it first, and that deletes its saves (export
# them first: gear, System, Your game, Export save).
#
# Needs the Android SDK (platform 35) and NDK 27.0.12077973, CMake 3.25 or newer, Ninja, Python 3.10 or newer and a
# JDK 17 (JAVA_HOME; Android Studio's own, jbr, works). See scripts/android_env.sh. JOBS sets the build's parallel jobs.
set -e
. "$(dirname "$0")/android_env.sh"

SDL3_DIR="$ROOT/build/sdl3/out"
[ -f "$SDL3_DIR/lib/libSDL3.so" ] || { echo "No SDL3 in $SDL3_DIR: run sh scripts/build_sdl3.sh first." >&2; exit 1; }
BUILD="$ROOT/build/app"
R=$(native_path "$ROOT")
N=$(native_path "$NDK")
S=$(native_path "$SDL3_DIR")
# (no paths of this computer in the libraries: sources as mhxn/..., app_native/...)
MAP="-ffile-prefix-map=$R/= -ffile-prefix-map=$N/=ndk/"
"$CMAKE" -S "$R/app_native" -B "$(native_path "$BUILD")" -G Ninja -DCMAKE_MAKE_PROGRAM="$NINJA" \
    -DCMAKE_TOOLCHAIN_FILE="$TOOLCHAIN" -DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-28 -DANDROID_STL=c++_static \
    -DCMAKE_BUILD_TYPE=RelWithDebInfo -DMH4N_DIR="$R/mhxn" -DSDL3_DIR="$S/lib/cmake/SDL3" \
    -DCMAKE_FIND_ROOT_PATH="$S" -DCMAKE_PREFIX_PATH="$S" \
    -DCMAKE_C_FLAGS="$MAP" -DCMAKE_CXX_FLAGS="$MAP" -DCMAKE_ASM_FLAGS="$MAP"
HOOKS="hook_impl main_hook file_redirect_hook gsl_alloc_hook"
TOOLS="pyrun zigcc"   # (the on-phone builder's launchers: programs named lib*.so, so Android lets the app run them)
# shellcheck disable=SC2086
"$CMAKE" --build "$(native_path "$BUILD")" --target main $HOOKS $TOOLS --parallel ${JOBS:-}

LIBS="$ROOT/android/app/src/main/jniLibs/arm64-v8a"
mkdir -p "$LIBS"
"$STRIP" --strip-debug -o "$(native_path "$LIBS/libmain.so")" "$(native_path "$BUILD/libmain.so")"
for H in $HOOKS; do
    "$STRIP" --strip-unneeded -o "$(native_path "$LIBS/lib$H.so")" "$(native_path "$BUILD/adrenotools/src/hook/lib$H.so")"
done
for T in $TOOLS; do
    "$STRIP" --strip-unneeded -o "$(native_path "$LIBS/lib$T.so")" "$(native_path "$BUILD/lib$T.so")"
done
"$STRIP" --strip-unneeded -o "$(native_path "$LIBS/libSDL3.so")" "$(native_path "$SDL3_DIR/lib/libSDL3.so")"

# the ids of the code libraries this build runs with, one per version of the game ("key id" lines): the app refuses a
# library made with other tools
A="$ROOT/android/app/src/main/assets"
mkdir -p "$A"
: > "$A/code_library_ids.txt.tmp"
for KEY in xx_jpn_v140 xx_jpn_v140_es xx_jpn_v100 gen_usa_v100; do
    ID=$("$PYTHON" "$R/mhxn/tools/build_game.py" --print-id --game-version $KEY | tr -d '\r')
    [ -n "$ID" ] || { echo "No code library id for $KEY" >&2; exit 1; }
    echo "code library id $KEY: $ID"
    printf '%s %s\n' "$KEY" "$ID" >> "$A/code_library_ids.txt.tmp"
done
mv "$A/code_library_ids.txt.tmp" "$A/code_library_ids.txt"
rm -f "$A/code_library_id.txt"
# the on-phone builder's tools, from this tree's mhxn, checked to make libraries with those same ids
"$PYTHON" "$R/scripts/pack_builder_tools.py" "$R/mhxn"

cd "$ROOT/android"
ANDROID_HOME=$(native_path "$SDK"); export ANDROID_HOME   # (Gradle's SDK, without a local.properties)
if [ -f keystore.properties ] && [ -f mhxx.keystore ]; then TASK=assembleRelease; KIND=release; else TASK=assembleDebug; KIND=debug; fi
sh ./gradlew "$TASK" -q
ls -l "app/build/outputs/apk/$KIND/"*.apk
