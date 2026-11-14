#include "widgets/AlertBanner.hpp"

#include <QPainter>
#include <QPainterPath>

AlertBanner::AlertBanner(QWidget *parent) : QWidget(parent) {
  setFixedHeight(40);
  hide();
}

void AlertBanner::showAlert(theme::Level level, const QString &title,
                            const QString &detail) {
  if (isVisible() && level == level_ && title == title_ && detail == detail_)
    return;
  level_ = level;
  title_ = title;
  detail_ = detail;
  show();
  update();
}

void AlertBanner::clear() { hide(); }

void AlertBanner::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);

  const QColor color = theme::levelColor(level_);
  const QRectF box = QRectF(rect()).adjusted(0, 4, 0, -4);
  p.setPen(Qt::NoPen);
  p.setBrush(theme::withAlpha(color, theme::isDark() ? 40 : 34));
  p.drawRoundedRect(box, 8, 8);

  // Warning triangle with an exclamation mark, like the SF Symbol
  const qreal s = 14, x = box.left() + 12, cy = box.center().y();
  QPainterPath triangle;
  triangle.moveTo(x + s / 2, cy - s / 2);
  triangle.lineTo(x + s, cy + s / 2 - 1);
  triangle.lineTo(x, cy + s / 2 - 1);
  triangle.closeSubpath();
  p.setBrush(color);
  p.drawPath(triangle);
  p.setPen(QPen(theme::colors().base, 1.6, Qt::SolidLine, Qt::RoundCap));
  p.drawLine(QPointF(x + s / 2, cy - 2), QPointF(x + s / 2, cy + 2));
  p.drawPoint(QPointF(x + s / 2, cy + 4.5));

  p.setFont(theme::font(13, QFont::DemiBold));
  p.setPen(theme::levelTextColor(level_));
  const qreal textX = x + s + 10;
  p.drawText(QRectF(textX, box.top(), box.width(), box.height()),
             Qt::AlignLeft | Qt::AlignVCenter, title_);
  if (!detail_.isEmpty()) {
    const qreal titleW = QFontMetricsF(p.font()).horizontalAdvance(title_);
    p.setFont(theme::font(13));
    p.setPen(theme::secondaryLabel());
    p.drawText(QRectF(textX + titleW + 8, box.top(), box.width(), box.height()),
               Qt::AlignLeft | Qt::AlignVCenter, detail_);
  }
}
