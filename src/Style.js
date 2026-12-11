// The window's type scale and theme-aware surface tint helpers.
function fs(base) {
    return Math.max(9, Math.round(base * settings.textScale));
}

function dp(base) {
    return Math.round(base * settings.textScale);
}

function tint(alpha) {
    return theme.isDark ? Qt.rgba(1, 1, 1, alpha) : Qt.rgba(0, 0, 0, alpha);
}

function borderTint(alpha) {
    return Qt.rgba(theme.foreground.r, theme.foreground.g, theme.foreground.b, alpha);
}
