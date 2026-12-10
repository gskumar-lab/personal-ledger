# ledger-app

A keyboard-driven desktop ledger app for tracking who owes you and who you owe,
with payment history, due-date reminders, CSV/PDF exports, and Git sync.

![The ledger with a record selected](docs/screenshot.png)

## What it does

- **All** queue by default, plus **To receive**, **To give**, and **Settled**
  queues; selecting a record shows its **Remaining**, **Initial**, and
  **Received** / **Paid** amounts, due status, notes, action buttons, and
  payment history.
- Add, edit, and delete records with a **To receive** / **To give** selector in
  the account dialog.
- Remove individual payments from a record's history, behind a confirmation
  step (the initial balance entry cannot be removed separately).
- Log money received or given (defaulting to the account's current direction);
  a balance that reaches zero marks the record as settled.
- Header totals for **TO RECEIVE** and **TO GIVE**, plus **Reminders** (`M`)
  with a live count of overdue records and records due within seven days.
- A WhatsApp reminder (`W`) with a pre-filled message for money owed to you.
- Git sync after every change, with an autosync toggle in the Git panel, plus
  manual sync, remote management, and conflict resolution.
- Export from the header **Export** button (`X`) to **Summary CSV**, **Detailed
  Payments CSV**, and printable **PDF Statement**.
- Undo and redo, live search, and sorting by due date, remaining balance,
  name, or newest (remembered between launches).
- Five text sizes, adjustable with `Ctrl +`, `Ctrl −`, and `Ctrl 0`, or from
  the `Aa` menu beside Sort; the choice is remembered between launches.
- Floating window and dialog dimensions fit within the available screen bounds.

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
Install `git` (if missing), clone the repo, and run `./bin/install`:
```bash
sudo apt-get update && sudo apt-get install -y git
git clone https://github.com/gskumar-lab/personal-ledger.git
cd personal-ledger
./bin/install
```
`./bin/install` automatically installs missing Qt 6 development/QML packages
(`g++`, `make`, `qmake6`, `qt6-base-dev`, `qt6-declarative-dev`,
`qml6-module-qtquick`, `qml6-module-qtquick-window`, `qml6-module-qtquick-controls`,
`qml6-module-qtquick-layouts`, `qml6-module-qtquick-templates`,
`qml6-module-qtqml-models`, `qml6-module-qtqml-workerscript`, `libxkbcommon-dev`)
before building and installing the `.deb` package.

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
# Or using debhelper: dpkg-buildpackage -us -uc -b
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
| `Space` / `Enter` | Log a payment on the selected record |
| `A` | Add an account |
| `E` | Edit the selected account |
| `D` | Delete the selected account |
| `R` | Remove the latest payment (history rows also have Remove) |
| `W` | WhatsApp reminder |
| `M` | Reminders |
| `S` | Sort order |
| `/` | Search |
| `1` `2` `3` `4` | To receive, to give, settled, all |
| `G` | Git sync |
| `X` | Export ledger (Summary CSV, Payments CSV, PDF Statement) |
| `Ctrl+Z` | Undo |
| `Ctrl+Shift+Z` | Redo |
| `Ctrl +` / `Ctrl −` | Larger or smaller text |
| `Ctrl 0` | Reset text size |
| `F5` | Reload the data file |
| `Esc` | Close overlay or clear search |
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
ledger-app export --csv ~/ledger.csv --json
ledger-app export --payments-csv ~/payments.csv --json
ledger-app export --pdf ~/statement.pdf --json
ledger-app skill install
ledger-app open
```

`check` validates the data file and prints the totals and reminders. `export`
writes a summary CSV (`--csv`), per-payment transactions CSV (`--payments-csv`),
or printable PDF statement (`--pdf`). `skill install` installs a short skill
that teaches an agent these commands. Commands exit 0 on success and 1 on
failure, with the reason on stderr.

## Where the data lives

`~/.fintui/data.json`, created on first run, with a Git repository beside it
for sync. The app never keeps a second copy: the file is the source of truth,
and external edits are picked up while the window is open.

The autosync preference (`sync/automatic`), text size (`ui/textSize`), and
sort order (`ui/sortMode`) are the only settings kept outside the data file, in
`~/.config/ledger-app/ledger-app.ini` (or `$XDG_CONFIG_HOME`).

## License

Licensed under the [MIT License](LICENSE).
