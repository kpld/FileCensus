#include "gui/ScanWorker.h"

ScanThread::ScanThread(fc::ScanOptions options, fc::CategoryConfig categories, QObject* parent)
    : QThread(parent)
    , m_options(std::move(options))
    , m_categories(std::move(categories)) {}

void ScanThread::requestCancel() {
    m_cancelFlag.store(true, std::memory_order_relaxed);
}

void ScanThread::run() {
    fc::ScanEngine engine;
    fc::ScanResult result = engine.scan(
        m_options,
        m_categories,
        m_cancelFlag,
        [this](const fc::ScanProgress& p) {
            emit progressUpdated(
                static_cast<qulonglong>(p.scannedFiles),
                static_cast<qulonglong>(p.scannedDirs),
                QString::fromUtf8(p.currentPath.c_str()),
                p.elapsedSeconds);
        });
    emit scanCompleted(std::move(result));
}
