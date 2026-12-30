#pragma once

#include <QListWidget>
#include <QStringList>

class RootListWidget : public QListWidget {
    Q_OBJECT
public:
    explicit RootListWidget(QWidget* parent = nullptr);

    void addRootPaths(const QStringList& paths);
    QStringList rootPaths() const;

signals:
    void rootsChanged();

protected:
    void dragEnterEvent(QDragEnterEvent* event) override;
    void dragMoveEvent(QDragMoveEvent* event) override;
    void dropEvent(QDropEvent* event) override;
    void paintEvent(QPaintEvent* event) override;
};
