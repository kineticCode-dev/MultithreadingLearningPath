// Project B - UI freeze demo (Qt Widgets, single GUI thread)
// Module 0 - Foundations of multithreading
//
// A visual "heartbeat" ticks every 100 ms while the window is idle. Pressing
// the button runs a heavy computation directly inside the click slot, which
// executes on the GUI thread and therefore blocks the event loop: the
// heartbeat visibly stops until the computation returns.

#pragma once

#include <QMainWindow>
#include <QLabel>
#include <QPushButton>
#include <QTimer>
#include <QElapsedTimer>
#include <QStatusBar>

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget *parent = nullptr);

private slots:
    void updateHeartbeat();
    void runHeavyComputation();

private:
    QLabel *m_labelHeartbeat;
    QLabel *m_labelInstructions;
    QPushButton *m_blockButton;
    QTimer *m_heartbeatTimer;
    int m_heartbeatCount = 0;

    long long countPrimes(long long limit);
};
