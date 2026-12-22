#!/usr/bin/env bash
#
# Start a built DSView.app offscreen and check that it works on its own: every
# library loads, DSView reads its data and decoders from the bundle, Python
# runs from the bundled framework and loads the protocol decoders, and the
# demo device opens.
#
#   macos/smoke-test.sh build-macos/stage/DSView.app
#
# CI runs it with Homebrew moved away, so a library or Python file the bundle
# still takes from Homebrew fails it. Runs with macOS's own bash 3.2.
#
# Upstream (mrehkopf/DSView) drives the app through its control interface,
# which this tree doesn't have, so this test reads DSView's log instead.

set -euo pipefail

app=${1:?usage: smoke-test.sh DSView.app}
app=$(cd "$app" && pwd -P)
dsview=$app/Contents/MacOS/DSView
resources=$app/Contents/Resources
log=${TMPDIR:-/tmp}/dsview-smoke-$$.log
home=$(mktemp -d)
pid=

fail() {
    echo "error: $*" >&2
    echo "---- DSView log" >&2
    cat "$log" >&2 || true
    exit 1
}

cleanup() {
    if [ -n "$pid" ] && kill -0 "$pid" 2>/dev/null; then
        kill "$pid" 2>/dev/null || true
        sleep 2
        kill -9 "$pid" 2>/dev/null || true
    fi
    rm -rf "$home"
}
trap cleanup EXIT

# dyld loads every library before main() prints the version.
"$dsview" -v || fail "DSView doesn't start"

decoders=$(find "$resources/decoders" -name pd.py | wc -l | tr -d ' ')
echo "decoders in the bundle: $decoders"
[ "$decoders" -ge 100 ] || fail "only $decoders protocol decoders in the bundle"

# A fresh home: no saved settings, session or user site-packages.
HOME="$home" QT_QPA_PLATFORM=offscreen "$dsview" -l5 >"$log" 2>&1 &
pid=$!

up=0
for _ in $(seq 1 60); do
    if grep 'Activating device name: "Demo Logic"' "$log" >/dev/null; then
        up=1
        break
    fi
    kill -0 "$pid" 2>/dev/null || fail "DSView exited during startup"
    sleep 1
done
[ "$up" = 1 ] || fail "DSView never opened the demo device"
# Time for the demo session to set up its decoders.
sleep 5
kill -0 "$pid" 2>/dev/null || fail "DSView exited after opening the demo device"

# By the end of the path: macOS may give the app's folder another spelling
# of the same place (/private/var for /var).
grep 'GetAppDataDir:".*/DSView\.app/Contents/Resources"' "$log" >/dev/null ||
    fail "DSView doesn't take its data from the bundle"
grep 'GetDecodeScriptDir:".*/DSView\.app/Contents/Resources/decoders"' "$log" >/dev/null ||
    fail "DSView doesn't take its decoders from the bundle"

# Python's search paths, as libsigrokdecode logs them: the standard library
# from the bundled framework. Homebrew's Python also lists Homebrew's
# site-packages, last, whatever its home; the decoders use only the standard
# library, so that one doesn't count.
paths=$(awk '/Python system search paths:/ {on = 1; next}
             on && /^ - / {print substr($0, 4); next}
             {on = 0}' "$log")
echo "Python search paths:"
echo "$paths"
echo "$paths" | grep '/DSView\.app/Contents/Frameworks/Python\.framework/' >/dev/null ||
    fail "Python doesn't run from the bundled framework"
outside=$(echo "$paths" | grep -v -e '/DSView\.app/Contents/' -e '/site-packages$' || true)
[ -z "$outside" ] || fail "Python searches outside the bundle: $outside"

if grep -E 'Traceback|Fatal Python error|Py_Initialize|load the protocol decoders failed' "$log" >/dev/null; then
    fail "Python or the decoders reported errors"
fi

kill "$pid" 2>/dev/null || true
for _ in $(seq 1 20); do
    kill -0 "$pid" 2>/dev/null || break
    sleep 0.5
done
echo "smoke test passed"
