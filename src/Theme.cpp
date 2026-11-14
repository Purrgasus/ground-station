#include "Theme.hpp"

#include <QApplication>
#include <QStyle>
#include <QStyleHints>

namespace theme {

namespace {

QColor hex(QRgb rgb) { return QColor::fromRgb(rgb); }

// https://catppuccin.com/palette
const Palette kFrappe{
    hex(0x232634), hex(0x292c3c), hex(0x303446), // crust mantle base
    hex(0x414559), hex(0x51576d), hex(0x626880), // surface 0-2
    hex(0x737994), hex(0x838ba7), hex(0x949cbb), // overlay 0-2
    hex(0xa5adce), hex(0xb5bfe2), hex(0xc6d0f5), // subtext 0-1, text
    hex(0xe78284), hex(0xea999c), hex(0xef9f76),
    hex(0xe5c890), // red maroon peach yellow
    hex(0xa6d189), hex(0x81c8be), hex(0x99d1db),
    hex(0x85c1dc), // green teal sky sapphire
    hex(0x8caaee), hex(0xbabbf1), hex(0xca9ee6),
    hex(0xf4b8e4), // blue lavender mauve pink
};

const Palette kLatte{
    hex(0xdce0e8), hex(0xe6e9ef), hex(0xeff1f5), hex(0xccd0da), hex(0xbcc0cc),
    hex(0xacb0be), hex(0x9ca0b0), hex(0x8c8fa1), hex(0x7c7f93), hex(0x6c6f85),
    hex(0x5c5f77), hex(0x4c4f69), hex(0xd20f39), hex(0xe64553), hex(0xfe640b),
    hex(0xdf8e1d), hex(0x40a02b), hex(0x179299), hex(0x04a5e5), hex(0x209fb5),
    hex(0x1e66f5), hex(0x7287fd), hex(0x8839ef), hex(0xea76cb),
};

Appearance currentAppearance = Appearance::System;

} // namespace

void setAppearance(Appearance appearance) {
  currentAppearance = appearance;
  // On macOS this also switches the native controls (NSApp.appearance)
  const Qt::ColorScheme scheme =
      appearance == Appearance::Light  ? Qt::ColorScheme::Light
      : appearance == Appearance::Dark ? Qt::ColorScheme::Dark
                                       : Qt::ColorScheme::Unknown;
  QGuiApplication::styleHints()->setColorScheme(scheme);
}

Appearance appearance() { return currentAppearance; }

bool isDark() {
  if (currentAppearance != Appearance::System)
    return currentAppearance == Appearance::Dark;
  return QGuiApplication::styleHints()->colorScheme() == Qt::ColorScheme::Dark;
}

const Palette &colors() { return isDark() ? kFrappe : kLatte; }

QColor label() { return colors().text; }
QColor secondaryLabel() {
  return isDark() ? colors().subtext0 : colors().subtext1;
}
QColor tertiaryLabel() {
  return isDark() ? colors().overlay2 : colors().subtext0;
}
QColor separator() { return colors().surface0; }
QColor fill() { return isDark() ? colors().surface0 : colors().crust; }

QColor levelColor(Level level) {
  const Palette &c = colors();
  switch (level) {
  case Level::Ok:
    return c.green;
  case Level::Info:
    return c.blue;
  case Level::Warn:
    return c.peach;
  case Level::Crit:
    return c.red;
  case Level::Off:
    break;
  }
  return c.overlay1;
}

QColor levelTextColor(Level level) {
  if (level == Level::Off)
    return secondaryLabel();
  const QColor color = levelColor(level);
  // Latte's green and peach are too light for small text on the light base
  return isDark() || level == Level::Crit ? color
                                          : mix(color, colors().text, 0.35);
}

QFont font(qreal pointSize, QFont::Weight weight) {
  QFont f = QApplication::font();
  f.setPointSizeF(pointSize);
  f.setWeight(weight);
  return f;
}

QFont numeric(qreal pointSize, QFont::Weight weight) {
  QFont f = font(pointSize, weight);
  f.setFeature(QFont::Tag("tnum"), 1);
  return f;
}

HorizonColors horizon() {
  if (isDark())
    return {hex(0x2c3e66), hex(0x4c6aa3), hex(0x6e5040), hex(0x45332b),
            kFrappe.yellow};
  return {hex(0x3f6fd1), hex(0x86a9ec), hex(0xb5835a), hex(0x8c5f3d),
          kLatte.yellow};
}

QColor withAlpha(QColor color, int alpha) {
  color.setAlpha(alpha);
  return color;
}

QColor mix(const QColor &a, const QColor &b, qreal t) {
  return QColor::fromRgbF(a.redF() + (b.redF() - a.redF()) * t,
                          a.greenF() + (b.greenF() - a.greenF()) * t,
                          a.blueF() + (b.blueF() - a.blueF()) * t);
}

QPalette palette() {
  QPalette p = QApplication::style()->standardPalette();
  const Palette &c = colors();
  p.setColor(QPalette::Window, c.base);
  p.setColor(QPalette::WindowText, c.text);
  p.setColor(QPalette::Text, c.text);
  p.setColor(QPalette::PlaceholderText, tertiaryLabel());
  p.setColor(QPalette::Highlight, c.blue);
  p.setColor(QPalette::Accent, c.blue);
  p.setColor(QPalette::ToolTipBase, c.mantle);
  p.setColor(QPalette::ToolTipText, c.text);
  for (auto role : {QPalette::WindowText, QPalette::Text})
    p.setColor(QPalette::Disabled, role, tertiaryLabel());
  return p;
}

} // namespace theme
