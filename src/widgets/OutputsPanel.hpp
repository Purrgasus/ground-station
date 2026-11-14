#pragma once

#include <QWidget>
#include <array>
#include <cstdint>

class OutputsPanel : public QWidget {
  Q_OBJECT
public:
  explicit OutputsPanel(QWidget *parent = nullptr);

  void setOutputs(uint16_t elevator, uint16_t aileronL, uint16_t aileronR,
                  uint16_t rudder, uint16_t throttle);
  void setActive(bool active);

  QSize sizeHint() const override { return {360, 150}; }
  QSize minimumSizeHint() const override { return {260, 150}; }

protected:
  void paintEvent(QPaintEvent *event) override;

private:
  struct Channel {
    const char *name;
    uint16_t us;
    bool centered;
  };

  std::array<Channel, 5> channels_{{
      {"Elevator", 1500, true},
      {"Aileron L", 1500, true},
      {"Aileron R", 1500, true},
      {"Rudder", 1500, true},
      {"Throttle", 1000, false},
  }};
  bool active_ = false;
};
