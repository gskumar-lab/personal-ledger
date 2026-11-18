# ledger-app

Manage the FinTUI ledger in `~/.fintui/data.json` — the same file the
`ledger-tui.sh` shell script uses. Do not hand-edit the JSON when these
commands can do the work.

## Read the ledger

```sh
ledger-app check --json
```

The JSON has `ok`, `data_file`, `accounts`, `pending`, `paid`, `to_receive`,
`to_pay`, `overdue`, `due_soon`, and `reminders` (each with `id`, `name`,
`remaining`, `dueDate`, `daysUntil`, `overdue`). Exit 0 means the file parsed;
exit 1 means it did not, with the reason on stderr.

## Export

```sh
ledger-app export --csv /path/to/ledger.csv --json
```

Columns are ID, Name, Total Amount, Amount Paid, Remaining, Due Date, Status,
Info. Exit 0 on success, 1 on failure.

## Open the window

```sh
ledger-app open
```

The window is the place to add records, log payments, revert or delete a
payment from a record's history, delete records, send WhatsApp reminders, turn
autosync on or off, and resolve Git conflicts. Those actions are deliberately
not available through the command line.

## Rules the data follows

- `amount` is positive when the person owes you and negative when you owe them.
- `amount_paid` rises when money is received (`type: "accept"`) and falls when
  it is given (`type: "give"`). `remaining = amount - amount_paid`.
- A pending record settles when the balance reaches zero.
- Reverting or deleting a payment removes that entry from `payments`, undoes
  its effect on `amount_paid`, and recalculates the record's status.
- Every change is saved to `~/.fintui/data.json` and, when autosync is on and
  a remote is configured, committed and pushed.
