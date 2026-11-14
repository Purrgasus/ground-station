#include "widgets/PlotPanel.hpp"

#include <QPainter>
#include <algorithm>
#include <cmath>
#include <limits>

#include "Theme.hpp"
#include "telemetry/Telemetry.hpp"

namespace {

constexpr qint64 kHistoryMs = 120'000;
constexpr qint64 kGapMs = 400;

// Rounds a raw tick spacing to 1, 2 or 5 × 10^n
double niceStep(double raw) {
  if (raw <= 0)
    return 1;
  const double magnitude = std::pow(10.0, std::floor(std::log10(raw)));
  const double f = raw / magnitude;
  return (f < 1.5 ? 1 : f < 3 ? 2 : f < 7 ? 5 : 10) * magnitude;
}

QString formatTick(double value, double step) {
  if (std::abs(value) < step * 1e-6)
    value = 0; // avoid "-0"
  const int decimals = step >= 1 ? 0 : step >= 0.1 ? 1 : 2;
  return QString::number(value, 'f', decimals);
}

} // namespace

PlotPanel::PlotPanel(const QString &title, const QString &unit, QWidget *parent)
    : QWidget(parent), title_(title), unit_(unit) {
  setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Expanding);
  setAttribute(Qt::WA_OpaquePaintEvent); // paints its whole rect; nothing
                                         // behind it needs repainting
}

int PlotPanel::addSeries(const QString &name, ColorRole color,
                         Qt::PenStyle style) {
  series_.push_back({name, std::move(color), style, {}});
  return static_cast<int>(series_.size()) - 1;
}

void PlotPanel::addReferenceLine(double value, ColorRole color,
                                 const QString &label) {
  references_.push_back({value, std::move(color), label});
}

void PlotPanel::setYRange(double min, double max) {
  minY_ = min;
  maxY_ = max;
}

void PlotPanel::setWindowSeconds(int seconds) {
  windowSeconds_ = std::max(1, seconds);
  update();
}

void PlotPanel::setPaused(bool paused) {
  paused_ = paused;
  pausedAtMs_ = monotonicMs();
  update();
}

void PlotPanel::append(int series, qint64 timeMs, double value) {
  auto &points = series_.at(series).points;
  points.push_back({timeMs, value});
  while (timeMs - points.front().t > kHistoryMs)
    points.pop_front();
}

void PlotPanel::clear() {
  for (auto &s : series_)
    s.points.clear();
  update();
}

qint64 PlotPanel::nowMs() const {
  return paused_ ? pausedAtMs_ : monotonicMs();
}

QRectF PlotPanel::plotRect() const {
  return QRectF(0, 32, width() - 40, height() - 32 - 22);
}

void PlotPanel::tick() {
  if (paused_ || !isVisible())
    return;
  const double scrolledPx = double(monotonicMs() - lastPaintMs_) /
                            (windowSeconds_ * 1000.0) * plotRect().width();
  if (scrolledPx >= 1.0)
    update();
}

