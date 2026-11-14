#pragma once

#include <QElapsedTimer>
#include <QPushButton>
#include <QTimer>
#include <optional>

#include "Theme.hpp"
#include "telemetry/Telemetry.hpp"

class QLabel;
class SegmentedControl;

class HoldButton : public QPushButton {
  Q_OBJECT
public:
  HoldButton(const QString &text, int holdMs, QWidget *parent = nullptr);

signals:
  void held();

protected:
  void paintEvent(QPaintEvent *event) override;

private:
  void tick();

  QTimer timer_;
  QElapsedTimer pressedFor_;
  int holdMs_;
  double progress_ = 0;
};

class CommandPanel : public QWidget {
  Q_OBJECT
public:
  explicit CommandPanel(QWidget *parent = nullptr);

  void setLinkLive(bool live);
  void setFlightState(std::optional<FlightState> state);
  void setCommandStatus(const QString &text, theme::Level level);
  void refreshColors();

signals:
  void armRequested();
  void disarmRequested();
  void modeRequested(FlightState mode);

private:
  void updateControls();

  HoldButton *armButton_;
  QPushButton *disarmButton_;
  SegmentedControl *mode_;
  QLabel *status_;
  theme::Level statusLevel_ = theme::Level::Off;
  bool live_ = false;
  std::optional<FlightState> state_;
};
