#pragma once

#include <QTime>
#include <QWidget>
#include <vector>

#include "telemetry/Telemetry.hpp"

class QPlainTextEdit;

class EventLog : public QWidget {
  Q_OBJECT
public:
  explicit EventLog(QWidget *parent = nullptr);

  void add(Severity severity, const QString &text);
  void clear();
  void refreshColors(); // re-renders every entry with the current theme

  QString latest() const {
    return entries_.empty() ? QString() : entries_.back().text;
  }

signals:
  void added(Severity severity, const QString &text);

private:
  struct Entry {
    QTime time;
    Severity severity;
    QString text;
  };
  QString html(const Entry &entry) const;

  QPlainTextEdit *view_;
  std::vector<Entry> entries_;
};
