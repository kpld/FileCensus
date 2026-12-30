#include "gui/RootListWidget.h"

#include <QDir>
#include <QDragEnterEvent>
#include <QDragMoveEvent>
#include <QDropEvent>
#include <QFileInfo>
#include <QMimeData>
#include <QPainter>
#include <QUrl>

RootListWidget::RootListWidget(QWidget* parent)
    : QListWidget(parent) {
    setAcceptDrops(true);
    setSelectionMode(QAbstractItemView::ExtendedSelection);
    setAlternatingRowColors(true);
    setMinimumHeight(76);
    setMaximumHeight(110);
}

void RootListWidget::addRootPaths(const QStringList& paths) {
    bool changed = false;
    for (const QString& raw : paths) {
        QString cleaned = QDir::toNativeSeparators(QDir::cleanPath(raw.trimmed()));
        if (cleaned.isEmpty()) continue;

        bool duplicate = false;
        for (int i = 0; i < count(); ++i) {
            if (item(i)->text().compare(cleaned, Qt::CaseInsensitive) == 0) {
                duplicate = true;
                break;
            }
        }
        if (!duplicate) {
            addItem(cleaned);
            changed = true;
        }
    }
    if (changed) {
        emit rootsChanged();
    }
}

QStringList RootListWidget::rootPaths() const {
    QStringList out;
    out.reserve(count());
    for (int i = 0; i < count(); ++i) {
        out.append(item(i)->text());
    }
    return out;
}

void RootListWidget::dragEnterEvent(QDragEnterEvent* event) {
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    } else {
        QListWidget::dragEnterEvent(event);
    }
}

void RootListWidget::dragMoveEvent(QDragMoveEvent* event) {
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    } else {
        QListWidget::dragMoveEvent(event);
    }
}

void RootListWidget::dropEvent(QDropEvent* event) {
    if (!event->mimeData()->hasUrls()) {
        QListWidget::dropEvent(event);
        return;
    }

    QStringList dropped;
    for (const QUrl& url : event->mimeData()->urls()) {
        if (url.isLocalFile()) {
            QString local = url.toLocalFile();
            QFileInfo fi(local);
            if (fi.exists()) {
                dropped.append(local);
            }
        }
    }
    if (!dropped.isEmpty()) {
        addRootPaths(dropped);
        event->acceptProposedAction();
    }
}

void RootListWidget::paintEvent(QPaintEvent* event) {
    QListWidget::paintEvent(event);
    if (count() == 0) {
        QPainter p(viewport());
        p.setPen(palette().color(QPalette::PlaceholderText));
        p.drawText(viewport()->rect(), Qt::AlignCenter,
                   tr("Drop folders / drives here, or click \"Add Folder...\" on the right"));
    }
}
