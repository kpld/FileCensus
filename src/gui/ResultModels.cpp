#include "gui/ResultModels.h"
#include "core/ReportExporter.h"

#include <QLocale>

namespace {

QString formatCount(uint64_t n) {
    return QLocale::system().toString(static_cast<qulonglong>(n));
}

QString formatPercent(uint64_t part, uint64_t total) {
    if (total == 0) return QStringLiteral("0.00%");
    double pct = static_cast<double>(part) * 100.0 / static_cast<double>(total);
    return QString::number(pct, 'f', 2) + QStringLiteral("%");
}

QString formatTimeDisplay(int64_t epoch, bool valid) {
    if (!valid) return QStringLiteral("-");
    QString s = QString::fromStdString(fc::formatTimestamp(epoch, true));
    s.replace('T', ' ');
    return s;
}

} // namespace

// ===================== ExtensionTableModel =====================

ExtensionTableModel::ExtensionTableModel(QObject* parent) : QAbstractTableModel(parent) {}

void ExtensionTableModel::setData(std::vector<fc::ExtRow> rows, uint64_t totalSize) {
    beginResetModel();
    m_rows = std::move(rows);
    m_totalSize = totalSize;
    endResetModel();
}

void ExtensionTableModel::clear() {
    beginResetModel();
    m_rows.clear();
    m_totalSize = 0;
    endResetModel();
}

void ExtensionTableModel::refreshLanguage() {
    emit headerDataChanged(Qt::Horizontal, 0, columnCount() - 1);
    if (!m_rows.empty()) {
        emit dataChanged(index(0, 0), index(rowCount() - 1, columnCount() - 1), {Qt::ToolTipRole});
    }
}

int ExtensionTableModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int ExtensionTableModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : 6;
}

QVariant ExtensionTableModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= static_cast<int>(m_rows.size())) return {};
    const auto& r = m_rows[static_cast<std::size_t>(index.row())];

    if (role == Qt::TextAlignmentRole) {
        if (index.column() >= 1 && index.column() <= 3) {
            return QVariant::fromValue(Qt::AlignRight | Qt::AlignVCenter);
        }
        return QVariant::fromValue(Qt::AlignLeft | Qt::AlignVCenter);
    }

    if (role == kSortRole) {
        switch (index.column()) {
            case 0: return QString::fromUtf8(r.ext.c_str());
            case 1: return static_cast<qulonglong>(r.count);
            case 2: return static_cast<qulonglong>(r.totalSize);
            case 3: return m_totalSize > 0 ? (static_cast<double>(r.totalSize) / static_cast<double>(m_totalSize)) : 0.0;
            case 4: return r.hasValidTime() ? static_cast<qlonglong>(r.oldest) : std::numeric_limits<qlonglong>::min();
            case 5: return r.hasValidTime() ? static_cast<qlonglong>(r.newest) : std::numeric_limits<qlonglong>::min();
            default: return {};
        }
    }

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
            case 0: return QString::fromUtf8(r.ext.c_str());
            case 1: return formatCount(r.count);
            case 2: return QString::fromStdString(fc::formatSize(r.totalSize));
            case 3: return formatPercent(r.totalSize, m_totalSize);
            case 4: return formatTimeDisplay(r.oldest, r.hasValidTime());
            case 5: return formatTimeDisplay(r.newest, r.hasValidTime());
            default: return {};
        }
    }

    if (role == Qt::ToolTipRole && index.column() == 2) {
        return tr("%1 bytes").arg(formatCount(r.totalSize));
    }
    return {};
}

QVariant ExtensionTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
    switch (section) {
        case 0: return tr("Extension");
        case 1: return tr("Files");
        case 2: return tr("Total Size");
        case 3: return tr("Share");
        case 4: return tr("Oldest Modified");
        case 5: return tr("Newest Modified");
        default: return {};
    }
}

// ===================== CategoryTableModel =====================

CategoryTableModel::CategoryTableModel(QObject* parent) : QAbstractTableModel(parent) {}

