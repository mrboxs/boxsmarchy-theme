#!/usr/bin/env bash
set -euo pipefail

project_root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
cd -- "$project_root"

command -v rsvg-convert >/dev/null
command -v magick >/dev/null
command -v omarchy >/dev/null
command -v fc-match >/dev/null

python3 tools/generate.py
declare -A colors
while IFS=$'\t' read -r key value; do
  colors[$key]=$value
done < <(omarchy theme color --file "$project_root/colors.toml" --raw)

staging_dir=$(mktemp -d)
trap 'rm -rf -- "$staging_dir"' EXIT

mkdir -p backgrounds assets/themes

# Keep the existing README swatches in sync with the generated theme.
roles=(background lighter_background selection accent
       selection_foreground foreground light_foreground muted
       red orange yellow green cyan blue magenta brown)
labels=(Background Panel Selection Focus
        "UI text" "Terminal text" "Secondary text" Comments
        Red Orange Yellow Green Cyan Blue Magenta Brown)
swatches=()
for i in "${!roles[@]}"; do
  x=$((16 + i % 4 * 176))
  y=$((14 + i / 4 * 100))
  color=${colors[${roles[i]}]}
  swatches+=(
    -fill "$color" -stroke "${colors[muted]}" -strokewidth 1
    -draw "rectangle $x,$y $((x+159)),$((y+38))"
    -stroke none -fill "${colors[selection_foreground]}" -pointsize 16
    -annotate "+$x+$((y+62))" "${labels[i]}"
    -fill "${colors[light_foreground]}" -pointsize 14
    -annotate "+$x+$((y+83))" "$color"
  )
done
magick -size 720x406 "xc:${colors[background]}" -font "$(fc-match -f '%{file}' monospace)" \
  "${swatches[@]}" -depth 8 -strip assets/palette.png

rsvg-convert -w 600 -h 600 icon.svg -o icon.png
rsvg-convert -w 1600 logo.svg -o "$staging_dir/wallpaper-logo.png"
magick -size 3840x2160 "xc:${colors[background]}" \
  "$staging_dir/wallpaper-logo.png" -gravity center -composite \
  -depth 8 assets/boxsmarchy-wallpaper.png
magick assets/boxsmarchy-wallpaper.png \
  -define webp:lossless=true backgrounds/00-boxsmarchy-dark.webp
magick preview.png -strip -resize '1200>' -quality 80 assets/themes/boxsmarchy.webp
magick -size 3840x2160 "xc:${colors[background]}" \
  icon.png -gravity center -composite -depth 8 backgrounds/01-omarchy-mark.png
rsvg-convert -w 800 logo.svg -o unlock.png

# Keep the legacy preview for older installations that still use unlock.png.
plymouth_assets="${OMARCHY_PATH:-/usr/share/omarchy}/default/plymouth"
for asset in entry lock bullet; do
  if [[ ! -f $plymouth_assets/$asset.png ]]; then
    printf 'Skipping legacy unlock preview (missing %s.png)\n' "$asset"
    exit 0
  fi
  magick "$plymouth_assets/$asset.png" -channel RGB \
    +level-colors "${colors[splash_foreground]},${colors[splash_foreground]}" "$staging_dir/$asset.png"
done

logo_w=$(magick identify -format '%w' unlock.png)
logo_h=$(magick identify -format '%h' unlock.png)
entry_w=$(magick identify -format '%w' "$staging_dir/entry.png")
entry_h=$(magick identify -format '%h' "$staging_dir/entry.png")
logo_x=$(( (1920 - logo_w) / 2 ))
logo_y=$(( (1080 - logo_h) / 2 ))
entry_x=$(( (1920 - entry_w) / 2 ))
entry_y=$(( logo_y + logo_h + 40 ))
lock_h=$(( entry_h * 8 / 10 ))
lock_w=$(( 84 * lock_h / 96 ))
lock_x=$(( entry_x - lock_w - 15 ))
lock_y=$(( entry_y + entry_h / 2 - lock_h / 2 ))
bullet_y=$(( entry_y + entry_h / 2 - 4 ))
bullet_args=()
for i in 0 1 2 3; do
  bullet_x=$(( entry_x + 20 + i * 12 ))
  bullet_args+=( '(' "$staging_dir/bullet.png" -resize 7x7 ')' \
    -geometry "+${bullet_x}+${bullet_y}" -composite )
done

magick -size 1920x1080 "xc:${colors[background]}" \
  unlock.png -geometry "+${logo_x}+${logo_y}" -composite \
  "$staging_dir/entry.png" -geometry "+${entry_x}+${entry_y}" -composite \
  '(' "$staging_dir/lock.png" -resize "${lock_w}x${lock_h}" ')' \
  -geometry "+${lock_x}+${lock_y}" -composite \
  "${bullet_args[@]}" preview-unlock.png
