#pragma once

#include "core/CategoryConfig.h"
#include "core/ScanEngine.h"
#include "core/ScanTypes.h"

#include <QString>
#include <QThread>

#include <atomic>

class ScanThread : public QThread {
    Q_OBJECT
public:
    ScanThread(fc::ScanOptions options, fc::CategoryConfig categories, QObject* parent = nullptr);

    void requestCancel();

signals:
    void progressUpdated(qulonglong scannedFiles, qulonglong scannedDirs, QString currentPath, double elapsedSeconds);
    void scanCompleted(fc::ScanResult result);

protected:
    void run() override;

private:
    fc::ScanOptions m_options;
    fc::CategoryConfig m_categories;
    std::atomic<bool> m_cancelFlag{false};
};
