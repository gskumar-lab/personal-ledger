// The window's type scale. Every font size goes through fs() and every fixed
// row height through dp(), both multiplied by the text-size preference, so the
// whole UI grows together and text never clips its container.
function fs(base) {
    return Math.max(9, Math.round(base * settings.textScale));
}

function dp(base) {
    return Math.round(base * settings.textScale);
}
