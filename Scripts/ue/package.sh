#!/usr/bin/env bash
# S-95: package the game (Development Win64: build, cook, stage, pak, archive) so smoothness can be measured outside the
# editor (Roadmap milestones 2 and 5, D-068). Exit 0 = packaged, 1 = BuildCookRun failed, 3 = UE_ROOT missing.
# Output goes outside the repo: $WOR_PACKAGE_DIR (default: WoR_Packages in the main checkout's parent folder,
# e.g. D:/github/WoR_Packages). The cook and stage steps still use this checkout's git-ignored Saved/.
# Run it from the checkout that has every content pack (git-ignored packs are not in a fresh worktree).
# The archive gets Play_1080p.bat: 1920x1080 windowed, wor.Perf.FightReport and wor.Perf.HitchLog on, its own log file.
# WOR_PACKAGE_ARGS adds BuildCookRun arguments (e.g. -iterate for an iterative cook).
set -uo pipefail
source "$(dirname "$0")/common.sh"
wor_require_ue || exit $?

WOR_GAME_TARGET="world_of_refraction"
WOR_PACKAGE_DIR="${WOR_PACKAGE_DIR:-$(cd "$(git rev-parse --git-common-dir)/../.." && pwd)/WoR_Packages}"
ARCHIVE="$WOR_PACKAGE_DIR/$WOR_CONFIG"
LOG="$WOR_LOG_DIR/package.log"
GAME_DIR="$ARCHIVE/Windows"
RUN_LOG_DIR="$GAME_DIR/RunLogs"
PERF_CMDS="wor.Perf.FightReport 1,wor.Perf.HitchLog 1"
RESOLUTION_X=1920
RESOLUTION_Y=1080
MAX_LISTED=40

mkdir -p "$ARCHIVE"
echo "Packaging $WOR_GAME_TARGET $WOR_PLATFORM $WOR_CONFIG to $ARCHIVE ... (log: $LOG)"
START=$(date +%s)
cmd.exe //c "$UE_ROOT/Engine/Build/BatchFiles/RunUAT.bat" BuildCookRun "-project=$WOR_PROJECT" -noP4 -utf8output -unattended \
    "-target=$WOR_GAME_TARGET" "-platform=$WOR_PLATFORM" "-clientconfig=$WOR_CONFIG" \
    -build -cook -stage -pak -archive "-archivedirectory=$ARCHIVE" -nocompileeditor ${WOR_PACKAGE_ARGS:-} > "$LOG" 2>&1
STATUS=$?
SECONDS_TAKEN=$(( $(date +%s) - START ))

echo "Took $((SECONDS_TAKEN / 60)) min $((SECONDS_TAKEN % 60)) s"
# the cook repeats its warnings and errors in an end summary prefixed "LogInit: Display:"; count each once
grep -v "^LogInit: Display: " "$LOG" > "$LOG.once"
ERRORS=$(grep -cE "^LogCook: Error|: Error: |^ERROR:|error [A-Z]+[0-9]+:" "$LOG.once")
WARNINGS=$(grep -cE ": Warning: |^WARNING:" "$LOG.once")
echo "Errors: $ERRORS, warnings: $WARNINGS"
if [ "$ERRORS" -gt 0 ]; then
    echo "First errors:"
    grep -E "^LogCook: Error|: Error: |^ERROR:|error [A-Z]+[0-9]+:" "$LOG.once" | head -$MAX_LISTED
fi
if [ "$WARNINGS" -gt 0 ]; then
    echo "Warnings by kind (most first; asset paths and hashes stripped):"
    grep -E ": Warning: |^WARNING:" "$LOG.once" | sed -E 's|/Game/[^ ]*|<asset>|g; s|[A-Z]:[/\\][^ ]*|<path>|g; s|[0-9A-F]{32}|<hash>|g' \
        | sort | uniq -c | sort -rn | head -$MAX_LISTED
fi
# a reference to a package that is not on disk (e.g. a git-ignored pack missing from this checkout) logs below Warning
MISSING=$(grep -E "Can't find file|Unable to find package|Failed to load '/Game/|Failed to find object" "$LOG.once" \
    | grep -oE "/Game/[A-Za-z0-9_]+" | sort | uniq -c | sort -rn)
if [ -n "$MISSING" ]; then
    echo "Missing packages by top folder (references the cook could not load):"
    echo "$MISSING" | head -$MAX_LISTED
fi
rm -f "$LOG.once"
if [ $STATUS -ne 0 ]; then
    echo "PACKAGE FAILED (exit $STATUS)" >&2
    exit 1
fi

mkdir -p "$RUN_LOG_DIR"
# the game reads -ExecCmds after its first map loads; -abslog puts each run's log beside the game
printf '@echo off\r\nstart "" "%%~dp0%s.exe" -windowed -ResX=%d -ResY=%d -abslog="%%~dp0RunLogs\\%s.log" -ExecCmds="%s"\r\n' \
    "$WOR_GAME_TARGET" "$RESOLUTION_X" "$RESOLUTION_Y" "$WOR_GAME_TARGET" "$PERF_CMDS" > "$GAME_DIR/Play_1080p.bat"

echo "Size: $(du -sh "$GAME_DIR" | cut -f1)"
echo "Exe: $GAME_DIR/$WOR_GAME_TARGET.exe"
echo "Launch for measuring: $GAME_DIR/Play_1080p.bat (log: $RUN_LOG_DIR/$WOR_GAME_TARGET.log)"
echo "PACKAGE OK"
