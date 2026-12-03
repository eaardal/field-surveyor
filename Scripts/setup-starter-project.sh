#!/usr/bin/env bash
# Makes this mod's own copy of the SML starter project and links the mod into it. Run once, and
# again after creating the plugin (to link it):
#
#   Scripts/setup-starter-project.sh
#
# The copy is of Field Architect's starter project. On btrfs, cp --reflink shares the unchanged
# data with the original, so the copy costs little space. Its first editor build compiles
# everything again, which takes about 3 minutes. A plugin linked into two starter projects gets
# its binaries (written inside the plugin's folder) overwritten by both, so the copy keeps only
# this mod's link.
set -euo pipefail

ORIGINAL="${SML_ORIGINAL:-$HOME/dev/git/satisfactorymodding/SatisfactoryModLoader}"
PROJECT_DIR="${SML_PROJECT_DIR:-$HOME/dev/git/satisfactorymodding/SatisfactoryModLoader-grapple}"
REPO="$(cd "$(dirname "$0")/.." && pwd -P)"

if [ ! -d "$PROJECT_DIR" ]; then
    echo "Copying $ORIGINAL to $PROJECT_DIR"
    cp -a --reflink=auto "$ORIGINAL" "$PROJECT_DIR"
fi

# Other mods' links (Field Architect's) come along with the copy: take them out.
for LINK in "$PROJECT_DIR"/Mods/*; do
    if [ -L "$LINK" ] && [ "$(readlink -f "$LINK")" != "$REPO" ]; then
        rm "$LINK"
        echo "Unlinked $(basename "$LINK") from this mod's starter project"
    fi
done

PLUGIN="$(find "$REPO" -maxdepth 1 -name '*.uplugin' | head -n 1)"
if [ -z "$PLUGIN" ]; then
    echo "No .uplugin in $REPO yet: create the plugin (see CLAUDE.md), then run this again to link it."
    exit 0
fi
NAME="$(basename "$PLUGIN" .uplugin)"
ln -sfn "$REPO" "$PROJECT_DIR/Mods/$NAME"
echo "Linked $REPO as $PROJECT_DIR/Mods/$NAME"
