import QtQuick
import QtQuick.Layouts
import "format.js" as Fmt
import "Style.js" as Style

// An amount in the ledger's currency, formatted for the current language.
Text {
    id: money

    property real amount: 0
    property bool signed: false
    property string symbol: ledger.currency
    property color positiveColor: theme.green
    property color negativeColor: theme.red

    font.pixelSize: Style.fs(14)

    color: !signed ? theme.foreground
         : amount > 0 ? positiveColor
         : amount < 0 ? negativeColor
         : theme.muted

    text: {
        var language = translator.language;
        var number = Number(amount) || 0;
        var sign = signed && number > 0 ? "+" : signed && number < 0 ? "−" : "";
        return sign + Fmt.money(Math.abs(number), symbol);
    }
}
