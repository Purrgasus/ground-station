#include "widgets/OutputsPanel.hpp"

#include <QPainter>
#include <algorithm>

#include "Theme.hpp"

OutputsPanel::OutputsPanel(QWidget *parent) : QWidget(parent) {
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
  setAttribute(Qt::WA_OpaquePaintEvent);
  setFixedHeight(sizeHint().height());
}

void OutputsPanel::setOutputs(uint16_t elevator, uint16_t aileronL,
                              uint16_t aileronR, uint16_t rudder,
                              uint16_t throttle) {
  const uint16_t values[] = {elevator, aileronL, aileronR, rudder, throttle};
  bool changed = false;
  for (std::size_t i = 0; i < channels_.size(); ++i) {
    changed |= channels_[i].us != values[i];
    channels_[i].us = values[i];
  }
  if (changed)
    update();
}

void OutputsPanel::setActive(bool active) {
  if (active == active_)
    return;
  active_ = active;
  update();
}

void OutputsPanel::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.fillRect(rect(), theme::colors().base);
  p.setRenderHint(QPainter::Antialiasing);

  const qreal rowHeight = height() / qreal(channels_.size());
  const qreal nameWidth = 84, valueWidth = 72;
  const qreal barLeft = nameWidth, barRight = width() - valueWidth;
  const theme::Palette &c = theme::colors();

  for (std::size_t i = 0; i < channels_.size(); ++i) {
    const Channel &ch = channels_[i];
    const qreal top = i * rowHeight, mid = top + rowHeight / 2;

    p.setFont(theme::font(12));
    p.setPen(theme::secondaryLabel());
    p.drawText(QRectF(0, top, nameWidth, rowHeight),
               Qt::AlignLeft | Qt::AlignVCenter, ch.name);

    const QRectF track(barLeft, mid - 3, barRight - barLeft, 6);
    p.setPen(Qt::NoPen);
    p.setBrush(theme::fill());
    p.drawRoundedRect(track, 3, 3);

    const double fraction = std::clamp((ch.us - 1000) / 1000.0, 0.0, 1.0);
    const qreal valueX = track.left() + fraction * track.width();
    p.setBrush(!active_ ? c.overlay0 : ch.centered ? c.blue : c.yellow);
    if (ch.centered) {
      const qreal centerX = track.center().x();
      p.drawRoundedRect(QRectF(std::min(centerX, valueX), track.top(),
                               std::abs(valueX - centerX), track.height()),
                        3, 3);
      p.setBrush(theme::tertiaryLabel());
      p.drawRect(QRectF(centerX - 0.5, mid - 6, 1, 12));
    } else {
      p.drawRoundedRect(QRectF(track.left(), track.top(), valueX - track.left(),
                               track.height()),
                        3, 3);
    }

    p.setFont(theme::numeric(12, QFont::Medium));
    p.setPen(active_ ? theme::label() : theme::tertiaryLabel());
    p.drawText(QRectF(barRight, top, valueWidth, rowHeight),
               Qt::AlignRight | Qt::AlignVCenter, QString("%1 µs").arg(ch.us));
  }
}
