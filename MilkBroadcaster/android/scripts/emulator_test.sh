#!/usr/bin/env bash
# Ставит APK руками, а не через connectedAndroidTest: тот удаляет приложение вместе с отчётом.
set -euo pipefail
cd "$(dirname "$0")/.."

adb install -r app/build/outputs/apk/debug/app-debug.apk
adb install -r app/build/outputs/apk/androidTest/debug/app-debug-androidTest.apk
adb logcat -c
timeout 600 adb shell am instrument -w \
    garland.milk.probe.test/androidx.test.runner.AndroidJUnitRunner | tee instrument.txt || true
adb logcat -d > logcat.txt || true
adb pull /sdcard/Android/data/garland.milk.probe/files report || true
grep -q '^OK (' instrument.txt
