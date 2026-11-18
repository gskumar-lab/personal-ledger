#pragma once

#include <QStringList>

// Commands that work without a display: check, export, skill install. They
// take --json, print errors on stderr, and exit 0 or 1 so an agent can drive
// the same ledger the window does.
int runCli(const QStringList &arguments);
