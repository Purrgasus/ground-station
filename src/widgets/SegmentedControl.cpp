#include "widgets/SegmentedControl.hpp"

#include <QFocusEvent>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QPainter>
#include <algorithm>

#include "Theme.hpp"

namespace {
constexpr int kHeight = 28;
constexpr int kInset = 2; // gap between the track and the selected segment
} // namespace

SegmentedControl::SegmentedControl(const QStringList &labels, QWidget *parent)
    : QWidget(parent), labels_(labels) {
  setFocusPolicy(Qt::TabFocus);
  setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
  setFixedHeight(kHeight);

  slide_.setDuration(180);
  slide_.setEasingCurve(QEasingCurve::OutCubic);
  connect(&slide_, &QVariantAnimation::valueChanged, this,
          [this](const QVariant &value) {
            thumb_ = value.toReal();
            update();
          });
}

QSize SegmentedControl::sizeHint() const {
  const QFontMetrics fm(theme::font(13, QFont::Medium));
  int widest = 0;
  for (const QString &label : labels_)
    widest = std::max(widest, fm.horizontalAdvance(label));
  return {int(labels_.size()) * (widest + 28) + 2 * kInset, kHeight};
}

void SegmentedControl::setCurrentIndex(int index) {
  if (index == current_)
    return;
  const bool wasEmpty = current_ < 0;
  current_ = index;
  if (index < 0 || wasEmpty) {
    slide_.stop();
    thumb_ = index;
  } else {
    slide_.stop();
    slide_.setStartValue(thumb_);
    slide_.setEndValue(qreal(index));
    slide_.start();
  }
  update();
}

void SegmentedControl::choose(int index) {
  if (index < 0 || index >= labels_.size() || !isEnabled())
    return;
  setCurrentIndex(index);
  emit activated(index);
}

QRectF SegmentedControl::segmentRect(qreal index) const {
  const qreal w = (width() - 2.0 * kInset) / labels_.size();
  return QRectF(kInset + index * w, kInset, w, height() - 2.0 * kInset);
}

int SegmentedControl::segmentAt(const QPoint &pos) const {
  for (int i = 0; i < labels_.size(); ++i)
    if (segmentRect(i).contains(pos))
      return i;
  return -1;
}

void SegmentedControl::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  if (!isEnabled())
    p.setOpacity(0.45);

  const QRectF track = QRectF(rect()).adjusted(0.5, 0.5, -0.5, -0.5);
  p.setPen(Qt::NoPen);
  p.setBrush(theme::fill());
  p.drawRoundedRect(track, track.height() / 2, track.height() / 2);

  if (current_ >= 0) {
    const QRectF thumb = segmentRect(thumb_);
    const QColor raised =
        theme::isDark() ? theme::colors().surface2 : QColor(Qt::white);
    p.setBrush(
        theme::withAlpha(Qt::black, theme::isDark() ? 60 : 25)); // soft shadow
    p.drawRoundedRect(thumb.translated(0, 0.5), thumb.height() / 2,
                      thumb.height() / 2);
    p.setBrush(raised);
    p.drawRoundedRect(thumb, thumb.height() / 2, thumb.height() / 2);
  }

  for (int i = 0; i < labels_.size(); ++i) {
    const bool selected = i == current_;
    p.setFont(theme::font(13, selected ? QFont::DemiBold : QFont::Medium));
    p.setPen(selected ? theme::label() : theme::secondaryLabel());
    p.drawText(segmentRect(i), Qt::AlignCenter, labels_[i]);
  }

  if (hasFocus() && keyboardFocus_) {
    p.setOpacity(1);
    p.setPen(QPen(theme::withAlpha(theme::colors().blue, 150), 2));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(track.adjusted(1, 1, -1, -1), track.height() / 2 - 1,
                      track.height() / 2 - 1);
  }
}

void SegmentedControl::mousePressEvent(QMouseEvent *event) {
  pressed_ = segmentAt(event->position().toPoint());
}

void SegmentedControl::mouseReleaseEvent(QMouseEvent *event) {
  const int index = segmentAt(event->position().toPoint());
  if (index >= 0 && index == pressed_ && index != current_)
    choose(index);
  pressed_ = -1;
}

void SegmentedControl::keyPressEvent(QKeyEvent *event) {
  if (event->key() == Qt::Key_Left)
    choose(std::max(0, current_ - 1));
  else if (event->key() == Qt::Key_Right)
    choose(std::min(int(labels_.size()) - 1, current_ + 1));
  else
    QWidget::keyPressEvent(event);
}

void SegmentedControl::focusInEvent(QFocusEvent *event) {
  keyboardFocus_ = event->reason() == Qt::TabFocusReason ||
                   event->reason() == Qt::BacktabFocusReason;
  QWidget::focusInEvent(event);
}

void SegmentedControl::changeEvent(QEvent *event) {
  if (event->type() == QEvent::EnabledChange)
    update();
  QWidget::changeEvent(event);
}
