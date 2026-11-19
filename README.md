# ledger-app

The FinTUI ledger script (`~/.local/scripts/ledger-tui.sh`) as a
keyboard-driven desktop app for Omarchy. It reads and writes the same
`~/.fintui/data.json` as the shell script, so both can be used on the same
data.

![The ledger with a record selected](docs/screenshot.png)

## What it does

- Pending and settled accounts, with the balance, notes, and payment history
  for the selected record.
- Add, edit, and delete records.
- Remove individual payments from a record's history, behind a confirmation
  step.
- Log money received or given; a balance that reaches zero settles the record
  exactly like the TUI.
- Totals for money to receive and money to pay.
- Reminders for overdue records and records due within seven days.
- A WhatsApp reminder with the same message the TUI sends.
- Git sync after every change, with an autosync toggle in the Git panel, plus
  manual sync and conflict resolution.
- CSV export with the TUI's columns.
- Undo and redo, live search, and sorting by due date, remaining balance,
  name, or newest.
- Five text sizes, adjustable with `Ctrl +`, `Ctrl −`, and `Ctrl 0`, or from
  the `Aa` menu beside Sort; the choice is remembered between launches.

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
| `1` `2` `3` | Pending, settled, all |
| `G` | Git sync |
| `X` | Export CSV |
| `Ctrl+Z` | Undo |
| `Ctrl+Shift+Z` | Redo |
| `Ctrl +` / `Ctrl −` | Larger or smaller text |
| `Ctrl 0` | Reset text size |
| `F5` | Reload the data file |
| `?` | All shortcuts |
| `Q` | Quit |

## Build and install

```sh
bin/build
bin/test
bin/install
```

`bin/install` builds the Arch package and installs the app, its launcher entry,
and its icon. The app then appears in the launcher (`Super + Space`).

## Command line

The same binary works without a display, for agents and scripts:

```sh
ledger-app check --json
ledger-app export --csv ~/ledger.csv --json
ledger-app skill install
ledger-app open
```

`check` validates the data file and prints the totals and reminders. `export`
writes the CSV. `skill install` installs a short skill that teaches an agent
these commands. Both commands exit 0 on success and 1 on failure, with the
reason on stderr.

## Languages

The window follows Omarchy's language (Setup → Language) live and ships
English plural forms plus a Hindi catalog in `src/i18n/`. Untranslated strings
fall back to English, and the `.desktop` entry carries the Hindi name and
comment too.

## Where the data lives

`~/.fintui/data.json`, created on first run, with a Git repository beside it
for sync. The app never keeps a second copy: the file is the source of truth,
and external edits are picked up while the window is open.

The autosync preference and text size are the only settings kept outside the
data file, in `~/.config/ledger-app/ledger-app.ini` (or `$XDG_CONFIG_HOME`).
The text size lives under `ui/textSize`.
