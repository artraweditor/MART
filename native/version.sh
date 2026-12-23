#!/bin/bash
# The version of MART, from one place: $MART_VERSION (CI sets it: the tag, or "nightly-<hash>"), else
# the default of MART_VERSION in host/CMakeLists.txt. The apps must carry the same version as the host.
#   version.sh           the version as is: "0.1.0", "v1.2.3", "nightly-abc1234"
#   version.sh numeric   what the stores accept (digits and dots: "1.2.3"); a version that does not
#                        start with one ("nightly-...") gives the default of the CMakeLists
#   version.sh code      an integer that grows with the numeric version (1.2.3 -> 10203; the build
#                        number of an iOS app: CFBundleVersion)
#   version.sh android-code
#                        the versionCode of the Android app: it grows with the history, so that a newer
#                        commit installs over an older one, be it a release or a nightly. It is the
#                        number of commits of the checkout (which is the same in the Mercurial repository
#                        and in its git mirror), plus a base above the codes of the releases up to 0.26.12
set -euo pipefail
REPO=$(cd "$(dirname "$0")/.." && pwd)
DEFAULT=$(sed -n 's/^set(MART_VERSION "\([^"]*\)".*/\1/p' "$REPO/host/CMakeLists.txt")
[ -n "$DEFAULT" ] || { echo "no MART_VERSION in host/CMakeLists.txt" >&2; exit 1; }
V=${MART_VERSION:-$DEFAULT}
numeric() {
    local n; n=$(sed -nE 's/^v?([0-9]+(\.[0-9]+){0,2}).*/\1/p' <<< "$1")
    if [ -n "$n" ]; then echo "$n"; else sed -nE 's/^v?([0-9]+(\.[0-9]+){0,2}).*/\1/p' <<< "$DEFAULT"; fi
}
case "${1:-}" in
"") echo "$V" ;;
numeric) numeric "$V" ;;
code) IFS=. read -r a b c <<< "$(numeric "$V")"; echo $(( ${a:-0} * 10000 + ${b:-0} * 100 + ${c:-0} )) ;;
android-code)
    if [ -e "$REPO/.git" ]; then
        [ "$(git -C "$REPO" rev-parse --is-shallow-repository)" = false ] ||
            { echo "shallow clone: the versionCode needs the whole history" >&2; exit 1; }
        N=$(git -C "$REPO" rev-list --count HEAD)
    elif [ -d "$REPO/.hg" ]; then
        N=$(HGPLAIN=1 hg -R "$REPO" log -r 'ancestors(.)' -T '.\n' | wc -l)
    else
        echo "not a git or hg checkout: cannot tell the versionCode" >&2; exit 1
    fi
    echo $(( 300000000 + N )) ;;
*) echo "usage: version.sh [numeric|code|android-code]" >&2; exit 1 ;;
esac
