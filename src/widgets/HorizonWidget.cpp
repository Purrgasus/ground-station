#include "widgets/HorizonWidget.hpp"

#include <QPainter>
#include <QPainterPath>
#include <cmath>
#include <numbers>

#include "Theme.hpp"
#include "telemetry/Telemetry.hpp"

namespace {
constexpr qreal kVisiblePitchDeg =
    30; // pitch range from the center to the edge of the face
constexpr qreal kReadoutHeight = 44;
} // namespace

HorizonWidget::HorizonWidget(QWidget *parent) : QWidget(parent) {
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  setAttribute(Qt::WA_OpaquePaintEvent); // paints its whole rect; nothing
                                         // behind it needs repainting
}

void HorizonWidget::setAttitude(float rollDeg, float pitchDeg) {
  if (std::abs(rollDeg - roll_) < 0.05f && std::abs(pitchDeg - pitch_) < 0.05f)
    return;
  roll_ = rollDeg;
  pitch_ = pitchDeg;
  update();
}

void HorizonWidget::setDataAge(qint64 ageMs) {
  auto shown = [](qint64 age) {
    return age < 0 ? -1 : age < limits::kStaleMs ? -2 : age / 100;
  };
  const bool changed = shown(ageMs) != shown(ageMs_);
  ageMs_ = ageMs;
  if (changed)
    update();
}

void HorizonWidget::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.fillRect(rect(), theme::colors().base);
  p.setRenderHint(QPainter::Antialiasing);

  const qreal radius =
      std::min<qreal>(width(), height() - kReadoutHeight) / 2.0 - 2;
  p.translate(width() / 2.0, (height() - kReadoutHeight) / 2.0);

  drawWorld(p, radius);
  drawRollScale(p, radius);
  drawAircraft(p, radius);

  p.setPen(QPen(theme::separator(), 1.5));
  p.setBrush(Qt::NoBrush);
  p.drawEllipse(QPointF(0, 0), radius, radius);

  drawReadout(p, radius);
  if (ageMs_ < 0 || ageMs_ >= limits::kStaleMs)
    drawStale(p, radius);
}

void HorizonWidget::drawWorld(QPainter &p, qreal r) const {
  const qreal pxPerDeg = r / kVisiblePitchDeg;
  const qreal horizon =
      pitch_ * pxPerDeg; // how far below the center the horizon is
  p.save();
  p.rotate(-roll_);

  const QRectF face(-r, -r, 2 * r, 2 * r);
  QLinearGradient sky(0, horizon - r * 1.5, 0, horizon);
  const theme::HorizonColors colors = theme::horizon();
  sky.setColorAt(0, colors.skyHigh);
  sky.setColorAt(1, colors.sky);
  p.setPen(Qt::NoPen);
  p.setBrush(sky);
  p.drawEllipse(face);

  if (horizon < r) {
    const qreal half = horizon <= -r
                           ? 180.0
                           : std::acos(horizon / r) * 180.0 / std::numbers::pi;
    QLinearGradient ground(0, horizon, 0, horizon + r * 1.5);
    ground.setColorAt(0, colors.ground);
    ground.setColorAt(1, colors.groundLow);
    p.setBrush(ground);
    p.drawChord(face, qRound((-90 - half) * 16), qRound(2 * half * 16));
  }
  if (std::abs(horizon) < r) {
    const qreal halfWidth = std::sqrt(r * r - horizon * horizon);
    p.setPen(QPen(QColor(255, 255, 255, 230), 2));
    p.drawLine(QPointF(-halfWidth, horizon), QPointF(halfWidth, horizon));
  }

  constexpr qreal kLadderRangeDeg = 20, kFadeDeg = 5;
  p.translate(0, horizon);
  p.setFont(theme::numeric(10, QFont::DemiBold));
  for (int deg = -90; deg <= 90; deg += 5) {
    const qreal distance = std::abs(deg - pitch_);
    if (deg == 0 || distance > kLadderRangeDeg)
      continue;
    const qreal fade =
        std::min<qreal>(1.0, (kLadderRangeDeg - distance) / kFadeDeg);
    const bool major = deg % 10 == 0;
    const qreal y = -deg * pxPerDeg;
    const qreal half = r * (major ? 0.22 : 0.10);
    p.setPen(QPen(QColor(255, 255, 255, qRound((major ? 220 : 150) * fade)),
                  major ? 1.6 : 1.2));
    p.drawLine(QPointF(-half, y), QPointF(half, y));
    if (major) {
      const QString label = QString::number(std::abs(deg));
      p.drawText(QRectF(-half - 30, y - 8, 24, 16),
                 Qt::AlignRight | Qt::AlignVCenter, label);
      p.drawText(QRectF(half + 6, y - 8, 24, 16),
                 Qt::AlignLeft | Qt::AlignVCenter, label);
    }
  }
  p.restore();
}

