#!/usr/bin/env bash
# Rebuild the silent OWE companions from the original 4K wallpaper.
set -euo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
work=$(mktemp -d)
trap 'rm -rf -- "$work"' EXIT
case ${1:-} in
  tidehold)     name=00-tidehold ;;
  ashen-watch)  name=01-ashen-watch ;;
  the-last-vow) name=02-the-last-vow ;;
  kingfall)     name=03-kingfall ;;
  cinder-reign) name=04-cinder-reign ;;
  last-stop)    name=05-last-stop ;;
  *) printf "Usage: %s {tidehold|ashen-watch|the-last-vow|kingfall|cinder-reign|last-stop}\n" "$0" >&2; exit 2 ;;
esac

"${CXX:-c++}" -std=c++17 -O3 -Wall -Wextra "tools/$1.cpp" -o "$work/render"
ffmpeg -v error -i "backgrounds/$name.webp" -frames:v 1 -vf scale=2560:1440:flags=lanczos \
  -pix_fmt rgb24 -f rawvideo "$work/source.rgb"

render() {
  "$work/render" "$@" < "$work/source.rgb"
}

# Match the intro to the loop and check the first sample of a second period.
# Only frames 0..191 go into the loop so the join never holds an extra frame.
render loop 0 > "$work/start.rgb"
render intro 131 | cmp "$work/start.rgb" -
render loop 192 | cmp "$work/start.rgb" -

for scene in intro loop; do
  printf 'Rendering %s %s…\n' "$name" "$scene"
  render "$scene" | ffmpeg -hide_banner -loglevel error -f rawvideo -pixel_format rgb24 \
    -video_size 2560x1440 -framerate 24 -i pipe:0 -an \
    -vf 'scale=out_color_matrix=bt709:out_range=tv,format=yuv420p' \
    -c:v libx264 -threads 3 -preset veryfast -crf 15 -g 192 -sc_threshold 0 \
    -colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv \
    -movflags +faststart "$work/$scene.mp4"
done

for scene in intro loop; do
  install -Dm644 "$work/$scene.mp4" "backgrounds/${scene}s/$name.mp4"
done
