#pragma once

#include <QWidget>

class QPainter;

class HorizonWidget : public QWidget {
  Q_OBJECT
public:
  explicit HorizonWidget(QWidget *parent = nullptr);

  void setAttitude(float rollDeg, float pitchDeg);
  void setDataAge(qint64 ageMs); // -1 = no data yet

  QSize sizeHint() const override { return {340, 384}; }
  QSize minimumSizeHint() const override { return {240, 284}; }

protected:
  void paintEvent(QPaintEvent *event) override;

private:
  void drawWorld(QPainter &p, qreal radius) const;
  void drawRollScale(QPainter &p, qreal radius) const;
  void drawAircraft(QPainter &p, qreal radius) const;
  void drawReadout(QPainter &p, qreal radius) const;
  void drawStale(QPainter &p, qreal radius) const;

  float roll_ = 0;
  float pitch_ = 0;
  qint64 ageMs_ = -1;
};
