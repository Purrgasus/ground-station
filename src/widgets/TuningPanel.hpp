#pragma once

#include <QWidget>
#include <array>

#include "Theme.hpp"
#include "telemetry/Telemetry.hpp"

class QCheckBox;
class QDoubleSpinBox;
class QLabel;
class QPushButton;

class TuningPanel : public QWidget {
  Q_OBJECT
public:
  explicit TuningPanel(QWidget *parent = nullptr);

  void setReportedGains(const PidGains &gains);
  void setLinkLive(bool live);
  void setReportedReverse(uint8_t reverse);
  void revertReverse();
  void refreshColors();

signals:
  void applyRequested(const PidGains &gains);
  void saveRequested();
  void reverseRequested(uint8_t reverse);

private:
  PidGains edited() const;
  bool isDirty() const;
  void updateState();

  std::array<QDoubleSpinBox *, 6> spins_; // pitch P I D, roll P I D
  QList<QLabel *> headings_;
  QPushButton *applyButton_;
  QPushButton *revertButton_;
  QPushButton *saveButton_;
  QLabel *status_;
  std::array<QCheckBox *, 4> reverse_;
  uint8_t reportedReverse_ = 0;
  bool haveReverse_ = false;
  theme::Level statusLevel_ = theme::Level::Off;
  PidGains reported_;
  bool haveReported_ = false;
  bool live_ = false;
};
