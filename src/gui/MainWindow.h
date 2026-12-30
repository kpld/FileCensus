#pragma once

#include "core/CategoryConfig.h"
#include "core/ScanTypes.h"

#include <QMainWindow>
#include <QTranslator>
#include <optional>

class QAbstractItemModel;
class QCheckBox;
class QComboBox;
class QFrame;
class QGroupBox;
class QLabel;
class QProgressBar;
class QPushButton;
class QSortFilterProxyModel;
class QTabWidget;
class QTableView;

class CategoryTableModel;
class ExtensionTableModel;
class FileTableModel;
class FolderTableModel;
class RootListWidget;
class ScanThread;
class UnreadableTableModel;

class MainWindow : public QMainWindow {
    Q_OBJECT
public:
    explicit MainWindow(QWidget* parent = nullptr);
    ~MainWindow() override;

protected:
    void closeEvent(QCloseEvent* event) override;
    void changeEvent(QEvent* event) override;

private slots:
    void onAddRoot();
    void onRemoveSelectedRoots();
    void onClearRoots();
    void onStartScan();
    void onCancelScan();
    void onProgressUpdated(qulonglong scannedFiles, qulonglong scannedDirs, QString currentPath, double elapsedSeconds);
    void onScanCompleted(fc::ScanResult result);
    void onExportCsv();
    void onExportJson();
    void onLanguageChanged(int index);
    void onThemeChanged(int index);
    void updateButtonStates();

private:
    void setupUi();
    void applyLanguage(const QString& langCode, bool savePreference);
    void applyTheme(const QString& themeCode, bool savePreference);
    void applyWindowsTitleBarTheme(bool dark);
    void retranslateUi();
    QTableView* createTableView(QAbstractItemModel* sourceModel, QSortFilterProxyModel*& outProxy);
    void loadCategories();
    void updateOverview(const fc::ScanResult& res);

    // Top controls
    QGroupBox* m_topGroup = nullptr;
    RootListWidget* m_rootList = nullptr;
    QPushButton* m_addBtn = nullptr;
    QPushButton* m_removeBtn = nullptr;
    QPushButton* m_clearBtn = nullptr;
    QCheckBox* m_followSymlinksCheck = nullptr;
    QCheckBox* m_includeHiddenCheck = nullptr;
    QLabel* m_themeLabel = nullptr;
    QComboBox* m_themeCombo = nullptr;
    QLabel* m_langLabel = nullptr;
    QComboBox* m_langCombo = nullptr;
    QPushButton* m_startBtn = nullptr;
    QPushButton* m_cancelBtn = nullptr;

    // Overview bar
    QFrame* m_overviewFrame = nullptr;
    QLabel* m_overviewLabel = nullptr;
    QLabel* m_partialBadge = nullptr;

    // Tabs and models
    QTabWidget* m_tabs = nullptr;
    ExtensionTableModel* m_extModel = nullptr;
    CategoryTableModel* m_catModel = nullptr;
    FolderTableModel* m_folderModel = nullptr;
    FileTableModel* m_fileModel = nullptr;
    UnreadableTableModel* m_unreadableModel = nullptr;

    QSortFilterProxyModel* m_extProxy = nullptr;
    QSortFilterProxyModel* m_catProxy = nullptr;
    QSortFilterProxyModel* m_folderProxy = nullptr;
    QSortFilterProxyModel* m_fileProxy = nullptr;
    QSortFilterProxyModel* m_unreadableProxy = nullptr;

    // Bottom progress & export bar
    QProgressBar* m_progressBar = nullptr;
    QLabel* m_statusLabel = nullptr;
    QPushButton* m_exportCsvBtn = nullptr;
    QPushButton* m_exportJsonBtn = nullptr;

    // i18n
    QTranslator m_translator;
    bool m_translatorInstalled = false;

    // State
    fc::CategoryConfig m_categories;
    ScanThread* m_scanThread = nullptr;
    std::optional<fc::ScanResult> m_lastResult;
    bool m_cancelling = false;
    int m_scanningRootCount = 0;
};