void CategoryTableModel::setData(std::vector<fc::CategoryStat> rows, uint64_t totalSize) {
    beginResetModel();
    m_rows = std::move(rows);
    m_totalSize = totalSize;
    endResetModel();
}

void CategoryTableModel::clear() {
    beginResetModel();
    m_rows.clear();
    m_totalSize = 0;
    endResetModel();
}

void CategoryTableModel::refreshLanguage() {
    emit headerDataChanged(Qt::Horizontal, 0, columnCount() - 1);
    if (!m_rows.empty()) {
        emit dataChanged(index(0, 0), index(rowCount() - 1, 0), {Qt::DisplayRole, kSortRole});
    }
}

QString CategoryTableModel::translateCategoryName(const std::string& raw) {
    if (raw == "Documents")  return tr("Documents");
    if (raw == "Images")     return tr("Images");
    if (raw == "Videos")     return tr("Videos");
    if (raw == "Audio")      return tr("Audio");
    if (raw == "Archives")   return tr("Archives");
    if (raw == "Design/CAD") return tr("Design/CAD");
    if (raw == "Code")       return tr("Code");
    if (raw == "Other")      return tr("Other");
    return QString::fromUtf8(raw.c_str());
}

int CategoryTableModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int CategoryTableModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : 4;
}

QVariant CategoryTableModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= static_cast<int>(m_rows.size())) return {};
    const auto& r = m_rows[static_cast<std::size_t>(index.row())];

    if (role == Qt::TextAlignmentRole) {
        if (index.column() >= 1) return QVariant::fromValue(Qt::AlignRight | Qt::AlignVCenter);
        return QVariant::fromValue(Qt::AlignLeft | Qt::AlignVCenter);
    }

    if (role == kSortRole) {
        switch (index.column()) {
            case 0: return translateCategoryName(r.category);
            case 1: return static_cast<qulonglong>(r.count);
            case 2: return static_cast<qulonglong>(r.totalSize);
            case 3: return m_totalSize > 0 ? (static_cast<double>(r.totalSize) / static_cast<double>(m_totalSize)) : 0.0;
            default: return {};
        }
    }

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
            case 0: return translateCategoryName(r.category);
            case 1: return formatCount(r.count);
            case 2: return QString::fromStdString(fc::formatSize(r.totalSize));
            case 3: return formatPercent(r.totalSize, m_totalSize);
            default: return {};
        }
    }
    return {};
}

QVariant CategoryTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
    switch (section) {
        case 0: return tr("Category");
        case 1: return tr("Files");
        case 2: return tr("Total Size");
        case 3: return tr("Share");
        default: return {};
    }
}

// ===================== FolderTableModel =====================

FolderTableModel::FolderTableModel(QObject* parent) : QAbstractTableModel(parent) {}

void FolderTableModel::setData(std::vector<fc::FolderStat> rows) {
    beginResetModel();
    m_rows = std::move(rows);
    endResetModel();
}

void FolderTableModel::clear() {
    beginResetModel();
    m_rows.clear();
    endResetModel();
}

void FolderTableModel::refreshLanguage() {
    emit headerDataChanged(Qt::Horizontal, 0, columnCount() - 1);
}

int FolderTableModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int FolderTableModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : 4;
}

QVariant FolderTableModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= static_cast<int>(m_rows.size())) return {};
    const auto& r = m_rows[static_cast<std::size_t>(index.row())];

    if (role == Qt::TextAlignmentRole) {
        if (index.column() == 0 || index.column() == 2 || index.column() == 3) {
            return QVariant::fromValue(Qt::AlignRight | Qt::AlignVCenter);
        }
        return QVariant::fromValue(Qt::AlignLeft | Qt::AlignVCenter);
    }

    if (role == kSortRole) {
        switch (index.column()) {
            case 0: return index.row() + 1;
            case 1: return QString::fromUtf8(r.path.c_str());
            case 2: return static_cast<qulonglong>(r.sizeBytes);
            case 3: return static_cast<qulonglong>(r.files);
            default: return {};
        }
    }

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
            case 0: return index.row() + 1;
            case 1: return QString::fromUtf8(r.path.c_str());
            case 2: return QString::fromStdString(fc::formatSize(r.sizeBytes));
            case 3: return formatCount(r.files);
            default: return {};
        }
    }

    if (role == Qt::ToolTipRole && index.column() == 1) {
        return QString::fromUtf8(r.path.c_str());
    }
    return {};
}

