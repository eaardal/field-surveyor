#!/usr/bin/env bash
# Rebuilds Field Surveyor's art from the scripts in Scripts/Art and imports it into Content/Art:
# atlas textures (Pillow), models and icon renders (Blender, headless), icon sizes, then the
# Unreal import (headless editor). Intermediate files go to Saved/Art. Field Architect's
# Scripts/build-art.sh is the pattern.
#
#   distrobox enter sfmod -- Scripts/build-art.sh [--previews]
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
PROJECT="${SML_PROJECT:-$HOME/dev/git/satisfactorymodding/SML-Surveyor}/FactoryGame.uproject"
ENGINE="${UE_ROOT:-$HOME/UnrealEngineCSS/5.6.1-css-87}/Engine"
OUT="$ROOT/Saved/Art"
mkdir -p "$OUT"

python3 -I "$ROOT/Scripts/Art/make_textures.py" "$OUT"
blender -b --factory-startup --python "$ROOT/Scripts/Art/blender_build.py" -- "$OUT" "$OUT" "$@" > "$OUT/blender.log" 2>&1 \
    || { tail -30 "$OUT/blender.log"; exit 1; }
grep FS_MODEL "$OUT/blender.log"
! grep FS_PROBLEM "$OUT/blender.log"
python3 -I "$ROOT/Scripts/Art/fit_icons.py" "$OUT"

rm -f "$OUT/import-report.txt"
# The editor may crash while quitting after the script has saved; the report says what happened.
"$ENGINE/Binaries/Linux/UnrealEditor-Cmd" "$PROJECT" \
    -ExecutePythonScript="$ROOT/Scripts/Art/unreal_import.py $OUT $OUT/import-report.txt" \
    -EnablePlugins=PythonScriptPlugin,EditorScriptingUtilities -unattended -nullrhi -nosplash -nosound -stdout \
    > "$OUT/unreal-import.log" 2>&1 || true
cat "$OUT/import-report.txt"
grep -q "^saved True" "$OUT/import-report.txt" && ! grep -q PROBLEM "$OUT/import-report.txt"
