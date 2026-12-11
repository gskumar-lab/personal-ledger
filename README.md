# ledger-app

A keyboard-driven desktop & CLI Khata and personal ledger app for tracking who owes you
and who you owe, with `You Gave` / `You Got` entries, passbook running balances,
single-contact & full PDF/CSV statements, configurable reminders, and Git sync.

![The ledger with a record selected](docs/screenshot.png)

<details>
<summary>More screenshots (Daybook, You Gave / You Got &amp; Settings)</summary>

![Daybook cross-contact chronological timeline](docs/screenshot-daybook.png)
![Recording a You Got entry with live balance preview](docs/screenshot-entry.png)
![Settings dialog for currency, reminder window, and text size](docs/screenshot-settings.png)

</details>

## How it works

Every account and transaction uses two physical directions:

- **You Gave (`gave`)** — money left your pocket (you lent them money, or you paid them back) → moves the balance toward **they owe you** (`+`).
- **You Got (`got`)** — money came into your pocket (they paid you back, or you borrowed from them) → moves the balance toward **you owe them** (`−`).
- **Remaining** = `Total You Gave − Total You Got` (zero marks the account as **Settled**).

## What it does

- **50-50 Contacts split & Daybook view (`V` / `Ctrl+1`, `Ctrl+2`):** Switch between the
  **Contacts** 50-50 split (accounts list + passbook) and the **Daybook** cross-contact
  chronological timeline (filterable by `You Gave` / `You Got`, date range `Today` / `7d` /
  `30d` / `This month`, `#tag`, and live search, with period totals, inline **Edit**, and
  one-click **Open** to jump to the contact's passbook).
- **Queues, tags & search:** **All** queue by default, plus **To receive**, **To give**,
  **Settled**, and **Overdue** (`1`–`5`); filter by **#tags** and live search (`/`), and sort
  by due date, remaining balance, name, or newest (remembered between launches).
- **Passbook timeline:** Selecting an account shows **Remaining**, **Total You Gave**,
  **Total You Got**, due status, phone, tags, notes, **`− You Gave`** / **`+ You Got`**
  quick buttons, and a **Passbook** list with the running balance after every entry.
- **Edit & remove entries:** Add or edit any entry (date, amount, direction, description)
  or remove individual entries behind a confirmation step (the last remaining entry is protected).
- **Quick entry helpers:** **Settle full balance** and **Today** presets, plus a plain-English
  **AFTER THIS** preview showing who owes whom, `SETTLES`, or `FLIPS WHO OWES`.
- **Account details & dates:** Dedicated **Phone** and **Tags** fields plus quick due-date
  chips (`Today`, `+7d`, `+30d`, `Clear`).
- **Header totals & Reminders (`M`):** Live **TO RECEIVE**, **TO GIVE**, and **NET** totals,
  plus **Reminders** for overdue and upcoming accounts (configurable `3`, `7`, `14`, or `30`
  days) with direct **Log**, **Remind**, and **Open** actions.
- **WhatsApp reminder (`W`):** Pre-filled, editable reminder message with **Copy message**
  and one-click **Open WhatsApp**.
- **Single-contact & full exports (`X`):** Export a per-contact passbook **Statement** PDF
  directly from the detail pane, or export **Summary CSV**, **Entries CSV** (with running
  balance), and full **PDF Statement**.
- **Git sync (`G`):** Automatic sync after every change (toggleable), async remote adoption,
  and **smart 3-way JSON merge** for concurrent edits across devices (falling back to manual
  conflict resolution when needed).
- **Settings (`,`):** Customize currency symbol (`₹`, `$`, `€`, `£`, `¥`, or custom),
  upcoming reminder window, and text size (`Ctrl +`, `Ctrl −`, `Ctrl 0`, or the `Aa` menu).
- **Undo / Redo (`Ctrl+Z` / `Ctrl+Shift+Z`):** Full snapshot history with an inline **Undo**
  button in the status bar.
- **Theme & layout:** Adapts automatically to light and dark Omarchy themes, follows Hyprland
  window rounding, fits screen bounds, wraps header and Daybook filter controls cleanly at
  larger text scales or narrow widths, and provides a slide-in detail view on narrow windows.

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
<details>
<summary>Manual dependency install & makepkg build</summary>

```bash
sudo pacman -S --needed base-devel qt6-base qt6-declarative qt6-wayland xdg-desktop-portal git
cd pkgbuild && makepkg -fsi
```
</details>

### 2. Debian / Ubuntu / Linux Mint / Pop!_OS
```bash
sudo apt-get update && sudo apt-get install -y git
git clone https://github.com/gskumar-lab/personal-ledger.git
cd personal-ledger
./bin/install
```
<details>
<summary>Manual dependency install & .deb build</summary>

```bash
sudo apt-get update
sudo apt-get install -y \
  git g++ make qmake6 qt6-base-dev qt6-declarative-dev \
  qml6-module-qtquick qml6-module-qtquick-window \
  qml6-module-qtquick-controls qml6-module-qtquick-layouts \
  qml6-module-qtquick-templates qml6-module-qtqml-models \
  qml6-module-qtqml-workerscript libxkbcommon-dev xdg-desktop-portal

./debian/build-deb.sh
sudo apt install -y --no-install-recommends ./build/ledger-app_*.deb
```
</details>

### 3. Fedora / RHEL / CentOS / Rocky Linux / AlmaLinux
```bash
sudo dnf install -y git
git clone https://github.com/gskumar-lab/personal-ledger.git
cd personal-ledger
./bin/install
```
<details>
<summary>Manual dependency install & .rpm build</summary>

```bash
sudo dnf install -y gcc-c++ make rpm-build qt6-qtbase-devel qt6-qtdeclarative-devel git xdg-desktop-portal
./rpm/build-rpm.sh
sudo dnf install -y build/rpmbuild/RPMS/*/*.rpm
```
</details>

### 4. openSUSE / SUSE
```bash
sudo zypper install -y git
git clone https://github.com/gskumar-lab/personal-ledger.git
cd personal-ledger
./bin/install
```
<details>
<summary>Manual dependency install & .rpm build</summary>

```bash
sudo zypper install -y gcc-c++ make rpm-build qt6-base-devel qt6-declarative-devel git xdg-desktop-portal
./rpm/build-rpm.sh
sudo zypper install -y --allow-unsigned-rpm build/rpmbuild/RPMS/*/*.rpm
```
</details>

## Shortcuts

| Key | Action |
| --- | --- |
| `↑` `↓` | Move through the list |
| `V` | Switch between Contacts and Daybook views |
| `Ctrl+1` / `Ctrl+2` | Open Contacts / Daybook view |
| `Space` / `Enter` | Log an entry on the selected record (Contacts) or edit entry (Daybook) |
| `A` | Add an account |
| `E` | Edit the selected account |
| `D` | Delete the selected account |
| `R` | Remove the latest entry (passbook rows also have Edit / Remove) |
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

The same binary works headless for scripts and agents (`--data-dir DIR` targets a custom
directory, `--json` outputs structured JSON, and commands exit `0` on success):

```sh
ledger-app check --json
ledger-app list --filter receive --tag rent --json
ledger-app daybook --type got --range 7d --json
ledger-app reminders --json
ledger-app add --name "Asha" --amount 500 --due 2026-12-20 --phone 919876543210 --tags rent --json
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
