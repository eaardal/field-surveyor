#!/usr/bin/env bash
# Packages the mod for Win64 the way Alpakit does (UAT PackagePlugin), without opening the editor,
# and copies it into the game's Mods folder. Run inside the sfmod container:
#
#   distrobox enter sfmod -- Scripts/package-win64.sh
#
# The cook runs in the Linux editor, so build FactoryEditor first after code changes (CLAUDE.md).
# Game path: $SATISFACTORY_DIR, default the Steam library in ~/.local/share/Steam.
set -euo pipefail

REPO="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd -P)"
PROJECT="${SML_PROJECT:-$HOME/dev/git/satisfactorymodding/SML-Surveyor}/FactoryGame.uproject"
ENGINE="${UE_ROOT:-$HOME/UnrealEngineCSS/5.6.1-css-87}/Engine"
GAME="${SATISFACTORY_DIR:-$HOME/.local/share/Steam/steamapps/common/Satisfactory}"
# Login shells read ~/.bash_profile and skip ~/.profile, so do not rely on it being exported.
export UE_WINE_MSVC="${UE_WINE_MSVC:-$HOME/msvc-wine-17.8}"

PLUGIN="$(find "$REPO" -maxdepth 1 -name '*.uplugin' | head -n 1)"
if [ -z "$PLUGIN" ]; then
    echo "No .uplugin in $REPO: create the plugin first (CLAUDE.md)." >&2
    exit 1
fi
NAME="$(basename "$PLUGIN" .uplugin)"

# UnrealBuildTool runs one instance per engine, and Field Architect's session builds with the same
# engine: -WaitMutex queues behind its build instead of failing with ConflictingInstance.
"$ENGINE/Build/BatchFiles/RunUAT.sh" -ScriptsForProject="$PROJECT" PackagePlugin -project="$PROJECT" \
    -clientconfig=Shipping -serverconfig=Shipping -utf8output -DLCName="$NAME" -build \
    -platform=Win64 -nocompileeditor -installed -ubtargs="-WaitMutex" \
    -CopyToGameDirectory_Windows="$GAME"