void PlotPanel::paintEvent(QPaintEvent *) {
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);

  const qint64 now = nowMs();
  lastPaintMs_ = monotonicMs();
  const qint64 windowMs = windowSeconds_ * 1000LL;
  const qint64 start = now - windowMs;
  auto firstVisible = [start](const std::deque<Point> &points) {
    return std::lower_bound(points.begin(), points.end(), start,
                            [](const Point &pt, qint64 t) { return pt.t < t; });
  };

  double lo = minY_, hi = maxY_;
  bool hasData = false;
  for (const auto &s : series_) {
    for (auto it = firstVisible(s.points); it != s.points.end(); ++it) {
      if (std::isnan(it->v) || it->t > now)
        continue;
      lo = std::min(lo, it->v);
      hi = std::max(hi, it->v);
      hasData = true;
    }
  }
  const double step = niceStep((hi - lo) / 4.0);
  lo = std::floor(lo / step) * step;
  hi = std::ceil(hi / step) * step;

  const QRectF plot = plotRect();
  const BackgroundKey key{size(), devicePixelRatioF(), lo,
                          hi,     windowSeconds_,      theme::isDark()};
  if (background_.isNull() || key != backgroundKey_) {
    background_ = QPixmap(size() * key.dpr);
    background_.setDevicePixelRatio(key.dpr);
    background_.fill(theme::colors().base);
    QPainter bp(&background_);
    bp.setRenderHint(QPainter::Antialiasing);
    drawBackground(bp, plot, lo, hi, step);
    backgroundKey_ = key;
  }
  p.drawPixmap(0, 0, background_);
  drawLegend(p, legendMinX_, now);

  if (plot.width() < 40 || plot.height() < 30)
    return;

  auto xOf = [&](qint64 t) {
    return plot.left() + double(t - start) / windowMs * plot.width();
  };
  auto yOf = [&](double v) {
    return plot.bottom() - (v - lo) / (hi - lo) * plot.height();
  };

  p.save();
  p.setClipRect(plot.adjusted(-1, -2, 1, 2));
  constexpr int kNoColumn = std::numeric_limits<int>::min();
  QPolygonF line;
  QList<QLineF> spreads;
  for (const auto &s : series_) {
    const QColor color = s.color();
    const QPen pen(color, 2, s.style, Qt::FlatCap, Qt::BevelJoin);
    p.setPen(pen);
    line.clear();
    spreads.clear();

    int column = kNoColumn;
    double low = 0, high = 0;
    qint64 prevT = 0;

    auto flushColumn = [&] {
      if (column == kNoColumn)
        return;
      const double x = column + 0.5, yLow = yOf(low), yHigh = yOf(high);
      line << QPointF(x, (yLow + yHigh) / 2);
      if (yLow - yHigh > 1.0)
        spreads << QLineF(x, yLow, x, yHigh);
      column = kNoColumn;
    };
    auto flushLine = [&] {
      flushColumn();
      if (line.size() > 1)
        p.drawPolyline(line);
      line.clear();
    };

    auto it = firstVisible(s.points);
    if (it != s.points.begin())
      --it; // one point left of the window, so the line reaches the edge
    for (; it != s.points.end(); ++it) {
      if (std::isnan(it->v)) {
        flushLine();
        continue;
      }
      const bool pending = !line.isEmpty() || column != kNoColumn;
      if (pending && it->t - prevT > kGapMs)
        flushLine();
      prevT = it->t;

      const int x = static_cast<int>(std::floor(xOf(it->t)));
      if (x != column) {
        flushColumn();
        column = x;
        low = high = it->v;
      } else {
        low = std::min(low, it->v);
        high = std::max(high, it->v);
      }
    }
    flushLine();

    if (!spreads.isEmpty()) {
      p.setPen(QPen(color, 1.2, Qt::SolidLine, Qt::FlatCap));
      p.drawLines(spreads);
    }
  }
  p.restore();

  if (!hasData) {
    const QString text = "No data yet";
    p.setFont(theme::font(13));
    const QSizeF size = QFontMetricsF(p.font()).size(0, text) + QSizeF(24, 8);
    const QRectF chip(
        plot.center() - QPointF(size.width() / 2, size.height() / 2), size);
    p.fillRect(chip, theme::colors().base);
    p.setPen(theme::tertiaryLabel());
    p.drawText(chip, Qt::AlignCenter, text);
  }

  if (paused_) {
    p.setFont(theme::font(13, QFont::Medium));
    p.setPen(theme::levelTextColor(theme::Level::Warn));
    p.drawText(QPointF(titleEndX_ + 10, 18), "Paused");
  }
}

