#!/usr/bin/env bash
set -euo pipefail

apply=true
case "${1:-}" in
  '') ;;
  --no-apply) apply=false ;;
  *) printf 'Usage: %s [--no-apply]\n' "$0" >&2; exit 2 ;;
esac

project_root=$(cd -- "$(dirname -- "${BASH_SOURCE[0]}")/.." && pwd)
theme_dir="$HOME/.config/omarchy/themes/boxsmarchy"
files=(
  LICENSE
  colors.toml icons.theme chromium.theme neovim.lua helix.toml vscode-theme.json
  vencord.theme.css zed.json logo.svg
  icon.svg icon.png
  shell.controls.toml shell.menu.toml shell.launcher.toml shell.popups.toml
  shell.notifications.toml
  preview.png unlock.png preview-unlock.png
)
backgrounds=(
  00-tidehold.webp
  01-ashen-watch.webp
  02-the-last-vow.webp
  03-kingfall.webp
  04-cinder-reign.webp
  05-last-stop.webp
  06-cold-forge.webp
  intros/00-tidehold.mp4
  loops/00-tidehold.mp4
  intros/01-ashen-watch.mp4
  loops/01-ashen-watch.mp4
  intros/02-the-last-vow.mp4
  loops/02-the-last-vow.mp4
  intros/03-kingfall.mp4
  loops/03-kingfall.mp4
  intros/04-cinder-reign.mp4
  loops/04-cinder-reign.mp4
  intros/05-last-stop.mp4
  loops/05-last-stop.mp4
)

for file in "${files[@]}" "${backgrounds[@]/#/backgrounds/}"; do
  test -f "$project_root/$file" || {
    printf 'Missing theme file: %s\n' "$file" >&2
    exit 1
  }
done

if $apply; then
  current_theme=$(omarchy theme current)
fi

staging_dir=$(mktemp -d)
trap 'rm -rf -- "$staging_dir"' EXIT
for file in "${files[@]}"; do
  cp -- "$project_root/$file" "$staging_dir/$file"
done
for background in "${backgrounds[@]}"; do
  install -Dm644 -- "$project_root/backgrounds/$background" "$staging_dir/backgrounds/$background"
done

# A local copy keeps the author's Neovim config; repo installs filter Lua.
if [[ -e $theme_dir || -L $theme_dir ]]; then
  backup_root="$HOME/.local/state/omarchy/theme-backups"
  mkdir -p -- "$backup_root"
  backup_dir=$(mktemp -d "$backup_root/boxsmarchy-$(date +%Y%m%d-%H%M%S)-XXXXXX")
  mv -- "$theme_dir" "$backup_dir/theme"
  printf 'Previous Boxsmarchy saved to %s\n' "$backup_dir/theme"
fi

mkdir -p -- "$theme_dir"
cp -a -- "$staging_dir/." "$theme_dir/"
printf 'Installed Boxsmarchy to %s\n' "$theme_dir"

if $apply; then
  # Setting the active theme again cycles its wallpaper.
  if [[ ${current_theme,,} == boxsmarchy ]]; then
    omarchy theme refresh
    # Refresh preserves the selection even if the old filename disappeared.
    current="$HOME/.local/state/omarchy/current"
    if [[ ! -f $current/background ]]; then
      omarchy theme bg set "$current/theme/backgrounds/${backgrounds[0]}"
    fi
  else
    OMARCHY_THEME_WAIT=1 omarchy theme set boxsmarchy
  fi
fi
