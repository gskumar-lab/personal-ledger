# ledger-app

A keyboard-driven desktop & CLI ledger app for tracking who owes you and who you owe,
with multi-entry transaction history, configurable reminders, CSV/PDF exports, and Git sync.

![The ledger with a record selected](docs/screenshot.png)

## What it does

- **All** queue by default, plus **To receive**, **To give**, **Settled**, and **Overdue**
  queues; filter by **tags** and live search, and sort by due date, remaining balance,
  name, or newest (remembered between launches).
- **Simple Khata model (`You Gave` / `You Got`):** Every account and transaction uses
  two intuitive actions — **You Gave** (money left you) and **You Got** (money came in) —
  with exact integer minor-unit math (`qint64`) and a **Passbook** timeline showing the
  running balance after every entry.
- **Single-contact & full statements:** Export a per-contact **Statement** PDF directly
  from the detail pane, or export **Summary CSV**, **Entries CSV**, and full **PDF Statement**
  from **Export** (`X`).
- **Dedicated Phone & Tags fields** in the account dialog, plus quick due-date chips
  (`Today`, `+7d`, `+30d`, `Clear`).
- **Quick entry actions:** `Full balance` and `Today` presets plus a live balance preview
  showing when an entry settles to zero or flips direction.
- **Header totals** for **TO RECEIVE**, **TO GIVE**, and **NET**, plus **Reminders** (`M`)
  with configurable window (`3`, `7`, `14`, `30` days) and direct **Log** / **Remind** / **Open** actions.
- **Editable & copyable WhatsApp reminder** (`W`) with a **Copy message** action.
- **Settings** (`,`): customize currency symbol, upcoming reminder window, and text size.
- **Git sync** (`G`) with autosync toggle, async remote adoption, and **smart 3-way JSON merge**
  for concurrent edits across devices (with manual fallback when needed).
- **Export** (`X`) to **Summary CSV**, **Entries CSV**, and printable **PDF Statement**.
- **Undo / Redo** (`Ctrl+Z` / `Ctrl+Shift+Z`) plus an inline **Undo** button in the status bar.
- **Responsive layout & theme adaptation:** automatically follows light and dark Omarchy themes
  and adapts to narrow windows with a slide-in detail view.

## Easy Install (All Distributions)

`./bin/install` automatically detects your distribution, installs any missing Qt 6
build/runtime dependencies, builds `ledger-app`, creates the native package
(`.pkg.tar.zst`, `.deb`, or `.rpm`), and installs the binary, launcher entry, and
icon.

### 1. Arch Linux / Omarchy / Manjaro / EndeavourOS
```bash
sudo pacman -S --needed git base-devel
git clone https://github.com/gskumar-lab/personal-ledger.git
cd personal-ledger
./bin/install
```

### 2. Debian / Ubuntu / Linux Mint / Pop!_OS
```bash
sudo apt-get update && sudo apt-get install -y git
git clone https://github.com/gskumar-lab/personal-ledger.git
cd personal-ledger
./bin/install
```

### 3. Fedora / RHEL / CentOS / Rocky Linux / AlmaLinux
```bash
sudo dnf install -y git
git clone https://github.com/gskumar-lab/personal-ledger.git
cd personal-ledger
./bin/install
```

### 4. openSUSE / SUSE
```bash
sudo zypper install -y git
git clone https://github.com/gskumar-lab/personal-ledger.git
cd personal-ledger
./bin/install
```

## Shortcuts

| Key | Action |
| --- | --- |
| `↑` `↓` | Move through the list |
| `Space` / `Enter` | Log an entry on the selected record |
| `A` | Add an account |
| `E` | Edit the selected account |
| `D` | Delete the selected account |
| `R` | Remove the latest entry (history rows also have Edit / Remove) |
| `W` | WhatsApp reminder |
| `M` | Reminders |
| `S` | Sort order |
| `/` | Search |
| `1` `2` `3` `4` `5` | To receive, to give, settled, all, overdue |
| `G` | Git sync |
| `X` | Export ledger (Summary CSV, Entries CSV, PDF Statement) |
| `,` | Settings (currency, reminder window, text size) |
| `Ctrl+Z` | Undo |
| `Ctrl+Shift+Z` | Redo |
| `Ctrl +` / `Ctrl −` | Larger or smaller text |
| `Ctrl 0` | Reset text size |
| `F5` | Reload the data file |
| `Esc` | Close overlay/details or clear filters |
| `?` | All shortcuts |
| `Q` | Quit |

## Build and test

```sh
./bin/build
./bin/test
./bin/install
```

## Command line

The same binary works without a display, for agents and scripts:

```sh
ledger-app check --json
ledger-app list --filter receive --json
ledger-app reminders --json
ledger-app add --name "Asha" --amount 500 --due 2026-12-20 --tags rent --json
ledger-app pay --id <ID> --type got --amount 200 --desc "UPI" --json
ledger-app export --csv ~/Documents/summary.csv --json
ledger-app export --payments-csv ~/Documents/entries.csv --json
ledger-app export --pdf ~/Documents/statement.pdf --json
ledger-app export --account <ID> --pdf ~/Documents/contact_statement.pdf --json
ledger-app skill install
ledger-app open
```

## Where the data lives

`~/.local/share/ledger-app/data.json` (schema v2, or `$XDG_DATA_HOME/ledger-app/data.json`),
created on first run with a Git repository beside it for sync. External edits are picked up
while the window is open.

Preferences (`sync/automatic`, `ui/textSize`, `ui/sortMode`, `ledger/currency`,
`ledger/reminderDays`) are stored in `~/.config/ledger-app/ledger-app.ini` (or `$XDG_CONFIG_HOME`).

## License

Licensed under the [MIT License](LICENSE).
