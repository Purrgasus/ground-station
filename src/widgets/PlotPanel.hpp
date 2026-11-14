#pragma once

#include <QColor>
#include <QPixmap>
#include <QWidget>
#include <deque>
#include <functional>
#include <vector>

class PlotPanel : public QWidget {
  Q_OBJECT
public:
  PlotPanel(const QString &title, const QString &unit,
            QWidget *parent = nullptr);

  using ColorRole = std::function<QColor()>;

  int addSeries(const QString &name, ColorRole color,
                Qt::PenStyle style = Qt::SolidLine);
  void addReferenceLine(double value, ColorRole color, const QString &label);
  void setYRange(double min,
                 double max); // always visible; grows to fit the data
  void setWindowSeconds(int seconds);
  void setPaused(bool paused);

  void append(int series, qint64 timeMs, double value); // NaN leaves a gap
  void clear();

  void tick();

  QSize minimumSizeHint() const override { return {320, 140}; }

protected:
  void paintEvent(QPaintEvent *event) override;

private:
  struct Point {
    qint64 t;
    double v;
  };
  struct Series {
    QString name;
    ColorRole color;
    Qt::PenStyle style;
    std::deque<Point> points;
  };
  struct ReferenceLine {
    double value;
    ColorRole color;
    QString label;
  };

  struct BackgroundKey {
    QSize size;
    qreal dpr = 0;
    double lo = 0, hi = 0;
    int windowSeconds = 0;
    bool dark = false;
    bool operator==(const BackgroundKey &) const = default;
  };

  qint64 nowMs() const;
  QRectF plotRect() const;
  void drawBackground(QPainter &p, const QRectF &plot, double lo, double hi,
                      double step);
  void drawLegend(QPainter &p, qreal minX, qint64 now) const;

  QString title_;
  QString unit_;
  std::vector<Series> series_;
  std::vector<ReferenceLine> references_;
  double minY_ = -1;
  double maxY_ = 1;
  int windowSeconds_ = 30;
  bool paused_ = false;
  qint64 pausedAtMs_ = 0;

  QPixmap background_;
  BackgroundKey backgroundKey_;
  qreal legendMinX_ = 0;
  qreal titleEndX_ = 0;
  qint64 lastPaintMs_ = 0;
};