void PlotPanel::drawBackground(QPainter &p, const QRectF &plot, double lo,
                               double hi, double step) {
  p.setFont(theme::font(13, QFont::DemiBold));
  p.setPen(theme::label());
  p.drawText(QPointF(0, 18), title_);
  qreal x = QFontMetricsF(p.font()).horizontalAdvance(title_);
  if (!unit_.isEmpty()) {
    p.setFont(theme::font(13));
    p.setPen(theme::secondaryLabel());
    p.drawText(QPointF(x + 6, 18), unit_);
    x += 6 + QFontMetricsF(p.font()).horizontalAdvance(unit_);
  }
  titleEndX_ = x;
  legendMinX_ = x + 80;

  if (plot.width() < 40 || plot.height() < 30)
    return;
  auto yOf = [&](double v) {
    return plot.bottom() - (v - lo) / (hi - lo) * plot.height();
  };
  const theme::Palette &c = theme::colors();

  p.setFont(theme::numeric(10));
  for (double v = lo; v <= hi + step * 0.5; v += step) {
    const double y = std::round(yOf(v)) + 0.5;
    const bool zero = std::abs(v) < step * 1e-6;
    p.setPen(QPen(zero ? c.surface2 : theme::separator(), 1));
    p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    p.setPen(theme::tertiaryLabel());
    p.drawText(QRectF(plot.right() + 8, y - 8, width() - plot.right() - 8, 16),
               Qt::AlignLeft | Qt::AlignVCenter, formatTick(v, step));
  }

  const int tickSeconds = windowSeconds_ <= 15   ? 5
                          : windowSeconds_ <= 30 ? 10
                          : windowSeconds_ <= 60 ? 15
                                                 : 30;
  for (int s = 0; s <= windowSeconds_; s += tickSeconds) {
    const double tx = plot.right() - double(s) / windowSeconds_ * plot.width();
    if (s > 0 && s < windowSeconds_) {
      p.setPen(QPen(theme::withAlpha(theme::separator(), 140), 1));
      p.drawLine(QPointF(std::round(tx) + 0.5, plot.top()),
                 QPointF(std::round(tx) + 0.5, plot.bottom()));
    }
    p.setPen(theme::tertiaryLabel());
    const QString label = s == 0 ? "now" : QString("−%1 s").arg(s);
    const Qt::Alignment align = s == 0                ? Qt::AlignRight
                                : s == windowSeconds_ ? Qt::AlignLeft
                                                      : Qt::AlignHCenter;
    const QRectF box = s == 0 ? QRectF(tx - 60, plot.bottom() + 5, 60, 16)
                       : s == windowSeconds_
                           ? QRectF(tx, plot.bottom() + 5, 60, 16)
                           : QRectF(tx - 30, plot.bottom() + 5, 60, 16);
    p.drawText(box, align | Qt::AlignTop, label);
  }

  p.setFont(theme::font(11, QFont::Medium));
  for (const auto &ref : references_) {
    if (ref.value < lo || ref.value > hi)
      continue;
    const double y = std::round(yOf(ref.value)) + 0.5;
    const QColor color = ref.color();
    p.setPen(QPen(theme::withAlpha(color, 190), 1, Qt::DashLine));
    p.drawLine(QPointF(plot.left(), y), QPointF(plot.right(), y));
    p.setPen(color);
    p.drawText(QRectF(plot.left() + 2, y - 17, plot.width(), 15),
               Qt::AlignLeft | Qt::AlignBottom, ref.label);
  }
}

void PlotPanel::drawLegend(QPainter &p, qreal minX, qint64 now) const {
  const QFont nameFont = theme::font(12);
  const QFont valueFont = theme::numeric(12, QFont::DemiBold);
  const QFontMetricsF nameMetrics(nameFont), valueMetrics(valueFont);
  const qreal baseline = 18;
  qreal x = width();

  for (auto s = series_.rbegin(); s != series_.rend(); ++s) {
    QString value = "–";
    if (!s->points.empty() &&
        now - s->points.back().t < windowSeconds_ * 1000LL &&
        !std::isnan(s->points.back().v))
      value = QString::number(s->points.back().v, 'f', 1)
                  .replace('-', QChar(0x2212));

    const qreal valueW = std::max(valueMetrics.horizontalAdvance(value),
                                  valueMetrics.horizontalAdvance("−00.0"));
    const qreal nameW = nameMetrics.horizontalAdvance(s->name);
    const qreal total = 12 + 6 + nameW + 6 + valueW;
    if (x - total < minX)
      break;

    p.setFont(valueFont);
    p.setPen(theme::label());
    p.drawText(QRectF(x - valueW, baseline - 14, valueW, 18),
               Qt::AlignRight | Qt::AlignVCenter, value);
    x -= valueW + 6;

    p.setFont(nameFont);
    p.setPen(theme::secondaryLabel());
    p.drawText(QPointF(x - nameW, baseline), s->name);
    x -= nameW + 6;

    p.setPen(QPen(s->color(), 2, s->style, Qt::RoundCap));
    p.drawLine(QPointF(x - 12, baseline - 4.5), QPointF(x, baseline - 4.5));
    x -= 12 + 18;
  }
}
