#!/usr/bin/env bash
# Renders the survey screens offscreen (the FSShots automation test) into a folder, to look at
# them without starting the game. Needs a GPU (Vulkan); build FactoryEditor first
# (Scripts/run-specs.sh does). Field Architect's Scripts/screenshots.sh is the pattern.
#
#   distrobox enter sfmod -- Scripts/screenshots.sh [folder]   # default: Saved/FSShots here
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PROJECT="${SML_PROJECT:-$HOME/dev/git/satisfactorymodding/SML-Surveyor}/FactoryGame.uproject"
ENGINE="${UE_ROOT:-$HOME/UnrealEngineCSS/5.6.1-css-87}/Engine"
OUT="$(realpath -m "${1:-$ROOT/Saved/FSShots}")"
mkdir -p "$OUT"

"$ENGINE/Binaries/Linux/UnrealEditor-Cmd" "$PROJECT" -ExecCmds="Automation RunTests FSShots; Quit" \
    -unattended -RenderOffscreen -nosplash -nosound -stdout -FSShotsDir="$OUT" | grep -E "Test Completed|FSShots:|Error:" || true
ls "$OUT"
