#pragma once

#include <QColor>
#include <QObject>
#include <QString>

struct GamepadState {
  bool connected = false;
  float leftX = 0, leftY = 0;
  float rightX = 0, rightY = 0;
  float l2 = 0, r2 = 0;
  bool cross = false, circle = false, square = false, triangle = false;
  bool l1 = false, r1 = false;
};

class Gamepad : public QObject {
  Q_OBJECT
public:
  explicit Gamepad(QObject *parent = nullptr);
  ~Gamepad() override;

  GamepadState read() const;
  QString name() const;
  void setLight(const QColor &color);

signals:
  void connectionChanged(bool connected, const QString &name);

private:
  void *observers_[2] = {};
  QColor light_;
};
