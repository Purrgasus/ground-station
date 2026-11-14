#include "widgets/CommandPanel.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QVBoxLayout>
#include <algorithm>

#include "widgets/SegmentedControl.hpp"

// --- HoldButton ---

HoldButton::HoldButton(const QString &text, int holdMs, QWidget *parent)
    : QPushButton(text, parent), holdMs_(holdMs) {
  timer_.setInterval(8);
  connect(&timer_, &QTimer::timeout, this, &HoldButton::tick);
  connect(this, &QPushButton::pressed, this, [this] {
    pressedFor_.start();
    timer_.start();
  });
  connect(this, &QPushButton::released, this, [this] {
    timer_.stop();
    progress_ = 0;
    update();
  });
}

void HoldButton::tick() {
  if (!isEnabled() || !isDown()) {  // disabled or let go mid-hold
    timer_.stop();
    progress_ = 0;
    update();
    return;
  }
  progress_ = std::min(1.0, pressedFor_.elapsed() / double(holdMs_));
  update();
  if (progress_ >= 1.0) {
    timer_.stop();
    progress_ = 0;
    emit held();
  }
}

void HoldButton::paintEvent(QPaintEvent *event) {
  QPushButton::paintEvent(event);
  if (progress_ <= 0)
    return;
  QPainter p(this);
  p.setRenderHint(QPainter::Antialiasing);
  const QRectF track = QRectF(rect()).adjusted(14, height() - 9, -14, -6);
  p.setPen(Qt::NoPen);
  p.setBrush(theme::withAlpha(theme::colors().peach, 70));
  p.drawRoundedRect(track, 1.5, 1.5);
  p.setBrush(theme::colors().peach);
  p.drawRoundedRect(QRectF(track.left(), track.top(), track.width() * progress_, track.height()), 1.5, 1.5);
}

// --- CommandPanel ---

CommandPanel::CommandPanel(QWidget *parent) : QWidget(parent) {
  auto *layout = new QVBoxLayout(this);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(10);

  armButton_ = new HoldButton("Hold to Arm", 1000, this);
  armButton_->setToolTip("Press and hold for one second. Only possible while disarmed with a live link.");
  disarmButton_ = new QPushButton("Disarm", this);
  disarmButton_->setToolTip("Stops the motor immediately");
  auto *armRow = new QHBoxLayout;
  armRow->setSpacing(8);
  armRow->addWidget(armButton_, 1);
  armRow->addWidget(disarmButton_, 1);
  layout->addLayout(armRow);

  mode_ = new SegmentedControl({"Manual", "Stabilize"}, this);
  mode_->setToolTip("Manual: surfaces follow the pilot directly.\nStabilize: the PID loops hold the commanded attitude.");
  layout->addWidget(mode_);

  status_ = new QLabel(this);
  status_->setWordWrap(true);
  status_->setFont(theme::font(11));
  status_->setMinimumHeight(30);
  status_->setAlignment(Qt::AlignLeft | Qt::AlignTop);
  layout->addWidget(status_);
  setCommandStatus("Commands need a live link.", theme::Level::Off);

  connect(armButton_, &HoldButton::held, this, &CommandPanel::armRequested);
  connect(disarmButton_, &QPushButton::clicked, this, &CommandPanel::disarmRequested);
  connect(mode_, &SegmentedControl::activated, this, [this](int index) {
    emit modeRequested(index == 0 ? FlightState::Manual : FlightState::Stabilize);
  });

  updateControls();
}

void CommandPanel::setLinkLive(bool live) {
  if (live == live_)
    return;
  live_ = live;
  updateControls();
}

void CommandPanel::setFlightState(std::optional<FlightState> state) {
  if (state == state_)
    return;
  state_ = state;
  updateControls();
}

void CommandPanel::setCommandStatus(const QString &text, theme::Level level) {
  statusLevel_ = level;
  status_->setText(text);
  refreshColors();
}

void CommandPanel::refreshColors() {
  QPalette p = status_->palette();
  p.setColor(QPalette::WindowText, theme::levelTextColor(statusLevel_));
  status_->setPalette(p);
}

void CommandPanel::updateControls() {
  const bool ready = live_ && state_.has_value();
  const FlightState state = state_.value_or(FlightState::Boot);
  const bool modeAllowed =
      state == FlightState::Armed || state == FlightState::Manual || state == FlightState::Stabilize;

  armButton_->setEnabled(ready && state == FlightState::Disarmed);
  disarmButton_->setEnabled(ready && isArmed(state));
  mode_->setEnabled(ready && modeAllowed);
  mode_->setCurrentIndex(state == FlightState::Manual ? 0 : state == FlightState::Stabilize ? 1 : -1);
}
