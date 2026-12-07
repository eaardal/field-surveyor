#!/usr/bin/env bash
# Builds the Linux editor and runs the mod's Automation Specs headless. Run inside the sfmod
# container:
#
#   distrobox enter sfmod -- Scripts/run-specs.sh [Filter]   # default filter: FieldSurveyor
#
# Prints each spec's result and any failures; the whole log is in Saved/spec-run.log (repo).
set -uo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
P="${SML_PROJECT:-$HOME/dev/git/satisfactorymodding/SML-Surveyor}"
ENGINE="${UE_ROOT:-$HOME/UnrealEngineCSS/5.6.1-css-87}/Engine"
FILTER="${1:-FieldSurveyor}"
mkdir -p "$REPO/Saved"
LOG="$REPO/Saved/spec-run.log"

# -waitmutex: Field Architect's session builds with the same engine (CLAUDE.md).
if ! "$ENGINE/Build/BatchFiles/Linux/Build.sh" FactoryEditor Linux Development -project="$P/FactoryGame.uproject" \
    -waitmutex > "$REPO/Saved/editor-build.log" 2>&1; then
    grep -E "error|Error" "$REPO/Saved/editor-build.log" | head -40
    echo "Editor build failed: $REPO/Saved/editor-build.log"
    exit 1
fi

"$ENGINE/Binaries/Linux/UnrealEditor-Cmd" "$P/FactoryGame.uproject" -ExecCmds="Automation RunTests $FILTER; Quit" \
    -unattended -nullrhi -nosplash -nosound -stdout > "$LOG" 2>&1
STATUS=$?

grep -E "Test Completed" "$LOG" | sed -E 's/.*Result=\{([A-Za-z]+)\}.*Path=\{([^}]*)\}.*/\1  \2/'
# Failures, without the starter project's own noise.
grep -E "LogAutomationController: Error|Error: .*(Expected|failed|could not)" "$LOG" | grep -v "is not initialized properly" | head -40
if grep -q "Signal 11 caught\|Fatal error" "$LOG"; then
    echo "The editor crashed: see $LOG"
    exit 1
fi
PASSED=$(grep -c "Result={Success}" "$LOG")
FAILED=$(grep -c "Result={Fail" "$LOG")
echo "$PASSED passed, $FAILED failed (exit $STATUS)"
[ "$FAILED" -eq 0 ] && [ "$PASSED" -gt 0 ]
