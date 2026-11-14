#pragma once

#include <QColor>
#include <QFont>
#include <QPalette>

namespace theme {

struct Palette {
  QColor crust, mantle, base;
  QColor surface0, surface1, surface2;
  QColor overlay0, overlay1, overlay2;
  QColor subtext0, subtext1, text;
  QColor red, maroon, peach, yellow, green, teal, sky, sapphire, blue, lavender,
      mauve, pink;
};

enum class Appearance { System, Light, Dark };
void setAppearance(Appearance appearance);
Appearance appearance();

bool isDark();
const Palette &colors();

QColor label();
QColor secondaryLabel();
QColor tertiaryLabel();
QColor separator();
QColor fill();

enum class Level { Off, Ok, Info, Warn, Crit };
QColor levelColor(Level level);
QColor levelTextColor(Level level);

QFont font(qreal pointSize, QFont::Weight weight = QFont::Normal);
QFont numeric(qreal pointSize, QFont::Weight weight = QFont::Normal);

struct HorizonColors {
  QColor skyHigh, sky, ground, groundLow, aircraft;
};
HorizonColors horizon();

QColor withAlpha(QColor color, int alpha);
QColor mix(const QColor &a, const QColor &b,
           qreal t); // t = 0 gives a, 1 gives b

QPalette palette();

} // namespace theme
