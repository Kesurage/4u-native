# The APK on GitHub's servers, for a phone with no PC of its own. The workflow that runs this file is
# .github/workflows/apk.yml (a few lines of it); what it needs beyond the runner's own:
#   - the source patches of patches/, while they are not committed, applied to the checkout (below);
#   - the JDK 17 of the Gradle build (a GitHub runner's own, JAVA_HOME_17_X64);
#   - the Android SDK's platform 35 and NDK 27.0.12077973 (scripts/android_env.sh's own versions);
#   - CMake 3.25 or newer and Ninja (a runner has them both).
# Then scripts/build_sdl3.sh and scripts/build_apk.sh, and the APK out at the end as a pre-release of
# the run (gh, GH_TOKEN from the workflow: a phone's browser under Releases, no login, where the
# Artifacts of a run ask for one).
#
# THE PATCHES (1.0.3, 4u-native #55 and #104: the Helio G100 / Mali-G57 fixes): the repository API's
# per-file writes cannot carry the two large files of the changes (the settings panel's and the
# app's main), so all of it is patches/g100.patch, applied here on every run. Each .patch of patches/,
# in its name's order, is applied to the checkout; one that does not apply fails the build, with
# git's own word of why.
set -e
ROOT=$(cd "$(dirname "$0")/.." && pwd)
cd "$ROOT"

for p in patches/*.patch; do
    [ -f "$p" ] || continue
    echo "== $p"
    # (1.1-g100: the G100 fixes are in the tree) a patch retired to a comment stub is skipped; an empty
    # patch would fail git apply, and one whose fixes are committed already applies to nothing
    if ! git apply --check "$p" 2>/dev/null && ! git apply --check --allow-empty "$p" 2>/dev/null; then
        continue
    fi
    git apply --allow-empty "$p"
done

# The JDK 17 (a GitHub runner's own; /usr/lib/jvm without one)
if [ -z "${JAVA_HOME_17_X64:-}" ]; then
    for j in /usr/lib/jvm/*17*; do
        if [ -d "$j" ]; then JAVA_HOME_17_X64="$j"; break; fi
    done
fi
if [ -n "${JAVA_HOME_17_X64:-}" ]; then
    export JAVA_HOME="$JAVA_HOME_17_X64"
    export PATH="$JAVA_HOME/bin:$PATH"
fi
java -version

# CMake 3.25 or newer and Ninja (build_apk.sh's own header; a runner has them both)
command -v cmake >/dev/null 2>&1 || { sudo apt-get update -qq; sudo apt-get install -y -qq cmake; }
command -v ninja >/dev/null 2>&1 || { sudo apt-get update -qq; sudo apt-get install -y -qq ninja-build; }
cmake --version | head -1
ninja --version

# The Android SDK: its licences, platform 35 and the NDK (the runner's SDK has NDKs of its own, not
# this one: android_env.sh wants exactly 27.0.12077973, where it looks for it)
SDK="${ANDROID_SDK_ROOT:-${ANDROID_HOME:-/usr/local/lib/android/sdk}}"
export ANDROID_SDK_ROOT="$SDK" ANDROID_HOME="$SDK"
TOOLS="$SDK/cmdline-tools/latest/bin/sdkmanager"
[ -x "$TOOLS" ] || TOOLS=$(ls "$SDK"/cmdline-tools/*/bin/sdkmanager 2>/dev/null | head -n 1)
yes | "$TOOLS" --licenses >/dev/null 2>&1 || true
"$TOOLS" "platforms;android-35" "ndk;27.0.12077973" >/dev/null

sh scripts/build_sdl3.sh
sh scripts/build_apk.sh

# The APK, and it out as a pre-release of the run
APK=$(ls android/app/build/outputs/apk/*/*.apk 2>/dev/null | head -n 1)
[ -n "$APK" ] || { echo "no APK under android/app/build/outputs/apk/" >&2; exit 1; }
echo "built: $APK ($(wc -c <"$APK") bytes)"
TAG="g100-${GITHUB_RUN_NUMBER:-$(date -u +%Y%m%d%H%M)}"
NOTES="1.1.6-g100, the fifth round, the player's own bloom plan with their log to prove it: the engine's bloom cost their MT6789 ~15 FPS (39-43 with it on, 54-57 off - their own [perf] lines), so the port skips the engine's pass for good, and the Bloom row (Screen filters) now means OUR tuned quarter-res chain with the player's vertical mask - sky band at 12.5 % strength ('a quarter of a half from native'), ground band zero, the middle (weapons/monsters/fires) full; strength 90, threshold 62. The numbers' look is alive: easeOutBack spring landing with wobble at whole pixels (0.85 size, sharp), fixed damage in [25] brackets, hard part with the slashed null ring, negative crit's minus line, positive crit's star. Accuracy multi-hit split and motion smoothing: documented as next steps (PHASE-8-LOG). Damaged math itself unchanged from 1.1.5."
if command -v gh >/dev/null 2>&1 && [ -n "${GH_TOKEN:-}" ]; then
    gh release create "$TAG" "$APK" --title "MH4U for the Helio G100 ($TAG)" --prerelease --notes "$NOTES" \
        || echo "[Warning] the release could not be made: the APK is in this run's artifacts"
else
    echo "no gh or no GH_TOKEN: the APK stays at $APK"
fi
