#pragma once

#include <QMainWindow>
#include <functional>
#include <optional>

#include "telemetry/LinkStats.hpp"
#include "telemetry/Telemetry.hpp"
#include "telemetry/TelemetryRecorder.hpp"

class AlertBanner;
class CommandPanel;
class EventDetector;
class EventLog;
class HorizonWidget;
class OutputsPanel;
class PlotPanel;
class QLabel;
class QPushButton;
class QStackedWidget;
class QTimer;
class ReadoutList;
class Gamepad;
class PilotInput;
class SerialLink;
class SimulatedAircraft;
class Toolbar;
class TuningPanel;

class MainWindow : public QMainWindow {
  Q_OBJECT
public:
  explicit MainWindow(QWidget *parent = nullptr);

private:
  void buildUi();
  QWidget *buildSidebar();
  QWidget *buildMainArea();
  QWidget *buildTelemetryPage();
  QWidget *buildTuningPage();
  QWidget *buildEventsDrawer();
  void wireUp();
  void buildMenus();
  void applyTheme(); // after a light/dark switch
  QLabel *secondaryLabel(const QString &text, qreal pointSize = 12);

  void connectTo(const QString &port);
  void disconnectLink();
  void resetSession();

  void onTelemetry(const TelemetrySample &sample);
  void refresh();
  void updateReadouts(qint64 now, qint64 ageMs, LinkHealth health);
  void updateAlert(qint64 ageMs, LinkHealth health);

  void sendCommand(const QString &name, const std::function<void()> &send);
  void onCommandResult(const QString &command, bool accepted,
                       const QString &rejection);
  void onCommandTimeout();
  void requestArm();
  void requestDisarm();
  void requestMode(FlightState mode);
  void updateController(LinkHealth health);

  void setRecording(bool record);
  void setChartsPaused(bool paused);

  // Data
  SimulatedAircraft *sim_;
  SerialLink *serial_;
  Gamepad *gamepad_;
  PilotInput *pilot_;
  QString linkName_;
  EventDetector *events_;
  LinkStats linkStats_;
  TelemetryRecorder recorder_;
  std::optional<TelemetrySample> last_;
  bool connected_ = false;
  qint64 flightMs_ = 0;
  qint64 recordStartMs_ = 0;
  qint64 lastTextMs_ = 0;
  QString pendingCommand_;
  QTimer *commandTimeout_;
  QTimer *refreshTimer_;

  // Widgets
  QWidget *glassPanel_;
  Toolbar *toolbar_;
  AlertBanner *alert_;
  QStackedWidget *pages_;
  ReadoutList *readouts_;
  CommandPanel *commands_;
  HorizonWidget *horizon_;
  OutputsPanel *outputs_;
  PlotPanel *attitudePlot_;
  PlotPanel *ratesPlot_;
  PlotPanel *batteryPlot_;
  PlotPanel *tuneRollPlot_;
  PlotPanel *tunePitchPlot_;
  QList<PlotPanel *> plots_;
  QPushButton *pauseButton_;
  TuningPanel *tuning_;
  EventLog *log_;
  QWidget *logBody_;
  QLabel *logPreview_;
  QList<QLabel *> secondaryLabels_;

  // Readout rows
  int rowLink_, rowMode_, rowMotor_, rowController_;
  int rowBattery_, rowCell_, rowThrottle_;
  int rowPackets_, rowLoss_, rowUplink_, rowAge_, rowLoop_, rowFlightTime_;
};
