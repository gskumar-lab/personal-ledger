# ledger-app

Manage the personal Khata / ledger in `~/.local/share/ledger-app/data.json` (schema v2).
Do not hand-edit the JSON when these commands can do the work.

## Read & query the ledger

```sh
ledger-app check --json
ledger-app list --filter receive --json
ledger-app daybook --type got --range 7d --json
ledger-app reminders --json
```

- `check --json` returns `ok`, `data_file`, `currency`, `reminder_days`, `accounts`, `pending`, `paid`, `to_receive`, `to_pay`, `net_balance`, `overdue`, `due_soon`, and `reminders`.
- `list` supports `--filter` (`all`, `receive`, `give`, `paid`, `pending`, `overdue`, `due_soon`), `--tag TAG`, and `--search TEXT`.
- `reminders` lists overdue and upcoming due accounts within the configured reminder window.

## Add accounts & log entries

```sh
ledger-app add --name "Asha" --amount 500 --due 2026-12-20 --phone 919876543210 --tags rent --notes "Room deposit" --json
ledger-app pay --id <ACCOUNT_ID> --type got --amount 200 --date 2026-12-11 --desc "UPI" --json
```

Entry `--type` values (Khata model):
- `gave`: **You Gave** — money left you (`+amount`, moves balance toward "they owe you")
- `got`: **You Got** — money came in to you (`-amount`, moves balance toward "you owe them")

## Export

```sh
ledger-app export --csv /path/to/summary.csv --json
ledger-app export --payments-csv /path/to/entries.csv --json
ledger-app export --pdf /path/to/statement.pdf --json
ledger-app export --account <ACCOUNT_ID> --pdf /path/to/contact_statement.pdf --json
```

All commands accept `--data-dir DIR` to target an alternate ledger directory, and `--json` for machine-readable output. Exit 0 on success, 1 on failure.

## Open the window

```sh
ledger-app open
```

The window also supports editing entries, passbook running balances, undo/redo, Git sync with smart 3-way merge, WhatsApp reminders, and settings.