QVariant FolderTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
    switch (section) {
        case 0: return QStringLiteral("#");
        case 1: return tr("Folder Path");
        case 2: return tr("Subtree Size");
        case 3: return tr("Files");
        default: return {};
    }
}

// ===================== FileTableModel =====================

FileTableModel::FileTableModel(QObject* parent) : QAbstractTableModel(parent) {}

void FileTableModel::setData(std::vector<fc::FileEntry> rows) {
    beginResetModel();
    m_rows = std::move(rows);
    endResetModel();
}

void FileTableModel::clear() {
    beginResetModel();
    m_rows.clear();
    endResetModel();
}

void FileTableModel::refreshLanguage() {
    emit headerDataChanged(Qt::Horizontal, 0, columnCount() - 1);
}

int FileTableModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int FileTableModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : 4;
}

QVariant FileTableModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= static_cast<int>(m_rows.size())) return {};
    const auto& r = m_rows[static_cast<std::size_t>(index.row())];

    if (role == Qt::TextAlignmentRole) {
        if (index.column() == 0 || index.column() == 2) {
            return QVariant::fromValue(Qt::AlignRight | Qt::AlignVCenter);
        }
        return QVariant::fromValue(Qt::AlignLeft | Qt::AlignVCenter);
    }

    if (role == kSortRole) {
        switch (index.column()) {
            case 0: return index.row() + 1;
            case 1: return QString::fromUtf8(r.path.c_str());
            case 2: return static_cast<qulonglong>(r.sizeBytes);
            case 3: return r.hasModified ? static_cast<qlonglong>(r.modified) : std::numeric_limits<qlonglong>::min();
            default: return {};
        }
    }

    if (role == Qt::DisplayRole) {
        switch (index.column()) {
            case 0: return index.row() + 1;
            case 1: return QString::fromUtf8(r.path.c_str());
            case 2: return QString::fromStdString(fc::formatSize(r.sizeBytes));
            case 3: return formatTimeDisplay(r.modified, r.hasModified);
            default: return {};
        }
    }

    if (role == Qt::ToolTipRole && index.column() == 1) {
        return QString::fromUtf8(r.path.c_str());
    }
    return {};
}

QVariant FileTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
    switch (section) {
        case 0: return QStringLiteral("#");
        case 1: return tr("File Path");
        case 2: return tr("Size");
        case 3: return tr("Modified");
        default: return {};
    }
}

// ===================== UnreadableTableModel =====================

UnreadableTableModel::UnreadableTableModel(QObject* parent) : QAbstractTableModel(parent) {}

void UnreadableTableModel::setData(std::vector<fc::UnreadableEntry> rows) {
    beginResetModel();
    m_rows = std::move(rows);
    endResetModel();
}

void UnreadableTableModel::clear() {
    beginResetModel();
    m_rows.clear();
    endResetModel();
}

void UnreadableTableModel::refreshLanguage() {
    emit headerDataChanged(Qt::Horizontal, 0, columnCount() - 1);
}

int UnreadableTableModel::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int UnreadableTableModel::columnCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : 2;
}

QVariant UnreadableTableModel::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= static_cast<int>(m_rows.size())) return {};
    const auto& r = m_rows[static_cast<std::size_t>(index.row())];

    if (role == kSortRole || role == Qt::DisplayRole || role == Qt::ToolTipRole) {
        if (index.column() == 0) return QString::fromUtf8(r.path.c_str());
        if (index.column() == 1) return QString::fromUtf8(r.reason.c_str());
    }
    return {};
}

QVariant UnreadableTableModel::headerData(int section, Qt::Orientation orientation, int role) const {
    if (orientation != Qt::Horizontal || role != Qt::DisplayRole) return {};
    switch (section) {
        case 0: return tr("Path");
        case 1: return tr("Reason");
        default: return {};
    }
}
