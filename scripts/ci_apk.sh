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
NOTES="1.1.3-g100, the rest of the player's log read: SGSR 1 now compiles on Mali (its shader used highp in expressions - Adreno's leniency, illegal in strict ESSL; the player's driver rejected it whole and the screen silently fell back to bilinear - now fixed, and with the bloom fused into the SGSR pass the combine and copy-back passes are gone from both upscale paths, so the bloom costs the chain alone); FSR 1's bloom tap had its place in the half-size picture computed wrong (twice too far toward the corner: the glow lay on the wrong side); 1.1.2's frame-generation vote bug (a seconds count against 1e9: never true, the display was never asked back for the FPS limit once the pictures stopped) fixed, and a vote now stands 10 s; and the damage numbers' crit at last: a combo on one part gives that part its own baseline (the same place struck again: a steady run of hits), a hit 1.2x it a positive crit (the pink star, the bigger number), under 0.8x a negative one (the blue star under it) - the star's drawing code had been there since 1.1 and never once triggered. The 1.1.2-g100 set is all in too (the display's period read honestly, the vote follows the verdict, the margin capped by the cadence, the numbers weighed against their monster's run, the bloom's strength 0 brought to 35)."
if command -v gh >/dev/null 2>&1 && [ -n "${GH_TOKEN:-}" ]; then
    gh release create "$TAG" "$APK" --title "MH4U for the Helio G100 ($TAG)" --prerelease --notes "$NOTES" \
        || echo "[Warning] the release could not be made: the APK is in this run's artifacts"
else
    echo "no gh or no GH_TOKEN: the APK stays at $APK"
fi
