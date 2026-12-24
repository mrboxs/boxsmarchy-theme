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
  00-boxsmarchy-dark.webp
  01-omarchy-mark.png
  02-wachenburg-in-fog.webp
  03-gothic-kingdom.webp
  04-railway-at-dusk.webp
  05-moonlight.webp
  06-cold-forge.webp
  07-ashen-watch.webp
  08-last-stop.webp
  intros/07-ashen-watch.mp4
  loops/07-ashen-watch.mp4
  intros/08-last-stop.mp4
  loops/08-last-stop.mp4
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
  else
    OMARCHY_THEME_WAIT=1 omarchy theme set boxsmarchy
  fi
fi
