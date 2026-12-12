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

# (2.2.1) The APK out as the repository's ONE Latest release, tagged with the app's own version.
# The old way made a pre-release per run, named "g100-<run>" with the asset always "app-release.apk":
# 64 identically-named entries on the releases page, none of them GitHub's Latest (the /releases/latest
# endpoint skips pre-releases, so it 404'd from the first release to the last), and the player who
# installs from a phone's browser - every entry the same name, no badge to tell them apart - has a wall
# of builds to guess from. The player's own log showed the guess going to an older one twice in a day.
# The new way: the tag is the app's version, the asset is named with it, and a rebuilt same version
# replaces its own release (so a fixed CI run does not leave a second one behind). The one Latest
# release is the whole releases page; a phone's browser opens it and there is one APK to tap.
APK=$(ls android/app/build/outputs/apk/*/*.apk 2>/dev/null | head -n 1)
[ -n "$APK" ] || { echo "no APK under android/app/build/outputs/apk/" >&2; exit 1; }
echo "built: $APK ($(wc -c <"$APK") bytes)"
# the app's own version, straight from the one place it is written for the build (gradle reads it too)
VERSION=$(sed -n 's/^[[:space:]]*versionName "\(.*\)"[[:space:]]*$/\1/p' android/app/build.gradle | head -n 1)
[ -n "$VERSION" ] || { echo "no versionName in android/app/build.gradle" >&2; exit 1; }
TAG="v$VERSION"
ASSET="MH4U-$VERSION.apk"
cp "$APK" "$ASSET"   # the asset carries the version in its name: no two releases share a file name
# (1.2.1) the notes of the release: the top section of CHANGELOG.md (an old copy pasted here said
# 1.1.9's story for three releases after; the changelog is the one place the version is written)
NOTES=$(awk 'BEGIN{f=0} /^## /{ if (f) exit; f=1; sub(/^## */,""); print; next } f && /^# /{exit} f{ print }' CHANGELOG.md)
[ -n "$NOTES" ] || NOTES="See CHANGELOG.md."
if command -v gh >/dev/null 2>&1 && [ -n "${GH_TOKEN:-}" ]; then
    # a rebuild of the same version replaces its own release: the tag goes first (a release holds its
    # tag), then the release, then the upload; any of them already there is the round's own earlier try
    gh release view "$TAG" >/dev/null 2>&1 && gh release delete "$TAG" --yes --cleanup-tag
    gh release create "$TAG" "$ASSET" --title "MH4U for the Helio G100 $VERSION" --latest --notes "$NOTES" \
        || echo "[Warning] the release could not be made: the APK is in this run's artifacts"
else
    echo "no gh or no GH_TOKEN: the APK stays at $APK"
fi
