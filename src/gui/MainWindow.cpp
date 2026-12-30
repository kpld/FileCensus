#include "gui/MainWindow.h"
#include "gui/ResultModels.h"
#include "gui/RootListWidget.h"
#include "gui/ScanWorker.h"

#include "core/ReportExporter.h"

#include <QApplication>
#include <QCheckBox>
#include <QCloseEvent>
#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QEvent>
#include <QFileDialog>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPalette>
#include <QProgressBar>
#include <QPushButton>
#include <QSettings>
#include <QSortFilterProxyModel>
#include <QStyleFactory>
#include <QTabWidget>
#include <QTableView>
#include <QVBoxLayout>

#include <filesystem>

#ifdef _WIN32
#include <windows.h>
#endif

namespace {

QPalette makeDarkPalette() {
    QPalette dark;
    const QColor bg(30, 32, 38);
    const QColor surface(38, 41, 49);
    const QColor base(24, 26, 31);
    const QColor altBase(31, 34, 41);
    const QColor text(232, 236, 244);
    const QColor mutedText(148, 156, 172);
    const QColor button(48, 52, 63);
    const QColor highlight(59, 130, 246);
    const QColor border(64, 70, 84);

    dark.setColor(QPalette::Window, bg);
    dark.setColor(QPalette::WindowText, text);
    dark.setColor(QPalette::Base, base);
    dark.setColor(QPalette::AlternateBase, altBase);
    dark.setColor(QPalette::ToolTipBase, surface);
    dark.setColor(QPalette::ToolTipText, text);
    dark.setColor(QPalette::Text, text);
    dark.setColor(QPalette::PlaceholderText, mutedText);
    dark.setColor(QPalette::Button, button);
    dark.setColor(QPalette::ButtonText, text);
    dark.setColor(QPalette::BrightText, Qt::white);
    dark.setColor(QPalette::Link, QColor(96, 165, 250));
    dark.setColor(QPalette::Highlight, highlight);
    dark.setColor(QPalette::HighlightedText, Qt::white);
    dark.setColor(QPalette::Mid, border);
    dark.setColor(QPalette::Dark, QColor(20, 22, 26));
    dark.setColor(QPalette::Light, QColor(68, 74, 88));

    dark.setColor(QPalette::Disabled, QPalette::WindowText, mutedText);
    dark.setColor(QPalette::Disabled, QPalette::Text, mutedText);
    dark.setColor(QPalette::Disabled, QPalette::ButtonText, mutedText);
    dark.setColor(QPalette::Disabled, QPalette::Button, QColor(36, 39, 46));
    return dark;
}

QPalette makeLightPalette() {
    QPalette light;
    const QColor bg(245, 247, 250);
    const QColor base(255, 255, 255);
    const QColor altBase(246, 248, 252);
    const QColor text(24, 28, 36);
    const QColor mutedText(120, 130, 145);
    const QColor button(238, 241, 246);
    const QColor highlight(37, 99, 235);

    light.setColor(QPalette::Window, bg);
    light.setColor(QPalette::WindowText, text);
    light.setColor(QPalette::Base, base);
    light.setColor(QPalette::AlternateBase, altBase);
    light.setColor(QPalette::ToolTipBase, base);
    light.setColor(QPalette::ToolTipText, text);
    light.setColor(QPalette::Text, text);
    light.setColor(QPalette::PlaceholderText, mutedText);
    light.setColor(QPalette::Button, button);
    light.setColor(QPalette::ButtonText, text);
    light.setColor(QPalette::BrightText, Qt::white);
    light.setColor(QPalette::Link, highlight);
    light.setColor(QPalette::Highlight, highlight);
    light.setColor(QPalette::HighlightedText, Qt::white);
    light.setColor(QPalette::Mid, QColor(208, 214, 224));

    light.setColor(QPalette::Disabled, QPalette::WindowText, mutedText);
    light.setColor(QPalette::Disabled, QPalette::Text, mutedText);
    light.setColor(QPalette::Disabled, QPalette::ButtonText, mutedText);
    return light;
}

} // namespace

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent) {
    qRegisterMetaType<fc::ScanResult>("fc::ScanResult");
    loadCategories();
    setupUi();

    QSettings settings;

    // Restore language (default: English "en")
    QString savedLang = settings.value(QStringLiteral("ui/language"), QStringLiteral("en")).toString();
    if (savedLang != QStringLiteral("zh_CN")) {
        savedLang = QStringLiteral("en");
    }
    int langIdx = m_langCombo->findData(savedLang);
    if (langIdx >= 0) {
        m_langCombo->blockSignals(true);
        m_langCombo->setCurrentIndex(langIdx);
        m_langCombo->blockSignals(false);
    }
    applyLanguage(savedLang, false);

    // Restore theme (default: Light "light")
    QString savedTheme = settings.value(QStringLiteral("ui/theme"), QStringLiteral("light")).toString();
    if (savedTheme != QStringLiteral("dark")) {
        savedTheme = QStringLiteral("light");
    }
    int themeIdx = m_themeCombo->findData(savedTheme);
    if (themeIdx >= 0) {
        m_themeCombo->blockSignals(true);
        m_themeCombo->setCurrentIndex(themeIdx);
        m_themeCombo->blockSignals(false);
    }
    applyTheme(savedTheme, false);

    retranslateUi();
    updateButtonStates();
}

