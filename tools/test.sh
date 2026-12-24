#!/usr/bin/env bash
set -euo pipefail

cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.."
python3 tools/generate.py --check

# Each clip must have a single, silent video stream with the expected timing.
if command -v ffprobe >/dev/null; then
  check_clip() {
    local clip="backgrounds/$1/$2.mp4" frames=$3 info
    info=$(ffprobe -v error -show_entries stream=codec_name,width,height,pix_fmt,color_space,avg_frame_rate,nb_frames \
      -of csv=p=0 "$clip")
    if [[ $info != "h264,2560,1440,yuv420p,bt709,24/1,$frames" ]]; then
      printf 'Unexpected video format in %s: %s\n' "$clip" "$info" >&2
      exit 1
    fi
  }
  for name in 00-last-stop 01-ashen-watch 03-tidehold 04-the-last-vow 05-kingfall 06-cinder-reign; do
    check_clip intros "$name" 132
    check_clip loops "$name" 192
  done
fi

# Test a palette edit and a local upgrade without touching the running desktop.
scratch=$(mktemp -d)
trap 'rm -rf -- "$scratch"' EXIT
cp -r tools sources palette.toml "$scratch/"
(
  cd "$scratch"
  sed -i 's/^selection = .*/selection = "#445566"/; s/^blue = .*/blue = "#5588aa"/' palette.toml
  python3 tools/generate.py >/dev/null
  grep -q '"editor.selectionBackground": "#445566"' vscode-theme.json
  grep -q 'bg = "#445566"' neovim.lua
  grep -q '^selection = "#445566"' helix.toml
  grep -q '"selection": "#445566"' zed.json
  grep -q '^bright_blue = "#77a0bb"' colors.toml
  grep -q '"terminal.ansiBrightBlue": "#77a0bb"' vscode-theme.json
  grep -q '"terminal.ansi.bright_blue": "#77a0bb"' zed.json
  printf 'stale\n' > chromium.theme
  if python3 tools/generate.py --check 2>/dev/null; then
    echo "Expected --check to reject stale files" >&2
    exit 1
  fi
  grep -qx stale chromium.theme
)

export HOME="$scratch/home"
mkdir -p "$HOME"
cat > "$scratch/omarchy" <<'SH'
#!/usr/bin/env bash
printf '%s\n' "$*" >> "$HOME/calls"
if [[ $* == "theme current" ]]; then
  printf '%s\n' "$ACTIVE_THEME"
fi
SH
chmod +x "$scratch/omarchy"
export PATH="$scratch:$PATH"

bash tools/install.sh --no-apply
[[ ! -e $HOME/calls ]]
ACTIVE_THEME="Tokyo Night" bash tools/install.sh
[[ $(<"$HOME/calls") == $'theme current\ntheme set boxsmarchy' ]]

# A refresh should select Last Stop only if the previous wallpaper disappeared.
current="$HOME/.local/state/omarchy/current"
mkdir -p "$current"
ln -s "$HOME/.config/omarchy/themes/boxsmarchy" "$current/theme"
ln -s "$current/theme/backgrounds/removed.webp" "$current/background"
: > "$HOME/calls"
ACTIVE_THEME=Boxsmarchy bash tools/install.sh
[[ $(<"$HOME/calls") == $'theme current\ntheme refresh\ntheme bg set '"$current/theme/backgrounds/00-last-stop.webp" ]]
ln -nsf "$current/theme/backgrounds/01-ashen-watch.webp" "$current/background"
: > "$HOME/calls"
ACTIVE_THEME=Boxsmarchy bash tools/install.sh
[[ $(<"$HOME/calls") == $'theme current\ntheme refresh' ]]
diff -u - <(find "$current/theme/backgrounds" -maxdepth 1 -type f -printf '%f\n' | sort) <<'WALLPAPERS'
00-last-stop.webp
01-ashen-watch.webp
02-cold-forge.webp
03-tidehold.webp
04-the-last-vow.webp
05-kingfall.webp
06-cinder-reign.webp
WALLPAPERS
cmp colors.toml "$HOME/.config/omarchy/themes/boxsmarchy/colors.toml"
diff -qr backgrounds "$HOME/.config/omarchy/themes/boxsmarchy/backgrounds"
echo "Palette, wallpaper and installer checks passed."
