.pragma library

// Money formatting goes through the current Qt locale, so thousands
// separators and digits follow the language picked in Omarchy.
function money(value, symbol) {
    var number = Number(value);
    if (!isFinite(number))
        number = 0;
    var decimals = Math.abs(number - Math.round(number)) < 0.005 ? 0 : 2;
    return symbol + Number(number).toLocaleString(Qt.locale(), "f", decimals);
}

// Plain editable form, for prefilling a field with the stored value.
function plain(value) {
    var number = Number(value);
    if (!isFinite(number))
        return "";
    if (Math.abs(number - Math.round(number)) < 0.005)
        return String(Math.round(number));
    return number.toFixed(2);
}