MainWindow::~MainWindow() {
    if (m_scanThread) {
        m_scanThread->requestCancel();
        m_scanThread->wait(3000);
        delete m_scanThread;
        m_scanThread = nullptr;
    }
}

void MainWindow::loadCategories() {
    QString exeDir = QCoreApplication::applicationDirPath();
    std::filesystem::path cfgPath = std::filesystem::u8path((exeDir + "/categories.json").toUtf8().constData());
    std::error_code ec;
    if (std::filesystem::exists(cfgPath, ec)) {
        m_categories.loadFromFile(cfgPath);
    } else {
        m_categories.loadDefaults();
    }
}

void MainWindow::setupUi() {
    resize(1080, 740);
    setMinimumSize(840, 560);

    auto* central = new QWidget(this);
    auto* mainLayout = new QVBoxLayout(central);
    mainLayout->setContentsMargins(12, 8, 12, 10);
    mainLayout->setSpacing(8);

    // 0. Compact top utility bar: Theme + Language switchers (always visible at top-right)
    auto* headerBar = new QHBoxLayout();
    headerBar->setContentsMargins(0, 0, 0, 0);
    headerBar->setSpacing(8);

    headerBar->addStretch();

    m_themeLabel = new QLabel(central);
    m_themeCombo = new QComboBox(central);
    m_themeCombo->addItem(QString(), QStringLiteral("light"));
    m_themeCombo->addItem(QString(), QStringLiteral("dark"));
    m_themeCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    connect(m_themeCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onThemeChanged);

    m_langLabel = new QLabel(central);
    m_langCombo = new QComboBox(central);
    m_langCombo->addItem(QStringLiteral("English"), QStringLiteral("en"));
    m_langCombo->addItem(QStringLiteral("简体中文"), QStringLiteral("zh_CN"));
    m_langCombo->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    connect(m_langCombo, QOverload<int>::of(&QComboBox::currentIndexChanged),
            this, &MainWindow::onLanguageChanged);

    headerBar->addWidget(m_themeLabel);
    headerBar->addWidget(m_themeCombo);
    headerBar->addSpacing(8);
    headerBar->addWidget(m_langLabel);
    headerBar->addWidget(m_langCombo);
    mainLayout->addLayout(headerBar);

    // 1. Top Group: Root Paths + Options + Scan Controls
    m_topGroup = new QGroupBox(central);
    auto* topLayout = new QVBoxLayout(m_topGroup);
    topLayout->setSpacing(6);

    auto* listRow = new QHBoxLayout();
    m_rootList = new RootListWidget(m_topGroup);
    connect(m_rootList, &RootListWidget::rootsChanged, this, &MainWindow::updateButtonStates);
    connect(m_rootList, &QListWidget::itemSelectionChanged, this, &MainWindow::updateButtonStates);
    listRow->addWidget(m_rootList, 1);

    auto* listBtnCol = new QVBoxLayout();
    m_addBtn = new QPushButton(m_topGroup);
    m_removeBtn = new QPushButton(m_topGroup);
    m_clearBtn = new QPushButton(m_topGroup);
    connect(m_addBtn, &QPushButton::clicked, this, &MainWindow::onAddRoot);
    connect(m_removeBtn, &QPushButton::clicked, this, &MainWindow::onRemoveSelectedRoots);
    connect(m_clearBtn, &QPushButton::clicked, this, &MainWindow::onClearRoots);
    listBtnCol->addWidget(m_addBtn);
    listBtnCol->addWidget(m_removeBtn);
    listBtnCol->addWidget(m_clearBtn);
    listBtnCol->addStretch();
    listRow->addLayout(listBtnCol);
    topLayout->addLayout(listRow);

    auto* optRow = new QHBoxLayout();
    m_followSymlinksCheck = new QCheckBox(m_topGroup);
    m_followSymlinksCheck->setChecked(false);
    m_includeHiddenCheck = new QCheckBox(m_topGroup);
    m_includeHiddenCheck->setChecked(true);

    m_startBtn = new QPushButton(m_topGroup);
    m_startBtn->setMinimumWidth(104);
    m_startBtn->setStyleSheet(QStringLiteral("QPushButton { font-weight: bold; padding: 5px 14px; }"));
    m_cancelBtn = new QPushButton(m_topGroup);
    m_cancelBtn->setMinimumWidth(80);

    connect(m_startBtn, &QPushButton::clicked, this, &MainWindow::onStartScan);
    connect(m_cancelBtn, &QPushButton::clicked, this, &MainWindow::onCancelScan);

    optRow->addWidget(m_followSymlinksCheck);
    optRow->addSpacing(12);
    optRow->addWidget(m_includeHiddenCheck);
    optRow->addStretch();
    optRow->addWidget(m_startBtn);
    optRow->addWidget(m_cancelBtn);
    topLayout->addLayout(optRow);

    mainLayout->addWidget(m_topGroup);

    // 2. Overview Bar
    m_overviewFrame = new QFrame(central);
    m_overviewFrame->setFrameShape(QFrame::StyledPanel);
    auto* overviewLayout = new QHBoxLayout(m_overviewFrame);
    overviewLayout->setContentsMargins(8, 6, 8, 6);

    m_overviewLabel = new QLabel(m_overviewFrame);
    m_overviewLabel->setTextInteractionFlags(Qt::TextSelectableByMouse);

    m_partialBadge = new QLabel(m_overviewFrame);
    m_partialBadge->setStyleSheet(QStringLiteral(
        "QLabel { background-color: #d97706; color: white; font-weight: bold; "
        "border-radius: 3px; padding: 2px 8px; }"));
    m_partialBadge->setVisible(false);

    overviewLayout->addWidget(m_overviewLabel, 1);
    overviewLayout->addWidget(m_partialBadge);
    mainLayout->addWidget(m_overviewFrame);

    // 3. Tabs (Extension, Category, Largest Folders, Largest Files, Unreadable)
    m_tabs = new QTabWidget(central);

    m_extModel = new ExtensionTableModel(this);
    m_catModel = new CategoryTableModel(this);
    m_folderModel = new FolderTableModel(this);
    m_fileModel = new FileTableModel(this);
    m_unreadableModel = new UnreadableTableModel(this);

    QTableView* extView = createTableView(m_extModel, m_extProxy);
    extView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    extView->setColumnWidth(1, 100);
    extView->setColumnWidth(2, 120);
    extView->setColumnWidth(3, 85);
    extView->setColumnWidth(4, 155);
    extView->setColumnWidth(5, 155);

    QTableView* catView = createTableView(m_catModel, m_catProxy);
    catView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    catView->setColumnWidth(1, 120);
    catView->setColumnWidth(2, 140);
    catView->setColumnWidth(3, 100);

    QTableView* folderView = createTableView(m_folderModel, m_folderProxy);
    folderView->setColumnWidth(0, 50);
    folderView->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    folderView->setColumnWidth(2, 130);
    folderView->setColumnWidth(3, 100);

    QTableView* fileView = createTableView(m_fileModel, m_fileProxy);
    fileView->setColumnWidth(0, 50);
    fileView->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
    fileView->setColumnWidth(2, 120);
    fileView->setColumnWidth(3, 160);

    QTableView* unreadableView = createTableView(m_unreadableModel, m_unreadableProxy);
    unreadableView->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    unreadableView->setColumnWidth(1, 260);

    m_tabs->addTab(extView, QString());
    m_tabs->addTab(catView, QString());
    m_tabs->addTab(folderView, QString());
    m_tabs->addTab(fileView, QString());
    m_tabs->addTab(unreadableView, QString());

    mainLayout->addWidget(m_tabs, 1);

    // 4. Bottom Bar: Progress + Status + Export CSV / JSON
    auto* bottomRow = new QHBoxLayout();
    m_progressBar = new QProgressBar(central);
    m_progressBar->setFixedWidth(160);
    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(0);
    m_progressBar->setTextVisible(false);

    m_statusLabel = new QLabel(central);
    m_statusLabel->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);

    m_exportCsvBtn = new QPushButton(central);
    m_exportJsonBtn = new QPushButton(central);
    connect(m_exportCsvBtn, &QPushButton::clicked, this, &MainWindow::onExportCsv);
    connect(m_exportJsonBtn, &QPushButton::clicked, this, &MainWindow::onExportJson);

    bottomRow->addWidget(m_progressBar);
    bottomRow->addWidget(m_statusLabel, 1);
    bottomRow->addWidget(m_exportCsvBtn);
    bottomRow->addWidget(m_exportJsonBtn);
    mainLayout->addLayout(bottomRow);

    setCentralWidget(central);
}

