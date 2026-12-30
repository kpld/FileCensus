#pragma once

#include "core/ScanTypes.h"

#include <QAbstractTableModel>
#include <vector>

constexpr int kSortRole = Qt::UserRole + 1;

class ExtensionTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit ExtensionTableModel(QObject* parent = nullptr);
    void setData(std::vector<fc::ExtRow> rows, uint64_t totalSize);
    void clear();
    void refreshLanguage();

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    std::vector<fc::ExtRow> m_rows;
    uint64_t m_totalSize = 0;
};

class CategoryTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit CategoryTableModel(QObject* parent = nullptr);
    void setData(std::vector<fc::CategoryStat> rows, uint64_t totalSize);
    void clear();
    void refreshLanguage();

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    static QString translateCategoryName(const std::string& raw);
    std::vector<fc::CategoryStat> m_rows;
    uint64_t m_totalSize = 0;
};

class FolderTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit FolderTableModel(QObject* parent = nullptr);
    void setData(std::vector<fc::FolderStat> rows);
    void clear();
    void refreshLanguage();

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    std::vector<fc::FolderStat> m_rows;
};

class FileTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit FileTableModel(QObject* parent = nullptr);
    void setData(std::vector<fc::FileEntry> rows);
    void clear();
    void refreshLanguage();

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    std::vector<fc::FileEntry> m_rows;
};

class UnreadableTableModel : public QAbstractTableModel {
    Q_OBJECT
public:
    explicit UnreadableTableModel(QObject* parent = nullptr);
    void setData(std::vector<fc::UnreadableEntry> rows);
    void clear();
    void refreshLanguage();

    int rowCount(const QModelIndex& parent = QModelIndex()) const override;
    int columnCount(const QModelIndex& parent = QModelIndex()) const override;
    QVariant data(const QModelIndex& index, int role = Qt::DisplayRole) const override;
    QVariant headerData(int section, Qt::Orientation orientation, int role = Qt::DisplayRole) const override;

private:
    std::vector<fc::UnreadableEntry> m_rows;
};
