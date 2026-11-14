#pragma once

#include <QWidget>

#include "Theme.hpp"

class QComboBox;
class QLabel;
class QPushButton;
class SegmentedControl;

class Toolbar : public QWidget {
  Q_OBJECT
public:
  static constexpr const char *kSimulatorPort = "Simulator";

  explicit Toolbar(QWidget *parent = nullptr);

  void setConnected(bool connected);
  void setPage(int index);
  void setSubtitle(const QString &text, theme::Level level);
  void setRecording(bool recording, qint64 elapsedMs = 0);
  void refreshColors();

signals:
  void connectRequested(const QString &portName);
  void disconnectRequested();
  void recordToggled(bool record);
  void pageRequested(int index);

private:
  void refreshPorts();

  QLabel *subtitle_;
  SegmentedControl *pages_;
  QComboBox *portCombo_;
  QPushButton *connectButton_;
  QPushButton *recordButton_;
  theme::Level subtitleLevel_ = theme::Level::Off;
  bool connected_ = false;
};