void MainWindow::applyTheme(const QString& themeCode, bool savePreference) {
    const bool dark = (themeCode == QStringLiteral("dark"));
    qApp->setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    qApp->setPalette(dark ? makeDarkPalette() : makeLightPalette());

    if (dark) {
        m_overviewFrame->setStyleSheet(QStringLiteral(
            "QFrame { background-color: #262931; border: 1px solid #3c4250; border-radius: 4px; padding: 2px 6px; }"));
    } else {
        m_overviewFrame->setStyleSheet(QStringLiteral(
            "QFrame { background-color: #edf1f7; border: 1px solid #d5dce6; border-radius: 4px; padding: 2px 6px; }"));
    }

    applyWindowsTitleBarTheme(dark);
    m_rootList->viewport()->update();

    if (savePreference) {
        QSettings settings;
        settings.setValue(QStringLiteral("ui/theme"), dark ? QStringLiteral("dark") : QStringLiteral("light"));
    }
}

void MainWindow::applyWindowsTitleBarTheme(bool dark) {
#ifdef _WIN32
    using DwmSetWindowAttributeFn = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
    if (HMODULE dwm = LoadLibraryW(L"dwmapi.dll")) {
        auto fn = reinterpret_cast<DwmSetWindowAttributeFn>(GetProcAddress(dwm, "DwmSetWindowAttribute"));
        if (fn) {
            BOOL value = dark ? TRUE : FALSE;
            constexpr DWORD kDwmwaUseImmersiveDarkMode = 20;
            fn(reinterpret_cast<HWND>(winId()), kDwmwaUseImmersiveDarkMode, &value, sizeof(value));
        }
        FreeLibrary(dwm);
    }
#else
    Q_UNUSED(dark);
#endif
}

