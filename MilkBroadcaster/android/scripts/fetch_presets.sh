#!/usr/bin/env bash
# Кладёт пресеты из presets.txt в assets. Сами .milk в репозитории не храним.
set -euo pipefail
cd "$(dirname "$0")/.."

repo=https://github.com/projectM-visualizer/presets-cream-of-the-crop
commit=0180df21f5e0bd39b9060cc5de420ed2f1f9e509
list=$PWD/presets.txt
out=$PWD/app/src/main/assets/presets

work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
git -C "$work" init -q
git -C "$work" fetch -q --depth 1 "$repo" "$commit"
git -C "$work" --literal-pathspecs restore --source=FETCH_HEAD --worktree --pathspec-from-file="$list"

rm -rf "$out"
mkdir -p "$out"
index=0
while IFS= read -r path; do
    cp "$work/$path" "$out/$(printf %03d "$index").milk"
    index=$((index + 1))
done < "$list"
cp "$list" "$out/index.txt"
echo "Пресетов: $index"
