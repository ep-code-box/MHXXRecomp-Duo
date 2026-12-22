#!/bin/bash
# Builds the lower-screen companion's data (android/res/raw/dex_*.json) from YOUR OWN copy of the game, the Korean
# patch you play with and the MHGU database (third_party/mhgu-database/SOURCE.txt). Nothing here downloads anything.
# The output is extracted game data: keep it to yourself (it is in .gitignore) and never publish it or an APK.
#
#   tools/build-companion-data.sh <game romfs> <Korean patch romfs> <mhgu.db>
#
# The Android build (android/apk.mk) runs it by itself, the first time and whenever a generator changes.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ $# -ne 3 ]]; then
  echo 'Usage: tools/build-companion-data.sh ROMFS PATCH_ROMFS MHGU_DB' >&2
  exit 2
fi
romfs=$1 patch=$2 db=$3
py=${PY:-python3}  # (make passes the tools venv's)
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
"$py" tools/build_dex_data.py --romfs "$romfs" --patch-romfs "$patch" --output "$tmp/dex_quests.json"
"$py" tools/build_dex_equipment.py --romfs "$romfs" --patch "$patch" --quests "$tmp/dex_quests.json" --output "$tmp/dex_equipment.json"
"$py" tools/build_dex_field.py --romfs "$romfs" --patch "$patch" --database "$db" --quests "$tmp/dex_quests.json" --output "$tmp/dex_field.json"
"$py" tools/import_game_rewards.py --romfs "$romfs" --database "$db" --input "$tmp/dex_field.json" --output "$tmp/dex_field.json"
"$py" tools/add_dex_game_text.py --romfs "$romfs" --quests "$tmp/dex_quests.json" --equipment "$tmp/dex_equipment.json" --input "$tmp/dex_field.json" --output "$tmp/dex_field.json"
"$py" tools/add_dex_mhgu_combat.py --db "$db" --input "$tmp/dex_field.json" --output "$tmp/dex_field.json"
"$py" tools/add_dex_stay.py --romfs "$romfs" --input "$tmp/dex_field.json" --output "$tmp/dex_field.json"
"$py" tools/import_quest_small_monsters.py --romfs "$romfs" --input "$tmp/dex_field.json" --output "$tmp/dex_field.json"
"$py" tools/import_account_items.py --romfs "$romfs" --db "$db" --input "$tmp/dex_field.json" --output "$tmp/dex_field.json"
[[ -x build/mhxx-texextract ]] || sh tools/texextract/build.sh
"$py" tools/build_dex_maps.py --romfs "$romfs" --output "$tmp/dex_maps.json"
# Install only after every generator succeeded. The game files are only read.
for f in dex_quests.json dex_equipment.json dex_field.json dex_maps.json; do
  cp "$tmp/$f" "android/res/raw/$f"
done
echo 'Companion data installed in android/res/raw/ (private: do not commit or share).'