void MainWindow::onThemeChanged(int index) {
    QString themeCode = m_themeCombo->itemData(index).toString();
    applyTheme(themeCode, true);
}

void MainWindow::applyLanguage(const QString& langCode, bool savePreference) {
    if (m_translatorInstalled) {
        qApp->removeTranslator(&m_translator);
        m_translatorInstalled = false;
    }

    if (langCode == QStringLiteral("zh_CN")) {
        if (m_translator.load(QStringLiteral(":/i18n/filecensus_zh_CN.qm"))) {
            qApp->installTranslator(&m_translator);
            m_translatorInstalled = true;
        }
    }

    if (savePreference) {
        QSettings settings;
        settings.setValue(QStringLiteral("ui/language"), langCode);
    }
}

void MainWindow::onLanguageChanged(int index) {
    QString langCode = m_langCombo->itemData(index).toString();
    applyLanguage(langCode, true);
    retranslateUi();
}

void MainWindow::changeEvent(QEvent* event) {
    if (event->type() == QEvent::LanguageChange) {
        retranslateUi();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::retranslateUi() {
    setWindowTitle(tr("FileCensus v%1 — Read-Only File Census").arg(QStringLiteral(FILECENSUS_VERSION)));

    m_themeLabel->setText(tr("Theme:"));
    m_themeCombo->blockSignals(true);
    m_themeCombo->setItemText(0, tr("Light"));
    m_themeCombo->setItemText(1, tr("Dark"));
    m_themeCombo->blockSignals(false);

    m_langLabel->setText(tr("Language:"));

    m_topGroup->setTitle(tr("Scan Targets (Read-only metadata — file contents are never opened)"));
    m_addBtn->setText(tr("Add Folder..."));
    m_removeBtn->setText(tr("Remove"));
    m_clearBtn->setText(tr("Clear"));
    m_followSymlinksCheck->setText(tr("Follow symlinks / junctions"));
    m_includeHiddenCheck->setText(tr("Include hidden / system files"));
    m_startBtn->setText(tr("Start Scan"));
    m_cancelBtn->setText(tr("Cancel"));
    m_partialBadge->setText(tr("Partial Result"));

    m_tabs->setTabText(0, tr("By Extension"));
    m_tabs->setTabText(1, tr("By Category"));
    m_tabs->setTabText(2, tr("Largest Folders"));
    m_tabs->setTabText(3, tr("Largest Files"));

    std::size_t unreadableCount = m_lastResult.has_value() ? m_lastResult->unreadable.size() : 0;
    m_tabs->setTabText(4, tr("Unreadable (%1)").arg(unreadableCount));

    m_exportCsvBtn->setText(tr("Export CSV"));
    m_exportJsonBtn->setText(tr("Export JSON"));

    // Refresh table headers & built-in category names
    m_extModel->refreshLanguage();
    m_catModel->refreshLanguage();
    m_folderModel->refreshLanguage();
    m_fileModel->refreshLanguage();
    m_unreadableModel->refreshLanguage();
    m_rootList->viewport()->update();

    // Refresh overview & status line according to current state
    if (m_scanThread != nullptr) {
        m_overviewLabel->setText(tr("Scanning %1 root path(s)...").arg(m_scanningRootCount));
        if (m_cancelling) {
            m_statusLabel->setText(tr("Cancelling scan, keeping partial results..."));
        }
    } else if (m_lastResult.has_value()) {
        updateOverview(*m_lastResult);
        QString doneText = m_lastResult->partial
                               ? tr("Cancelled (kept %1 scanned files, %2s)")
                               : tr("Scan complete (%1 files, %2s)");
        m_statusLabel->setText(doneText.arg(
            QLocale::system().toString(static_cast<qulonglong>(m_lastResult->totalFiles)),
            QString::number(m_lastResult->scanSeconds, 'f', 2)));
    } else {
        m_overviewLabel->setText(tr("Not scanned yet — add target folders and click \"Start Scan\""));
        m_statusLabel->setText(tr("Ready"));
    }
}

QTableView* MainWindow::createTableView(QAbstractItemModel* sourceModel, QSortFilterProxyModel*& outProxy) {
    outProxy = new QSortFilterProxyModel(this);
    outProxy->setSourceModel(sourceModel);
    outProxy->setSortRole(kSortRole);

    auto* view = new QTableView(this);
    view->setModel(outProxy);
    view->setSortingEnabled(true);
    view->setAlternatingRowColors(true);
    view->setSelectionBehavior(QAbstractItemView::SelectRows);
    view->setSelectionMode(QAbstractItemView::SingleSelection);
    view->setEditTriggers(QAbstractItemView::NoEditTriggers);
    view->verticalHeader()->setVisible(false);
    view->verticalHeader()->setDefaultSectionSize(24);
    view->horizontalHeader()->setHighlightSections(false);
    view->horizontalHeader()->setSortIndicatorShown(true);
    return view;
}

void MainWindow::onAddRoot() {
    QString dir = QFileDialog::getExistingDirectory(
        this,
        tr("Select Folder to Scan"),
        QString(),
        QFileDialog::ShowDirsOnly | QFileDialog::DontResolveSymlinks);
    if (!dir.isEmpty()) {
        m_rootList->addRootPaths({dir});
    }
}

void MainWindow::onRemoveSelectedRoots() {
    const auto selected = m_rootList->selectedItems();
    for (QListWidgetItem* item : selected) {
        delete m_rootList->takeItem(m_rootList->row(item));
    }
    updateButtonStates();
}

void MainWindow::onClearRoots() {
    m_rootList->clear();
    updateButtonStates();
}

void MainWindow::onStartScan() {
    if (m_scanThread != nullptr) return;
    QStringList roots = m_rootList->rootPaths();
    if (roots.isEmpty()) {
        QMessageBox::information(this, tr("Notice"), tr("Please add at least one folder to scan."));
        return;
    }

    fc::ScanOptions opts;
    opts.followSymlinks = m_followSymlinksCheck->isChecked();
    opts.includeHiddenSystem = m_includeHiddenCheck->isChecked();
    for (const QString& r : roots) {
        opts.roots.push_back(std::filesystem::u8path(r.toUtf8().constData()));
    }

    // Reload categories.json in case the user edited it between scans
    loadCategories();

    m_lastResult.reset();
    m_cancelling = false;
    m_scanningRootCount = roots.size();
    m_extModel->clear();
    m_catModel->clear();
    m_folderModel->clear();
    m_fileModel->clear();
    m_unreadableModel->clear();
    m_tabs->setTabText(4, tr("Unreadable (%1)").arg(0));
    m_partialBadge->setVisible(false);
    m_overviewLabel->setText(tr("Scanning %1 root path(s)...").arg(m_scanningRootCount));

    m_progressBar->setRange(0, 0); // indeterminate busy animation
    m_statusLabel->setText(tr("Scanning..."));

    m_scanThread = new ScanThread(std::move(opts), m_categories, this);
    connect(m_scanThread, &ScanThread::progressUpdated, this, &MainWindow::onProgressUpdated);
    connect(m_scanThread, &ScanThread::scanCompleted, this, &MainWindow::onScanCompleted);
    connect(m_scanThread, &QThread::finished, m_scanThread, &QObject::deleteLater);

    updateButtonStates();
    m_scanThread->start();
}

void MainWindow::onCancelScan() {
    if (m_scanThread) {
        m_cancelling = true;
        m_scanThread->requestCancel();
        m_cancelBtn->setEnabled(false);
        m_statusLabel->setText(tr("Cancelling scan, keeping partial results..."));
    }
}

void MainWindow::onProgressUpdated(qulonglong scannedFiles, qulonglong scannedDirs, QString currentPath, double elapsedSeconds) {
    QString countStr = QLocale::system().toString(scannedFiles);
    QString dirStr = QLocale::system().toString(scannedDirs);
    QString timeStr = QString::number(elapsedSeconds, 'f', 1);
    QString msg = tr("Scanned %1 files / %2 folders (%3s) — %4")
                      .arg(countStr, dirStr, timeStr, currentPath);
    QFontMetrics fm(m_statusLabel->font());
    m_statusLabel->setText(fm.elidedText(msg, Qt::ElideMiddle, std::max(200, m_statusLabel->width())));
}

void MainWindow::onScanCompleted(fc::ScanResult result) {
    m_scanThread = nullptr;
    m_cancelling = false;

    m_progressBar->setRange(0, 100);
    m_progressBar->setValue(100);

    m_extModel->setData(result.byExtSorted, result.totalSize);
    m_catModel->setData(result.byCategory, result.totalSize);
    m_folderModel->setData(result.largestFolders);
    m_fileModel->setData(result.largestFiles);
    m_unreadableModel->setData(result.unreadable);

    m_tabs->setTabText(4, tr("Unreadable (%1)").arg(result.unreadable.size()));

    // Default sort by size descending on extension & category tables
    m_extProxy->sort(2, Qt::DescendingOrder);
    m_catProxy->sort(2, Qt::DescendingOrder);
    m_folderProxy->sort(2, Qt::DescendingOrder);
    m_fileProxy->sort(2, Qt::DescendingOrder);

    updateOverview(result);

    QString doneText = result.partial
                           ? tr("Cancelled (kept %1 scanned files, %2s)")
                           : tr("Scan complete (%1 files, %2s)");
    m_statusLabel->setText(doneText.arg(
        QLocale::system().toString(static_cast<qulonglong>(result.totalFiles)),
        QString::number(result.scanSeconds, 'f', 2)));

    m_lastResult = std::move(result);
    updateButtonStates();
}

void MainWindow::updateOverview(const fc::ScanResult& res) {
    QString filesStr = QLocale::system().toString(static_cast<qulonglong>(res.totalFiles));
    QString sizeStr = QString::fromStdString(fc::formatSize(res.totalSize));
    QString dateRange = QStringLiteral("-");
    if (res.hasValidTime()) {
        QString o = QString::fromStdString(fc::formatTimestamp(res.oldest, true)).left(10);
        QString n = QString::fromStdString(fc::formatTimestamp(res.newest, true)).left(10);
        dateRange = QStringLiteral("%1 ~ %2").arg(o, n);
    }
    QString timeStr = QString::number(res.scanSeconds, 'f', 2) + QStringLiteral("s");

    m_overviewLabel->setText(
        tr("Files: %1  ·  Total Size: %2  ·  Date Range: %3  ·  Elapsed: %4  ·  Roots: %5")
            .arg(filesStr, sizeStr, dateRange, timeStr, QString::number(res.roots.size())));
    m_partialBadge->setVisible(res.partial);
}

void MainWindow::onExportCsv() {
    if (!m_lastResult.has_value()) return;
    QString defaultName = QStringLiteral("FileCensus_%1.csv")
                              .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
    QString path = QFileDialog::getSaveFileName(
        this,
        tr("Export CSV Report"),
        defaultName,
        tr("CSV Files (*.csv);;All Files (*.*)"));
    if (path.isEmpty()) return;

    std::string err;
    if (!fc::exportCsv(*m_lastResult, std::filesystem::u8path(path.toUtf8().constData()), &err)) {
        QMessageBox::critical(this, tr("Export Failed"), QString::fromUtf8(err.c_str()));
    } else {
        m_statusLabel->setText(tr("Exported CSV: %1").arg(QDir::toNativeSeparators(path)));
    }
}

void MainWindow::onExportJson() {
    if (!m_lastResult.has_value()) return;
    QString defaultName = QStringLiteral("FileCensus_%1.json")
                              .arg(QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd_HHmmss")));
    QString path = QFileDialog::getSaveFileName(
        this,
        tr("Export JSON Report"),
        defaultName,
        tr("JSON Files (*.json);;All Files (*.*)"));
    if (path.isEmpty()) return;

    std::string err;
    if (!fc::exportJson(*m_lastResult, std::filesystem::u8path(path.toUtf8().constData()), &err)) {
        QMessageBox::critical(this, tr("Export Failed"), QString::fromUtf8(err.c_str()));
    } else {
        m_statusLabel->setText(tr("Exported JSON: %1").arg(QDir::toNativeSeparators(path)));
    }
}

void MainWindow::updateButtonStates() {
    const bool scanning = (m_scanThread != nullptr);
    const bool hasRoots = (m_rootList->count() > 0);
    const bool hasSelection = !m_rootList->selectedItems().isEmpty();
    const bool hasResult = m_lastResult.has_value();

    m_rootList->setEnabled(!scanning);
    m_addBtn->setEnabled(!scanning);
    m_removeBtn->setEnabled(!scanning && hasSelection);
    m_clearBtn->setEnabled(!scanning && hasRoots);
    m_followSymlinksCheck->setEnabled(!scanning);
    m_includeHiddenCheck->setEnabled(!scanning);

    m_startBtn->setEnabled(!scanning && hasRoots);
    m_cancelBtn->setEnabled(scanning);

    m_exportCsvBtn->setEnabled(!scanning && hasResult);
    m_exportJsonBtn->setEnabled(!scanning && hasResult);
}

void MainWindow::closeEvent(QCloseEvent* event) {
    if (m_scanThread) {
        m_scanThread->requestCancel();
        m_scanThread->wait(2000);
    }
    event->accept();
}
