#include "widgets/TuningPanel.hpp"

#include <QCheckBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLocale>
#include <QPushButton>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <cmath>

TuningPanel::TuningPanel(QWidget *parent) : QWidget(parent) {
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(8);

  const char *terms[] = {"Proportional", "Integral", "Derivative"};
  const char *help[] = {
      "How hard it pushes back towards the target",
      "Removes a steady offset, e.g. from bad trim",
      "Damps overshoot and wobble",
  };

  auto addAxis = [&](const QString &name, int first) {
    auto *heading = new QLabel(name, this);
    heading->setFont(theme::font(13, QFont::DemiBold));
    layout->addWidget(heading);

    auto *grid = new QGridLayout;
    grid->setHorizontalSpacing(12);
    grid->setVerticalSpacing(6);
    for (int i = 0; i < 3; ++i) {
      auto *label = new QLabel(terms[i], this);
      label->setFont(theme::font(13));
      label->setToolTip(help[i]);
      headings_.append(label);
      auto *spin = new QDoubleSpinBox(this);
      spin->setRange(0, 20);
      spin->setDecimals(3);
      spin->setSingleStep(0.05);
      spin->setFont(theme::numeric(13));
      spin->setLocale(QLocale::c());  // "2.000", not "2,000" on comma-decimal systems
      spin->setAlignment(Qt::AlignRight);
      spin->setToolTip(help[i]);
      spins_[first + i] = spin;
      grid->addWidget(label, i, 0);
      grid->addWidget(spin, i, 1);
      connect(spin, &QDoubleSpinBox::valueChanged, this, &TuningPanel::updateState);
    }
    grid->setColumnStretch(0, 1);
    layout->addLayout(grid);
    layout->addSpacing(14);
  };
  addAxis("Pitch", 0);
  addAxis("Roll", 3);

  revertButton_ = new QPushButton("Revert", this);
  revertButton_->setToolTip("Discard edits and show the aircraft's gains again");
  applyButton_ = new QPushButton("Apply", this);
  applyButton_->setDefault(true);
  applyButton_->setToolTip("Send the gains to the aircraft (until it reboots)");
  auto *row = new QHBoxLayout;
  row->setSpacing(8);
  row->addWidget(revertButton_, 1);
  row->addWidget(applyButton_, 1);
  layout->addLayout(row);

  saveButton_ = new QPushButton("Save to Flash", this);
  saveButton_->setToolTip("Keep the aircraft's current gains after a reboot");
  layout->addWidget(saveButton_);

  status_ = new QLabel(this);
  status_->setFont(theme::font(11));
  status_->setWordWrap(true);
  layout->addWidget(status_);
  layout->addSpacing(20);

  auto *directionHeading = new QLabel("Servo direction", this);
  directionHeading->setFont(theme::font(13, QFont::DemiBold));
  layout->addWidget(directionHeading);
  const char *servos[] = {"Reverse elevator", "Reverse left aileron", "Reverse right aileron",
                          "Reverse rudder"};
  for (std::size_t i = 0; i < reverse_.size(); ++i) {
    reverse_[i] = new QCheckBox(servos[i], this);
    reverse_[i]->setToolTip("Only while disarmed. Save to Flash keeps it after a reboot.");
    layout->addWidget(reverse_[i]);
    connect(reverse_[i], &QCheckBox::toggled, this, [this] {
      uint8_t mask = 0;
      for (std::size_t j = 0; j < reverse_.size(); ++j)
        if (reverse_[j]->isChecked())
          mask |= static_cast<uint8_t>(1u << j);
      emit reverseRequested(mask);
    });
  }
  layout->addStretch();

  connect(applyButton_, &QPushButton::clicked, this, [this] { emit applyRequested(edited()); });
  connect(revertButton_, &QPushButton::clicked, this, [this] { setReportedGains(reported_); });
  connect(saveButton_, &QPushButton::clicked, this, &TuningPanel::saveRequested);

  updateState();
}

void TuningPanel::setReportedGains(const PidGains &gains) {
  reported_ = gains;
  haveReported_ = true;
  const float values[] = {gains.pitchP, gains.pitchI, gains.pitchD, gains.rollP, gains.rollI, gains.rollD};
  for (std::size_t i = 0; i < spins_.size(); ++i) {
    const QSignalBlocker blocker(spins_[i]);
    spins_[i]->setValue(values[i]);
  }
  updateState();
}

void TuningPanel::setReportedReverse(uint8_t reverse) {
  reportedReverse_ = reverse;
  haveReverse_ = true;
  revertReverse();
}

void TuningPanel::revertReverse() {
  for (std::size_t i = 0; i < reverse_.size(); ++i) {
    const QSignalBlocker blocker(reverse_[i]);
    reverse_[i]->setChecked(reportedReverse_ & (1u << i));
  }
  updateState();
}

void TuningPanel::setLinkLive(bool live) {
  if (live == live_)
    return;
  live_ = live;
  updateState();
}

PidGains TuningPanel::edited() const {
  auto v = [this](int i) { return static_cast<float>(spins_[i]->value()); };
  return {v(0), v(1), v(2), v(3), v(4), v(5)};
}

bool TuningPanel::isDirty() const {
  const PidGains e = edited();
  const float a[] = {e.pitchP, e.pitchI, e.pitchD, e.rollP, e.rollI, e.rollD};
  const float b[] = {reported_.pitchP, reported_.pitchI, reported_.pitchD,
                     reported_.rollP,  reported_.rollI,  reported_.rollD};
  for (int i = 0; i < 6; ++i)
    if (std::abs(a[i] - b[i]) > 1e-4f)
      return true;
  return false;
}

void TuningPanel::updateState() {
  const bool dirty = haveReported_ && isDirty();
  for (auto *spin : spins_)
    spin->setEnabled(haveReported_);
  applyButton_->setEnabled(live_ && dirty);
  revertButton_->setEnabled(dirty);
  saveButton_->setEnabled(live_ && haveReported_ && !dirty);
  for (auto *box : reverse_)
    box->setEnabled(live_ && haveReverse_);

  if (!haveReported_) {
    statusLevel_ = theme::Level::Off;
    status_->setText("Connect to load the aircraft's gains.");
  } else if (dirty) {
    statusLevel_ = theme::Level::Warn;
    status_->setText("Edited. Apply to send these gains.");
  } else {
    statusLevel_ = theme::Level::Off;
    status_->setText("Matches the aircraft.");
  }
  refreshColors();
}

void TuningPanel::refreshColors() {
  QPalette p = status_->palette();
  p.setColor(QPalette::WindowText, theme::levelTextColor(statusLevel_));
  status_->setPalette(p);
  for (auto *label : headings_) {
    QPalette lp = label->palette();
    lp.setColor(QPalette::WindowText, theme::secondaryLabel());
    label->setPalette(lp);
  }
}
