#include "widgets/ReadoutList.hpp"

#include <QPainter>

namespace {
constexpr int kRowHeight = 24;
constexpr int kSectionHeight = 34; // includes the space above the header
constexpr int kFirstSectionHeight = 22;
constexpr qreal kDot = 7;
} // namespace

ReadoutList::ReadoutList(QWidget *parent) : QWidget(parent) {
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
}

void ReadoutList::addSection(const QString &title) {
  rows_.push_back({true, title});
  setFixedHeight(sizeHint().height());
}

int ReadoutList::addRow(const QString &label) {
  rows_.push_back({false, label});
  setFixedHeight(sizeHint().height());
  return int(rows_.size()) - 1;
}

void ReadoutList::setValue(int row, const QString &value, theme::Level level,
                           bool dot) {
  Row &r = rows_.at(row);
  if (r.value == value && r.level == level && r.dot == dot)
    return;
  r.value = value;
  r.level = level;
  r.dot = dot;
  update();
}

QSize ReadoutList::sizeHint() const {
  int h = 0;
  for (std::size_t i = 0; i < rows_.size(); ++i)
    h += rows_[i].section ? (i == 0 ? kFirstSectionHeight : kSectionHeight)
                          : kRowHeight;
  return {200, h};
}

void ReadoutList::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);

  const QFont sectionFont = theme::font(11, QFont::DemiBold);
  const QFont labelFont = theme::font(13);
  const QFont valueFont = theme::numeric(13, QFont::Medium);
  const QFontMetricsF valueMetrics(valueFont);

  qreal y = 0;
  for (std::size_t i = 0; i < rows_.size(); ++i) {
    const Row &r = rows_[i];
    if (r.section) {
      const qreal h = i == 0 ? kFirstSectionHeight : kSectionHeight;
      p.setFont(sectionFont);
      p.setPen(theme::secondaryLabel());
      p.drawText(QRectF(0, y, width(), h - 4), Qt::AlignLeft | Qt::AlignBottom,
                 r.label);
      y += h;
      continue;
    }

    const QRectF line(0, y, width(), kRowHeight);
    p.setFont(labelFont);
    p.setPen(theme::secondaryLabel());
    p.drawText(line, Qt::AlignLeft | Qt::AlignVCenter, r.label);

    const bool attention =
        r.level == theme::Level::Warn || r.level == theme::Level::Crit;
    p.setFont(valueFont);
    p.setPen(attention ? theme::levelTextColor(r.level) : theme::label());
    p.drawText(line, Qt::AlignRight | Qt::AlignVCenter, r.value);

    if (r.dot) {
      const qreal x =
          width() - valueMetrics.horizontalAdvance(r.value) - 8 - kDot;
      p.setPen(Qt::NoPen);
      p.setBrush(theme::levelColor(r.level));
      p.drawEllipse(QRectF(x, line.center().y() - kDot / 2, kDot, kDot));
    }
    y += kRowHeight;
  }
}
