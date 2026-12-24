# Boxsmarchy

A dark [Omarchy](https://omarchy.org/) theme with charcoal panels, silver accents,
and a [One Dark palette](assets/palette.png) for the terminal and editors.

![Tidehold — a stone bridge leads across a misty inlet to a seaside citadel](backgrounds/00-tidehold.webp)

## Install

This command installs and activates Boxsmarchy from `main`, replacing any
previous installation.

```bash
omarchy theme install https://github.com/mrboxs/omarchy-boxsmarchy-theme
```

### Install from `dev`

Use the local installer for the latest wallpapers and the bundled
[LazyVim configuration](neovim.lua). Omarchy filters out Lua files on direct Git installs.

```bash
git clone --branch dev https://github.com/mrboxs/omarchy-boxsmarchy-theme.git &&
  cd omarchy-boxsmarchy-theme &&
  bash tools/install.sh
```

The installer backs up the previous theme under `~/.local/state/omarchy/theme-backups/`.
Use `bash tools/install.sh --no-apply` to install without switching themes.

## Wallpapers

**Tidehold Live** is the default. Run `omarchy theme bg next` to cycle through the collection.

| 4K wallpaper | Animation |
| --- | --- |
| [Tidehold](backgrounds/00-tidehold.webp) | [Intro](backgrounds/intros/00-tidehold.mp4) · [Loop](backgrounds/loops/00-tidehold.mp4) |
| [Ashen Watch](backgrounds/01-ashen-watch.webp) | [Intro](backgrounds/intros/01-ashen-watch.mp4) · [Loop](backgrounds/loops/01-ashen-watch.mp4) |
| [The Last Vow](backgrounds/02-the-last-vow.webp) | [Intro](backgrounds/intros/02-the-last-vow.mp4) · [Loop](backgrounds/loops/02-the-last-vow.mp4) |
| [Kingfall](backgrounds/03-kingfall.webp) | [Intro](backgrounds/intros/03-kingfall.mp4) · [Loop](backgrounds/loops/03-kingfall.mp4) |
| [Cinder Reign](backgrounds/04-cinder-reign.webp) | [Intro](backgrounds/intros/04-cinder-reign.mp4) · [Loop](backgrounds/loops/04-cinder-reign.mp4) |
| [Last Stop](backgrounds/05-last-stop.webp) | [Intro](backgrounds/intros/05-last-stop.mp4) · [Loop](backgrounds/loops/05-last-stop.mp4) |
| [Cold Forge](backgrounds/06-cold-forge.webp) | Static |

Animated wallpapers have a 5.5-second intro and an 8-second loop.
Cinder Reign includes brief lightning flashes.

## Update or remove

- **Update an Omarchy install** with `git -C ~/.config/omarchy/themes/boxsmarchy pull --ff-only`.
  Run `omarchy theme refresh` if Boxsmarchy is active.
- **Update a local install** with `git pull --ff-only && bash tools/install.sh` from your checkout.
- **Remove Boxsmarchy** with `omarchy theme remove boxsmarchy`.

## Customize

Edit [palette.toml](palette.toml) in your local checkout, then rebuild and
apply the theme. The generator requires Python 3.11 or newer.

```bash
python3 tools/generate.py && bash tools/install.sh
```

[MIT License](LICENSE)
