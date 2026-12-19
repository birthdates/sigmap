# sigmap

[![CI](https://github.com/birthdates/sigmap/actions/workflows/ci.yml/badge.svg)](https://github.com/birthdates/sigmap/actions/workflows/ci.yml)
![C11](https://img.shields.io/badge/C-C11-555555?logo=c)
![License](https://img.shields.io/badge/license-GPL--3.0-blue)

A blazing-fast, zero-dependency **C11 codebase architecture, symbol, complexity, and tech-debt explorer** with both an interactive ANSI/termios TUI dashboard and scriptable CLI/JSON modes.

## Walkthrough

```text
$ make demo
sigmap v0.1.0  •  ./demo
Scanned 4 files (13 symbols, 3 TODOs) in 0.15 ms  •  1.7 KB  •  complexity 14

Language        Files       Code   Comments    Blank   Share  Distribution
--------------------------------------------------------------------------------
C                   1         24          2        3   35.8%  ########
Rust                1         16          1        2   23.9%  #####
Go                  1         15          1        4   22.4%  #####
Python              1         12          2        3   17.9%  ####
--------------------------------------------------------------------------------
TOTAL               4         67          6       12  (total lines: 85)
```

## Why I built this

When jumping into an unfamiliar repository, I wanted a single tiny native binary that answers four questions in milliseconds—with zero runtime setup or external dependencies:

1. What languages make up this codebase and how big is it?
2. Where are the core functions, structs, classes, and enums?
3. Which files are the highest-complexity hotspots?
4. What `TODO` / `FIXME` / `HACK` / `BUG` notes are still open?

## Features

| Feature | Details |
| :--- | :--- |
| **Interactive TUI** | 5 tabbed views (`Overview`, `Languages`, `Symbols`, `Hotspots`, `TODOs`), live `/` search, `j/k`/arrow navigation, `?` help overlay |
| **4 Color Themes** | Cycle `catppuccin`, `tokyonight`, `nord`, and `mono` live with `t` |
| **Bookmarks & Undo/Redo** | Pin important symbols with `b`, undo/redo with `u`/`r`, persisted locally to `~/.sigmap_state.conf` |
| **Multi-Language Engine** | Detects 20 languages (C, C++, Rust, Go, Python, JS/TS, Java, Zig, Shell, Lua, Ruby, Markdown, JSON, YAML, TOML, HTML, CSS, SQL, Makefile) |
| **Complexity & Debt** | Estimates cyclomatic complexity, nesting depth, and extracts `TODO`/`FIXME`/`HACK`/`XXX`/`BUG` annotations |
| **CLI & JSON Modes** | `sigmap stats`, `symbols`, `hotspots`, `todos`, `json`, and `bench` for CI pipelines |
| **Zero Dependencies** | Pure C11 + POSIX. Compiles in under a second on macOS and Linux |

## Quick Start

```bash
git clone https://github.com/birthdates/sigmap.git
cd sigmap
make all
make test
make demo
./sigmap .          # Launch interactive TUI on the current directory
```

## CLI Usage

```bash
./sigmap stats <path>        # Language breakdown & line counts
./sigmap symbols <path>      # Extracted functions, structs, classes, enums
./sigmap hotspots <path>     # Files ranked by complexity & size
./sigmap todos <path>        # TODO / FIXME / HACK / XXX / BUG annotations
./sigmap json <path>         # Machine-readable JSON report
./sigmap bench <path> [N]    # Reproducible scan benchmark
```

## Reproducible Benchmark

Run `make bench` (10 iterations on this repository, Apple Silicon, `cc -O2`):

```text
sigmap benchmark (10 runs) on .
  Files:      15
  Lines:      2440
  Avg / Min:  2.29 ms / 1.91 ms (max 3.85 ms)
  Throughput: 6552 files/s  •  1065828 lines/s
```

## Keyboard Shortcuts (TUI)

| Key | Action |
| :--- | :--- |
| `1`-`5` / `Tab` | Switch dashboard view |
| `j` / `k` / `↑` / `↓` | Move cursor |
| `/` | Live search/filter (`Esc` clears) |
| `s` | Toggle sort mode |
| `b` | Bookmark / pin selected symbol |
| `u` / `r` | Undo / Redo bookmark change |
| `t` | Cycle color theme |
| `?` | Toggle help overlay |
| `q` | Save state & quit |

## License

Licensed under the [GNU General Public License v3.0](LICENSE).
