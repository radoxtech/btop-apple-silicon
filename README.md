# btop-apple-silicon

**An unofficial fork of [btop++](https://github.com/aristocratos/btop) for MacBooks and other Macs with Apple Silicon, with a detailed GPU panel.** No `sudo` needed.

![btop on an M4 Max](Img/normal.png)

* [GPU panel](#gpu-panel)
* [Build and install](#build-and-install)
* [Screenshots](#screenshots)
* [Features](#features)
* [Terminal and fonts](#terminal-and-fonts)
* [Themes](#themes)
* [Configuration](#configuration)
* [License and credits](#license-and-credits)

## GPU panel

![GPU panel](Img/gpu.png)

| Row | Meaning |
|---|---|
| `GPU` | Share of time the GPU is active, with temperature |
| `PWR` | GPU power |
| `DEV` / `REND` / `TILE` | Device, renderer and tiler utilization |
| `ANE` / `DRAM` | Power of the Neural Engine (the AI cores) and of the memory |
| `DVFS` | Share of active time in each GPU frequency state, and the most used frequency |
| `USED` | GPU memory actually in use, and its share of the Mac's unified memory |
| `BW` | Memory bandwidth, and its share of the chip's peak, where the chip reports it |

The panel is always shown at startup; press `5` to toggle it.

This fork also shows CPU power in watts in the CPU box, next to the temperature.

Developed on an M4 Max; other chips are untested. The readings come from private, undocumented macOS interfaces, so some may be missing or stop working on other chips or macOS versions. The `ANE` and `DRAM` bars are scaled to approximate peak values.

## Build and install

Requires [Homebrew](https://brew.sh). The script installs `llvm`, `make` and `coreutils` if they are missing.

```bash
git clone https://github.com/radoxtech/btop-apple-silicon.git
cd btop-apple-silicon
./build-macos.sh
./bin/btop
```

To install to `/usr/local`, including the themes:

```bash
sudo gmake install
```

Append `PREFIX=/target/dir` to install somewhere else. To remove it, run `sudo gmake uninstall` with the same `PREFIX`.

This fork has no prebuilt binaries. `brew install btop` installs the original btop++, without the changes described here.

## Screenshots

#### Main menu

![Main menu](Img/main-menu.png)

#### Options

![Options menu](Img/options-menu.png)

#### Help and keybindings

![Help menu](Img/help-menu.png)

## Features

From btop++:

* Usage and stats for processor, memory, disks, network, processes and battery.
* Full mouse support and a game inspired menu system.
* Detailed stats for a selected process, filtering, sorting and tree view.
* Send any signal to a selected process.
* Auto scaling network graph, and IO activity and speeds for disks.
* Themes, custom presets and selectable graph symbols.
* All config file options can be changed from the UI.

## Terminal and fonts

For the best experience use a terminal with 24-bit truecolor. In a terminal without it, start btop with `--low-color` for 256 colors or `--tty` for 16 colors.

The graphs need a UTF-8 locale and a font with braille characters. If they look wrong, change the terminal font, or set the graph symbol to `block` or `tty` in the options.

## Themes

`gmake install` installs the themes from the [themes](themes) folder. Put your own in `~/.config/btop/themes`, or point to another folder with `--themes-dir`. Pick a theme in the options menu.

## Configuration

Settings are stored in `~/.config/btop/btop.conf` (or `$XDG_CONFIG_HOME/btop`), which is created automatically. To see every option with its description:

```bash
btop --default-config
```

Command line options:

```text
Usage: btop [OPTIONS]

Options:
  -c, --config <file>     Path to a config file
  -d, --debug             Start in debug mode with additional logs and metrics
  -f, --filter <filter>   Set an initial process filter
      --force-utf         Override automatic UTF locale detection
  -l, --low-color         Disable true color, 256 colors only
  -p, --preset <id>       Start with a preset (0-9)
  -t, --tty               Force tty mode with ANSI graph symbols and 16 colors only
      --themes-dir <dir>  Path to a custom themes directory
      --no-tty            Force disable tty mode
  -u, --update <ms>       Set an initial update rate in milliseconds
      --default-config    Print default config to standard output
  -h, --help              Show this help message and exit
  -V, --version           Show a version message and exit (more with --version)
```

## License and credits

[Apache License 2.0](LICENSE), same as [btop++](https://github.com/aristocratos/btop) by [Aristocratos](https://github.com/aristocratos), who wrote almost all of this program. To support that work, see [the author's sponsors page](https://github.com/sponsors/aristocratos).

Parts of the GPU collector are ported from [macmon](https://github.com/vladkens/macmon) and [mactop](https://github.com/metaspartan/mactop) (both MIT). See [NOTICE](NOTICE) and [LICENSES](LICENSES).

Not affiliated with the btop++ authors or Apple. Please report problems with this fork here, not to the btop++ project. For Linux and BSD, use the original btop++.