void HorizonWidget::drawRollScale(QPainter &p, qreal r) const {
  const qreal arc = r * 0.86;
  p.setPen(QPen(QColor(255, 255, 255, 200), 1.5));
  p.setBrush(Qt::NoBrush);
  p.drawArc(QRectF(-arc, -arc, 2 * arc, 2 * arc), 30 * 16,
            120 * 16); // 60° either side of top

  for (int angle : {-60, -45, -30, -20, -10, 10, 20, 30, 45, 60}) {
    p.save();
    p.rotate(angle);
    const qreal length = angle % 30 == 0 ? 12 : 7;
    p.drawLine(QPointF(0, -arc), QPointF(0, -arc - length));
    p.restore();
  }

  p.setPen(Qt::NoPen);
  p.setBrush(QColor(255, 255, 255, 230));
  p.drawPolygon(QPolygonF(
      {QPointF(0, -arc - 1), QPointF(-7, -arc - 13), QPointF(7, -arc - 13)}));

  p.save();
  p.rotate(-roll_);
  p.setBrush(theme::horizon().aircraft);
  p.drawPolygon(QPolygonF(
      {QPointF(0, -arc + 1), QPointF(-7, -arc + 13), QPointF(7, -arc + 13)}));
  p.restore();
}

void HorizonWidget::drawAircraft(QPainter &p, qreal r) const {
  const qreal span = r * 0.42, inner = r * 0.14, drop = r * 0.06;
  QPainterPath wings;
  wings.moveTo(-span, 0);
  wings.lineTo(-inner, 0);
  wings.lineTo(-inner, drop);
  wings.moveTo(span, 0);
  wings.lineTo(inner, 0);
  wings.lineTo(inner, drop);

  p.strokePath(wings, QPen(QColor(0, 0, 0, 160), 7, Qt::SolidLine, Qt::RoundCap,
                           Qt::RoundJoin));
  const QColor symbol = theme::horizon().aircraft;
  p.strokePath(wings,
               QPen(symbol, 4, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));

  p.setPen(QPen(QColor(0, 0, 0, 160), 2));
  p.setBrush(symbol);
  p.drawEllipse(QPointF(0, 0), 5, 5);
}

void HorizonWidget::drawReadout(QPainter &p, qreal r) const {
  auto signedDegrees = [](float v) {
    return QString::asprintf("%+.1f°", v).replace('-', QChar(0x2212));
  };
  const QFont nameFont = theme::font(13),
              valueFont = theme::numeric(15, QFont::DemiBold);
  const QFontMetricsF nameMetrics(nameFont), valueMetrics(valueFont);
  const QString parts[][2] = {{"Roll", signedDegrees(roll_)},
                              {"Pitch", signedDegrees(pitch_)}};
  const qreal valueW =
      valueMetrics.horizontalAdvance("+000.0°"); // fixed width: no jitter
  const qreal gap = 6, between = 28;
  const qreal total = nameMetrics.horizontalAdvance("Roll") +
                      nameMetrics.horizontalAdvance("Pitch") +
                      2 * (gap + valueW) + between;
  qreal x = -total / 2;
  const qreal baseline = r + kReadoutHeight - 12;
  for (const auto &part : parts) {
    p.setFont(nameFont);
    p.setPen(theme::secondaryLabel());
    p.drawText(QPointF(x, baseline), part[0]);
    x += nameMetrics.horizontalAdvance(part[0]) + gap;
    p.setFont(valueFont);
    p.setPen(ageMs_ >= 0 && ageMs_ < limits::kStaleMs ? theme::label()
                                                      : theme::tertiaryLabel());
    p.drawText(QRectF(x, baseline - 16, valueW, 20),
               Qt::AlignLeft | Qt::AlignBottom, part[1]);
    x += valueW + between;
  }
}

void HorizonWidget::drawStale(QPainter &p, qreal r) const {
  p.setPen(Qt::NoPen);
  p.setBrush(theme::withAlpha(theme::colors().base, 200));
  p.drawEllipse(QPointF(0, 0), r, r);

  const bool never = ageMs_ < 0;
  const bool lost = ageMs_ >= limits::kLostMs;
  const theme::Level level = never  ? theme::Level::Off
                             : lost ? theme::Level::Crit
                                    : theme::Level::Warn;
  const QString title = never  ? "No Data"
                        : lost ? "Link Lost"
                               : "Telemetry Delayed";
  const QString detail =
      never ? "Connect to see the aircraft's attitude"
            : QString("Last update %1 s ago").arg(ageMs_ / 1000.0, 0, 'f', 1);

  p.setFont(theme::font(17, QFont::DemiBold));
  p.setPen(never ? theme::label() : theme::levelTextColor(level));
  p.drawText(QRectF(-r, -26, 2 * r, 24), Qt::AlignCenter, title);
  p.setFont(theme::font(12));
  p.setPen(theme::secondaryLabel());
  p.drawText(QRectF(-r, 2, 2 * r, 20), Qt::AlignCenter, detail);
}
