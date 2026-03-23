#include "UiPreviewWindow.h"

#include <QDateTime>
#include <QEvent>
#include <QFrame>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QApplication>
#include <QComboBox>
#include <QDebug>
#include <QLabel>
#include <QLineEdit>
#include <QDialog>
#include <QDialogButtonBox>
#include <QMouseEvent>
#include <QPushButton>
#include <QSignalBlocker>
#include <QSplitter>
#include <QTabWidget>
#include <QTableWidget>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QWidget>
#include <QtGlobal>

UiPreviewWindow::UiPreviewWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowFlags(Qt::FramelessWindowHint | Qt::Window);
    buildUi();
    wireSignals();
    refreshProcesses();
}

void UiPreviewWindow::buildUi() {
    setWindowTitle(QStringLiteral("ApiMonitor 控制台"));
    resize(1240, 760);

    auto* central = new QWidget(this);
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(16, 16, 16, 14);
    rootLayout->setSpacing(12);

    topBar_ = new QFrame(central);
    auto* topLayout = new QHBoxLayout(topBar_);
    topLayout->setContentsMargins(14, 10, 14, 10);
    topLayout->setSpacing(10);

    auto* title = new QLabel(QStringLiteral("ApiMonitor"), topBar_);
    QFont titleFont = title->font();
    titleFont.setPointSize(14);
    titleFont.setBold(true);
    title->setFont(titleFont);

    searchEdit_ = new QLineEdit(topBar_);
    searchEdit_->setPlaceholderText(QStringLiteral("输入关键词搜索"));
    searchEdit_->setMinimumWidth(360);
    searchScopeCombo_ = new QComboBox(topBar_);
    searchScopeCombo_->addItem(QStringLiteral("进程"), static_cast<int>(SearchScope::Process));
    searchScopeCombo_->addItem(QStringLiteral("模块"), static_cast<int>(SearchScope::Module));
    searchScopeCombo_->addItem(QStringLiteral("函数"), static_cast<int>(SearchScope::Function));
    searchScopeCombo_->addItem(QStringLiteral("全局"), static_cast<int>(SearchScope::All));
    searchScopeCombo_->addItem(QStringLiteral("实时监控"), 99);
    searchScopeCombo_->setCurrentIndex(2);
    searchScopeCombo_->setMinimumWidth(110);

    refreshProcessBtn_ = new QPushButton(QStringLiteral("刷新进程"), topBar_);
    rescanModuleBtn_ = new QPushButton(QStringLiteral("重新扫描模块"), topBar_);
    startMonitorBtn_ = new QPushButton(QStringLiteral("开始监控"), topBar_);
    stopMonitorBtn_ = new QPushButton(QStringLiteral("取消监控当前进程"), topBar_);

    refreshProcessBtn_->setObjectName(QStringLiteral("secondaryBtn"));
    rescanModuleBtn_->setObjectName(QStringLiteral("secondaryBtn"));
    stopMonitorBtn_->setObjectName(QStringLiteral("secondaryBtn"));
    stopMonitorBtn_->setEnabled(false);

    topLayout->addWidget(title);
    topLayout->addSpacing(12);
    topLayout->addWidget(searchScopeCombo_);
    topLayout->addWidget(searchEdit_);
    topLayout->addWidget(refreshProcessBtn_);
    topLayout->addWidget(rescanModuleBtn_);
    topLayout->addWidget(startMonitorBtn_);
    topLayout->addWidget(stopMonitorBtn_);
    topLayout->addStretch();

    minBtn_ = new QPushButton(QStringLiteral("—"), topBar_);
    maxBtn_ = new QPushButton(QStringLiteral("□"), topBar_);
    closeBtn_ = new QPushButton(QStringLiteral("✕"), topBar_);
    minBtn_->setObjectName(QStringLiteral("TitleBtn"));
    maxBtn_->setObjectName(QStringLiteral("TitleBtn"));
    closeBtn_->setObjectName(QStringLiteral("CloseBtn"));
    minBtn_->setFixedSize(34, 28);
    maxBtn_->setFixedSize(34, 28);
    closeBtn_->setFixedSize(34, 28);
    topLayout->addWidget(minBtn_);
    topLayout->addWidget(maxBtn_);
    topLayout->addWidget(closeBtn_);
    rootLayout->addWidget(topBar_);
    topBar_->installEventFilter(this);
    title->installEventFilter(this);

    tabs_ = new QTabWidget(central);
    rootLayout->addWidget(tabs_, 1);
    setCentralWidget(central);

    auto* discoverPage = new QWidget(tabs_);
    auto* discoverLayout = new QHBoxLayout(discoverPage);
    discoverLayout->setContentsMargins(0, 0, 0, 0);
    discoverLayout->setSpacing(10);

    auto* discoverSplit = new QSplitter(Qt::Horizontal, discoverPage);
    discoverLayout->addWidget(discoverSplit);

    auto* leftPane = new QWidget(discoverSplit);
    auto* leftLayout = new QVBoxLayout(leftPane);
    leftLayout->setContentsMargins(0, 0, 0, 0);
    leftLayout->setSpacing(10);

    auto* processBox = new QGroupBox(QStringLiteral("进程列表"), leftPane);
    auto* processLayout = new QVBoxLayout(processBox);
    processTable_ = new QTableWidget(processBox);
    processTable_->setColumnCount(3);
    processTable_->setHorizontalHeaderLabels(QStringList{QStringLiteral("PID"), QStringLiteral("进程名"), QStringLiteral("路径")});
    processTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    processTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    processTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::Stretch);
    processTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    processTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    processTable_->setAlternatingRowColors(true);
    processTable_->setShowGrid(false);
    processTable_->verticalHeader()->setVisible(false);
    processTable_->verticalHeader()->setDefaultSectionSize(30);
    processTable_->setSortingEnabled(false);
    processLayout->addWidget(processTable_);

    auto* moduleBox = new QGroupBox(QStringLiteral("模块树"), leftPane);
    auto* moduleLayout = new QVBoxLayout(moduleBox);
    moduleTree_ = new QTreeWidget(moduleBox);
    moduleTree_->setHeaderLabels(QStringList{QStringLiteral("DLL 名称"), QStringLiteral("函数数"), QStringLiteral("基址")});
    moduleTree_->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    moduleTree_->header()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    moduleTree_->header()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    moduleTree_->setAlternatingRowColors(true);
    moduleTree_->setRootIsDecorated(false);
    moduleTree_->setIndentation(14);
    moduleLayout->addWidget(moduleTree_);

    leftLayout->addWidget(processBox, 3);
    leftLayout->addWidget(moduleBox, 2);

    auto* rightPane = new QWidget(discoverSplit);
    auto* rightLayout = new QVBoxLayout(rightPane);
    rightLayout->setContentsMargins(0, 0, 0, 0);
    rightLayout->setSpacing(10);

    auto* functionBox = new QGroupBox(QStringLiteral("函数列表"), rightPane);
    auto* functionLayout = new QVBoxLayout(functionBox);
    functionTable_ = new QTableWidget(functionBox);
    functionTable_->setColumnCount(5);
    functionTable_->setHorizontalHeaderLabels(
        QStringList{QStringLiteral("函数名"), QStringLiteral("地址"), QStringLiteral("首字节"), QStringLiteral("Hook"), QStringLiteral("所属 DLL")});
    functionTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::Stretch);
    functionTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    functionTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    functionTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::ResizeToContents);
    functionTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    functionTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    functionTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    functionTable_->setAlternatingRowColors(true);
    functionTable_->setShowGrid(false);
    functionTable_->verticalHeader()->setVisible(false);
    functionTable_->verticalHeader()->setDefaultSectionSize(30);
    functionTable_->setSortingEnabled(false);
    functionLayout->addWidget(functionTable_);
    rightLayout->addWidget(functionBox);

    discoverSplit->addWidget(leftPane);
    discoverSplit->addWidget(rightPane);
    discoverSplit->setStretchFactor(0, 5);
    discoverSplit->setStretchFactor(1, 6);
    discoverSplit->setSizes(QList<int>{760, 900});
    tabs_->addTab(discoverPage, QStringLiteral("发现"));

    auto* monitorPage = new QWidget(tabs_);
    auto* monitorLayout = new QVBoxLayout(monitorPage);
    monitorLayout->setContentsMargins(0, 0, 0, 0);
    monitorLayout->setSpacing(10);
    auto* eventBox = new QGroupBox(QStringLiteral("实时命中事件"), monitorPage);
    auto* eventLayout = new QVBoxLayout(eventBox);
    eventTable_ = new QTableWidget(eventBox);
    eventTable_->setColumnCount(5);
    eventTable_->setHorizontalHeaderLabels(
        QStringList{QStringLiteral("时间"), QStringLiteral("PID"), QStringLiteral("DLL"), QStringLiteral("函数"), QStringLiteral("地址")});
    eventTable_->horizontalHeader()->setSectionResizeMode(0, QHeaderView::ResizeToContents);
    eventTable_->horizontalHeader()->setSectionResizeMode(1, QHeaderView::ResizeToContents);
    eventTable_->horizontalHeader()->setSectionResizeMode(2, QHeaderView::ResizeToContents);
    eventTable_->horizontalHeader()->setSectionResizeMode(3, QHeaderView::Stretch);
    eventTable_->horizontalHeader()->setSectionResizeMode(4, QHeaderView::ResizeToContents);
    eventTable_->setEditTriggers(QAbstractItemView::NoEditTriggers);
    eventTable_->setSelectionBehavior(QAbstractItemView::SelectRows);
    eventTable_->setAlternatingRowColors(true);
    eventTable_->setShowGrid(false);
    eventTable_->verticalHeader()->setVisible(false);
    eventTable_->verticalHeader()->setDefaultSectionSize(30);
    eventLayout->addWidget(eventTable_);
    monitorLayout->addWidget(eventBox);
    tabs_->addTab(monitorPage, QStringLiteral("实时监控"));

    auto* customStatusBar = new QFrame(central);
    customStatusBar->setObjectName(QStringLiteral("CustomStatusBar"));
    auto* statusLayout = new QHBoxLayout(customStatusBar);
    statusLayout->setContentsMargins(10, 6, 10, 6);
    statusLayout->setSpacing(12);
    pipeStatusLabel_ = new QLabel(QStringLiteral("管道: 未注入"), customStatusBar);
    monitorStatusLabel_ = new QLabel(QStringLiteral("监控线程: 未运行"), customStatusBar);
    targetStatusLabel_ = new QLabel(QStringLiteral("目标: 未选择"), customStatusBar);
    statusLayout->addStretch(1);
    statusLayout->addWidget(pipeStatusLabel_);
    statusLayout->addWidget(monitorStatusLabel_);
    statusLayout->addWidget(targetStatusLabel_);
    rootLayout->addWidget(customStatusBar);

    setStyleSheet(
        "QMainWindow {"
        "  background: qlineargradient(x1:0,y1:0,x2:1,y2:1, stop:0 #090c12, stop:1 #0e131c);"
        "}"
        "QFrame {"
        "  background: #101823;"
        "  border: 1px solid #243244;"
        "  border-radius: 12px;"
        "}"
        "QGroupBox {"
        "  font-weight: 700;"
        "  color: #dbe9fb;"
        "  border: 1px solid #223144;"
        "  border-radius: 12px;"
        "  margin-top: 10px;"
        "  background: #0f1724;"
        "}"
        "QGroupBox::title { subcontrol-origin: margin; left: 12px; padding: 2px 8px; color: #7da7d9; }"
        "QPushButton {"
        "  background: #2463c7;"
        "  color: #ffffff;"
        "  border: 1px solid #2b75e5;"
        "  border-radius: 8px;"
        "  padding: 8px 14px;"
        "  font-weight: 600;"
        "}"
        "QPushButton#secondaryBtn { background: #1e2d43; border: 1px solid #304763; color: #bad0ef; }"
        "QPushButton:hover { background: #2d78ea; }"
        "QPushButton:pressed { background: #1b4f9f; }"
        "QPushButton:disabled { background: #3d4656; color: #9aa5b5; }"
        "QPushButton#TitleBtn { background:#16263b; border:1px solid #2f4966; color:#ffffff; padding:0; font-weight:700; }"
        "QPushButton#TitleBtn:hover { background:#224062; }"
        "QPushButton#CloseBtn { background:#4a1f28; border:1px solid #7a3140; color:#ffffff; padding:0; font-weight:700; }"
        "QPushButton#CloseBtn:hover { background:#b12a3d; }"
        "QLineEdit {"
        "  color: #dce6f6;"
        "  border: 1px solid #2a3a4f;"
        "  border-radius: 8px;"
        "  padding: 6px 10px;"
        "  background: #0c131f;"
        "}"
        "QLineEdit:focus { border: 1px solid #3ca0ff; }"
        "QComboBox {"
        "  color: #ffffff;"
        "  border: 1px solid #2a3a4f;"
        "  border-radius: 8px;"
        "  padding: 6px 10px;"
        "  background: #0c131f;"
        "}"
        "QComboBox::drop-down {"
        "  border: 0;"
        "  width: 22px;"
        "  subcontrol-origin: padding;"
        "  subcontrol-position: top right;"
        "}"
        "QComboBox::down-arrow {"
        "  width: 0px;"
        "  height: 0px;"
        "  border-left: 5px solid transparent;"
        "  border-right: 5px solid transparent;"
        "  border-top: 7px solid #ffffff;"
        "  margin-right: 6px;"
        "}"
        "QComboBox QAbstractItemView {"
        "  color: #ffffff;"
        "  background: #101a2a;"
        "  border: 1px solid #2a3a4f;"
        "  selection-background-color: #0f3f7b;"
        "  selection-color: #f4f9ff;"
        "}"
        "QLabel { color: #d8e3f3; }"
        "QTableWidget, QTreeWidget, QListWidget {"
        "  color: #d7e7fb;"
        "  border: 1px solid #223144;"
        "  border-radius: 10px;"
        "  background: #0a101a;"
        "  alternate-background-color: #0f1826;"
        "  selection-background-color: #0f3f7b;"
        "  selection-color: #f4f9ff;"
        "  outline: 0;"
        "}"
        "QTableWidget::item, QTreeWidget::item, QListWidget::item {"
        "  padding: 4px 8px;"
        "  border-bottom: 1px solid #182334;"
        "}"
        "QTableWidget::item:selected, QTreeWidget::item:selected, QListWidget::item:selected {"
        "  background: #0f3f7b;"
        "  color: #f4f9ff;"
        "}"
        "QHeaderView::section {"
        "  background: qlineargradient(x1:0,y1:0,x2:0,y2:1, stop:0 #162233, stop:1 #101a29);"
        "  color: #9fc2ec;"
        "  border: 0;"
        "  border-right: 1px solid #25364c;"
        "  padding: 8px;"
        "  font-weight: 700;"
        "}"
        "QTabWidget::pane {"
        "  border: 1px solid #223144;"
        "  background: #0d1623;"
        "  border-radius: 12px;"
        "  top: -1px;"
        "}"
        "QTabBar::tab {"
        "  background: #101b2a;"
        "  color: #86a5c9;"
        "  padding: 10px 18px;"
        "  margin-right: 6px;"
        "  border-top-left-radius: 8px;"
        "  border-top-right-radius: 8px;"
        "}"
        "QTabBar::tab:selected {"
        "  background: #0d1623;"
        "  color: #e4f2ff;"
        "  border: 1px solid #2f4e74;"
        "  border-bottom-color: #0d1623;"
        "}"
        "QFrame#CustomStatusBar {"
        "  background: #0a1019;"
        "  border: 1px solid #223144;"
        "  border-radius: 8px;"
        "}"
        "QFrame#CustomStatusBar QLabel {"
        "  color: #92aecf;"
        "}");

    connect(refreshProcessBtn_, &QPushButton::clicked, this, [this] {
        if (bridge_.monitorStarted()) {
            showPrompt(PromptKind::Info, QStringLiteral("监控中"),
                       QStringLiteral("监控会话已启动，已锁定目标进程。请重启应用后再切换目标。"));
            return;
        }
        refreshProcesses();
    });
    connect(rescanModuleBtn_, &QPushButton::clicked, this, [this] {
        if (bridge_.monitorStarted()) {
            showPrompt(PromptKind::Info, QStringLiteral("监控中"),
                       QStringLiteral("监控会话已启动，不能重扫模块（避免崩溃）。"));
            return;
        }
        loadModulesForSelectedProcess();
    });
    connect(startMonitorBtn_, &QPushButton::clicked, this, [this] {
        QString err;
        if (!bridge_.startMonitor(&err)) {
            showPrompt(PromptKind::Error, QStringLiteral("监控启动失败"), err);
            return;
        }
        startMonitorBtn_->setEnabled(false);
        stopMonitorBtn_->setEnabled(true);
        setDiscoveryControlsEnabled(false);
        monitorStatusLabel_->setText(QStringLiteral("监控线程: 运行中"));
        if (!pipeConnected_) {
            pipeStatusLabel_->setText(QStringLiteral("管道: 等待客户端连接"));
        }
    });
    connect(stopMonitorBtn_, &QPushButton::clicked, this, [this] {
        if (currentPid_ == 0) {
            showPrompt(PromptKind::Warn, QStringLiteral("提示"), QStringLiteral("请先选择要取消监控的进程。"));
            return;
        }

        if (injectedPids_.contains(currentPid_)) {
            QString err;
            if (!bridge_.stopMonitor(currentPid_, &err)) {
                showPrompt(PromptKind::Error, QStringLiteral("取消监控失败"), err);
                return;
            }
            injectedPids_.remove(currentPid_);
        }

        bridge_.clearMonitorState();
        resetMonitoringUiState();
        markAllFunctionsUnhooked();
        targetStatusLabel_->setText(QStringLiteral("目标: 已取消当前进程监控 (PID %1)").arg(currentPid_));
        showPrompt(PromptKind::Info, QStringLiteral("已取消监控"),
                   QStringLiteral("当前进程的 Hook 已全部移除，并已请求卸载 InjectDll.dll。"));
    });
    connect(minBtn_, &QPushButton::clicked, this, &QWidget::showMinimized);
    connect(maxBtn_, &QPushButton::clicked, this, [this] {
        if (isMaximized()) {
            showNormal();
            maxBtn_->setText(QStringLiteral("□"));
        } else {
            showMaximized();
            maxBtn_->setText(QStringLiteral("❐"));
        }
    });
    connect(closeBtn_, &QPushButton::clicked, this, &QWidget::close);
}

void UiPreviewWindow::wireSignals() {
    connect(processTable_, &QTableWidget::itemSelectionChanged, this, [this] {
        const int row = processTable_->currentRow();
        if (row < 0 || row >= processTable_->rowCount()) {
            return;
        }
        auto* pidItem = processTable_->item(row, 0);
        auto* nameItem = processTable_->item(row, 1);
        if (!pidItem || !nameItem) {
            return;
        }
        bool ok = false;
        const DWORD selectedPid = pidItem->text().toULong(&ok);
        if (!ok) {
            return;
        }
        qInfo() << "[UI] 选择进程:" << nameItem->text() << "PID=" << selectedPid;
        if (bridge_.monitorStarted() && currentPid_ != 0 && selectedPid != currentPid_) {
            qWarning() << "[UI] 监控已启动，拦截切换进程。当前PID=" << currentPid_ << "目标PID=" << selectedPid;
            showPrompt(PromptKind::Info, QStringLiteral("目标已锁定"),
                       QStringLiteral("当前进程仍在监控中，请先点击“取消监控当前进程”再切换目标。"));
            const int lockedRow = findProcessRowByPid(currentPid_);
            if (lockedRow >= 0) {
                QSignalBlocker blocker(processTable_);
                processTable_->selectRow(lockedRow);
            }
            return;
        }
        const bool changed = (selectedPid != currentPid_);
        currentPid_ = selectedPid;
        if (!injectedPids_.contains(currentPid_)) {
            pipeStatusLabel_->setText(QStringLiteral("管道: 未注入当前目标"));
        }
        targetStatusLabel_->setText(QStringLiteral("目标: PID %1 (%2)").arg(currentPid_).arg(nameItem->text()));
        if (changed || modules_.isEmpty()) {
            loadModulesForSelectedProcess();
        }
    });

    connect(moduleTree_, &QTreeWidget::itemSelectionChanged, this, [this] {
        const auto selected = moduleTree_->selectedItems();
        if (selected.isEmpty()) {
            return;
        }
        const QString moduleName = selected.first()->text(0);
        lastSelectedModule_ = moduleName;
        currentFunctions_.clear();
        for (const auto& m : modules_) {
            if (m.name.compare(moduleName, Qt::CaseInsensitive) == 0) {
                currentFunctions_ = m.functions;
                break;
            }
        }
        functionTable_->setRowCount(currentFunctions_.size());
        int restoreRow = -1;
        for (int i = 0; i < currentFunctions_.size(); ++i) {
            const auto& f = currentFunctions_[i];
            functionTable_->setItem(i, 0, new QTableWidgetItem(f.name));
            functionTable_->setItem(i, 1, new QTableWidgetItem(QStringLiteral("0x%1").arg(f.address, 0, 16).toUpper()));
            functionTable_->setItem(i, 2, new QTableWidgetItem(QStringLiteral("0x%1").arg(f.firstAsm, 2, 16, QLatin1Char('0')).toUpper()));
            functionTable_->setItem(i, 3, new QTableWidgetItem(f.hooked ? QStringLiteral("已Hook") : QStringLiteral("未Hook")));
            functionTable_->setItem(i, 4, new QTableWidgetItem(f.dllName));
            if (!lastSelectedFunction_.isEmpty() && f.name == lastSelectedFunction_) {
                restoreRow = i;
            }
        }
        if (restoreRow >= 0) {
            functionTable_->selectRow(restoreRow);
        } else if (functionTable_->rowCount() > 0) {
            functionTable_->selectRow(0);
        }
    });

    connect(functionTable_, &QTableWidget::itemSelectionChanged, this, [this] {
        const int row = functionTable_->currentRow();
        if (row < 0) return;
        auto* fnItem = functionTable_->item(row, 0);
        if (fnItem) {
            lastSelectedFunction_ = fnItem->text();
        }
    });

    connect(functionTable_, &QTableWidget::cellDoubleClicked, this, [this](int row, int) {
        if (row < 0 || currentPid_ == 0) {
            return;
        }
        if (!injectedPids_.contains(currentPid_)) {
            QString injectErr;
            if (!bridge_.injectMonitorDll(currentPid_, &injectErr)) {
                showPrompt(PromptKind::Error, QStringLiteral("自动注入失败"), injectErr);
                return;
            }
            injectedPids_.insert(currentPid_);
            pipeStatusLabel_->setText(QStringLiteral("管道: 已注入，等待连接"));
        }
        if (!bridge_.monitorStarted()) {
            QString startErr;
            if (!bridge_.startMonitor(&startErr)) {
                showPrompt(PromptKind::Error, QStringLiteral("监控启动失败"), startErr);
                return;
            }
            startMonitorBtn_->setEnabled(false);
            stopMonitorBtn_->setEnabled(true);
            monitorStatusLabel_->setText(QStringLiteral("监控线程: 运行中"));
            if (!pipeConnected_) {
                pipeStatusLabel_->setText(QStringLiteral("管道: 等待客户端连接"));
            }
        }
        auto* dllItem = functionTable_->item(row, 4);
        auto* fnItem = functionTable_->item(row, 0);
        auto* hookItem = functionTable_->item(row, 3);
        if (!dllItem || !fnItem || !hookItem) {
            return;
        }
        const QString dll = dllItem->text();
        const QString fn = fnItem->text();
        const bool isHooked = (hookItem->text() == QStringLiteral("已Hook"));

        QString err;
        bool ok = false;
        if (isHooked) {
            ok = bridge_.unsetHook(currentPid_, dll, fn, &err);
        } else {
            ok = bridge_.setHook(currentPid_, dll, fn, &err);
        }
        if (!ok) {
            showPrompt(PromptKind::Error, isHooked ? QStringLiteral("UnSetHook 失败") : QStringLiteral("SetHook 失败"), err);
            return;
        }
        hookItem->setText(isHooked ? QStringLiteral("未Hook") : QStringLiteral("已Hook"));
        targetStatusLabel_->setText((isHooked ? QStringLiteral("目标: 已取消 Hook ") : QStringLiteral("目标: 已设置 Hook ")) + dll + "!" + fn);
    });

    connect(functionTable_->horizontalHeader(), &QHeaderView::sectionDoubleClicked, this, [this](int section) {
        if (section != 3 || currentPid_ == 0) {
            return;
        }
        if (!injectedPids_.contains(currentPid_)) {
            QString injectErr;
            if (!bridge_.injectMonitorDll(currentPid_, &injectErr)) {
                showPrompt(PromptKind::Error, QStringLiteral("自动注入失败"), injectErr);
                return;
            }
            injectedPids_.insert(currentPid_);
            pipeStatusLabel_->setText(QStringLiteral("管道: 已注入，等待连接"));
        }
        if (!bridge_.monitorStarted()) {
            QString startErr;
            if (!bridge_.startMonitor(&startErr)) {
                showPrompt(PromptKind::Error, QStringLiteral("监控启动失败"), startErr);
                return;
            }
            startMonitorBtn_->setEnabled(false);
            stopMonitorBtn_->setEnabled(true);
            monitorStatusLabel_->setText(QStringLiteral("监控线程: 运行中"));
            if (!pipeConnected_) {
                pipeStatusLabel_->setText(QStringLiteral("管道: 等待客户端连接"));
            }
        }

        QVector<int> rows;
        bool hasUnhooked = false;
        for (int row = 0; row < functionTable_->rowCount(); ++row) {
            if (functionTable_->isRowHidden(row)) continue;
            rows.push_back(row);
            auto* hookItem = functionTable_->item(row, 3);
            if (hookItem && hookItem->text() != QStringLiteral("已Hook")) {
                hasUnhooked = true;
            }
        }
        if (rows.isEmpty()) {
            showPrompt(PromptKind::Warn, QStringLiteral("无可操作项"), QStringLiteral("当前没有可见函数可批量处理。"));
            return;
        }

        const bool setHook = hasUnhooked;
        int success = 0;
        int fail = 0;
        functionTable_->setUpdatesEnabled(false);
        for (int row : rows) {
            auto* dllItem = functionTable_->item(row, 4);
            auto* fnItem = functionTable_->item(row, 0);
            auto* hookItem = functionTable_->item(row, 3);
            if (!dllItem || !fnItem || !hookItem) {
                ++fail;
                continue;
            }
            const QString dll = dllItem->text();
            const QString fn = fnItem->text();
            QString err;
            bool ok = setHook ? bridge_.setHook(currentPid_, dll, fn, &err)
                              : bridge_.unsetHook(currentPid_, dll, fn, &err);
            if (ok) {
                hookItem->setText(setHook ? QStringLiteral("已Hook") : QStringLiteral("未Hook"));
                ++success;
            } else {
                ++fail;
            }
        }
        functionTable_->setUpdatesEnabled(true);
        functionTable_->viewport()->update();

        showPrompt(PromptKind::Info,
                   setHook ? QStringLiteral("批量 Hook 完成") : QStringLiteral("批量取消 Hook 完成"),
                   QStringLiteral("处理范围：当前可见函数\n成功 %1 条，失败 %2 条").arg(success).arg(fail));
    });

    connect(searchEdit_, &QLineEdit::textChanged, this, [this](const QString&) {
        applySearch();
    });
    connect(searchScopeCombo_, &QComboBox::currentIndexChanged, this, [this](int) {
        applySearch();
    });

    connect(&bridge_, &ApiMonitorBridge::hookTriggered, this, [this](const QString& dll, const QString& func, quint64 addr) {
        appendLog(dll, func, addr);
    });
}

void UiPreviewWindow::refreshProcesses() {
    QString err;
    processes_ = bridge_.loadProcesses(&err);
    if (!err.isEmpty()) {
        showPrompt(PromptKind::Error, QStringLiteral("读取进程失败"), err);
    }

    processTable_->setSortingEnabled(false);
    processTable_->setRowCount(processes_.size());
    for (int i = 0; i < processes_.size(); ++i) {
        processTable_->setItem(i, 0, new QTableWidgetItem(QString::number(processes_[i].pid)));
        processTable_->setItem(i, 1, new QTableWidgetItem(processes_[i].name));
        processTable_->setItem(i, 2, new QTableWidgetItem(processes_[i].path));
    }
    if (!processes_.isEmpty()) {
        processTable_->selectRow(0);
    }
    applySearch();
}

void UiPreviewWindow::loadModulesForSelectedProcess() {
    const int row = processTable_->currentRow();
    if (row < 0 || row >= processTable_->rowCount()) {
        showPrompt(PromptKind::Warn, QStringLiteral("提示"), QStringLiteral("请先选择进程。"));
        return;
    }
    auto* pidItem = processTable_->item(row, 0);
    if (!pidItem) {
        return;
    }
    bool ok = false;
    const DWORD pid = pidItem->text().toULong(&ok);
    if (!ok || pid == 0) {
        showPrompt(PromptKind::Warn, QStringLiteral("提示"), QStringLiteral("无效的进程 PID。"));
        return;
    }
    currentPid_ = pid;

    QString err;
    modules_ = bridge_.loadModules(currentPid_, &err);
    if (!err.isEmpty()) {
        showPrompt(PromptKind::Error, QStringLiteral("读取模块失败"), err);
        return;
    }
    renderModulesAndFunctions();
}

void UiPreviewWindow::renderModulesAndFunctions() {
    moduleTree_->clear();
    currentFunctions_.clear();

    QTreeWidgetItem* toSelect = nullptr;
    for (const auto& m : modules_) {
        auto* item = new QTreeWidgetItem(QStringList{
            m.name,
            QString::number(m.functions.size()),
            QStringLiteral("0x%1").arg(m.baseAddr, 0, 16).toUpper()});
        moduleTree_->addTopLevelItem(item);
        if (!lastSelectedModule_.isEmpty() && m.name.compare(lastSelectedModule_, Qt::CaseInsensitive) == 0) {
            toSelect = item;
        }
    }

    if (moduleTree_->topLevelItemCount() > 0) {
        moduleTree_->setCurrentItem(toSelect ? toSelect : moduleTree_->topLevelItem(0));
    } else {
        functionTable_->setRowCount(0);
    }
    applySearch();
}

void UiPreviewWindow::appendLog(const QString& dll, const QString& func, quint64 addr) {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (lastLogMs_ != 0 && (now - lastLogMs_) < 20) {
        ++skippedLogCount_;
        return;
    }
    lastLogMs_ = now;

    if (skippedLogCount_ > 0) {
        const int infoRow = eventTable_->rowCount();
        eventTable_->insertRow(infoRow);
        eventTable_->setItem(infoRow, 0, new QTableWidgetItem(QDateTime::currentDateTime().toString("HH:mm:ss.zzz")));
        eventTable_->setItem(infoRow, 1, new QTableWidgetItem(QStringLiteral("-")));
        eventTable_->setItem(infoRow, 2, new QTableWidgetItem(QStringLiteral("系统")));
        eventTable_->setItem(infoRow, 3, new QTableWidgetItem(QStringLiteral("高频事件已折叠 %1 条").arg(skippedLogCount_)));
        eventTable_->setItem(infoRow, 4, new QTableWidgetItem(QStringLiteral("-")));
        skippedLogCount_ = 0;
    }

    const int row = eventTable_->rowCount();
    if (!pipeConnected_) {
        pipeConnected_ = true;
        pipeStatusLabel_->setText(QStringLiteral("管道: 已连接（正在接收事件）"));
    }
    eventTable_->insertRow(row);
    eventTable_->setItem(row, 0, new QTableWidgetItem(QDateTime::currentDateTime().toString("HH:mm:ss.zzz")));
    eventTable_->setItem(row, 1, new QTableWidgetItem(QString::number(currentPid_)));
    eventTable_->setItem(row, 2, new QTableWidgetItem(dll));
    eventTable_->setItem(row, 3, new QTableWidgetItem(func));
    eventTable_->setItem(row, 4, new QTableWidgetItem(QStringLiteral("0x%1").arg(addr, 0, 16).toUpper()));
    while (eventTable_->rowCount() > 2000) {
        eventTable_->removeRow(0);
    }
    eventTable_->scrollToBottom();
}

bool UiPreviewWindow::ensureSelection(QString* dllOut, QString* funcOut) const {
    const int row = functionTable_->currentRow();
    if (row < 0 || row >= functionTable_->rowCount()) {
        return false;
    }
    const auto* dllItem = functionTable_->item(row, 4);
    const auto* funcItem = functionTable_->item(row, 0);
    if (!dllItem || !funcItem) {
        return false;
    }
    *dllOut = dllItem->text();
    *funcOut = funcItem->text();
    return true;
}

void UiPreviewWindow::applySearch() {
    const QString keyword = searchEdit_ ? searchEdit_->text() : QString();
    const int scopeCode = searchScopeCombo_ ? searchScopeCombo_->currentData().toInt() : static_cast<int>(SearchScope::All);
    if (scopeCode == 99) {
        tabs_->setCurrentIndex(1);
        applyEventFilter(keyword);
    } else {
        applyDiscoverFilter(keyword);
    }
}

void UiPreviewWindow::applyDiscoverFilter(const QString& rawText) {
    const QString needle = rawText.trimmed();
    const int scopeCode = searchScopeCombo_ ? searchScopeCombo_->currentData().toInt() : static_cast<int>(SearchScope::All);
    const SearchScope scope = static_cast<SearchScope>(scopeCode);
    const bool empty = needle.isEmpty();

    for (int i = 0; i < processTable_->rowCount(); ++i) {
        auto* nameCell = processTable_->item(i, 1);
        auto* pathCell = processTable_->item(i, 2);
        const QString name = nameCell ? nameCell->text() : QString();
        const QString path = pathCell ? pathCell->text() : QString();
        bool match = true;
        if (!empty && (scope == SearchScope::Process || scope == SearchScope::All)) {
            match = name.contains(needle, Qt::CaseInsensitive) || path.contains(needle, Qt::CaseInsensitive);
        }
        processTable_->setRowHidden(i, !match);
    }

    for (int i = 0; i < moduleTree_->topLevelItemCount(); ++i) {
        auto* item = moduleTree_->topLevelItem(i);
        if (!item) continue;
        bool match = true;
        if (!empty && (scope == SearchScope::Module || scope == SearchScope::All)) {
            const QString n = item->text(0) + " " + item->text(2);
            match = n.contains(needle, Qt::CaseInsensitive);
        }
        item->setHidden(!match);
    }

    for (int row = 0; row < functionTable_->rowCount(); ++row) {
        auto* fn = functionTable_->item(row, 0);
        auto* addr = functionTable_->item(row, 1);
        auto* dll = functionTable_->item(row, 4);
        const QString text = QString("%1 %2 %3")
                                 .arg(fn ? fn->text() : QString())
                                 .arg(dll ? dll->text() : QString())
                                 .arg(addr ? addr->text() : QString());
        bool match = true;
        if (!empty && (scope == SearchScope::Function || scope == SearchScope::All)) {
            match = text.contains(needle, Qt::CaseInsensitive);
        }
        functionTable_->setRowHidden(row, !match);
    }
}

void UiPreviewWindow::applyEventFilter(const QString& rawText) {
    const QString needle = rawText.trimmed();
    const bool empty = needle.isEmpty();
    for (int row = 0; row < eventTable_->rowCount(); ++row) {
        QString rowText;
        for (int col = 0; col < eventTable_->columnCount(); ++col) {
            auto* it = eventTable_->item(row, col);
            if (it) rowText += it->text() + " ";
        }
        const bool match = empty || rowText.contains(needle, Qt::CaseInsensitive);
        eventTable_->setRowHidden(row, !match);
    }
}

void UiPreviewWindow::setDiscoveryControlsEnabled(bool enabled) {
    if (refreshProcessBtn_) refreshProcessBtn_->setEnabled(enabled);
    if (rescanModuleBtn_) rescanModuleBtn_->setEnabled(enabled);
    if (processTable_) processTable_->setEnabled(enabled);
}

void UiPreviewWindow::resetMonitoringUiState() {
    pipeConnected_ = false;
    if (startMonitorBtn_) startMonitorBtn_->setEnabled(true);
    if (stopMonitorBtn_) stopMonitorBtn_->setEnabled(false);
    setDiscoveryControlsEnabled(true);
    if (monitorStatusLabel_) monitorStatusLabel_->setText(QStringLiteral("监控线程: 待命"));
    if (pipeStatusLabel_) pipeStatusLabel_->setText(QStringLiteral("管道: 未注入当前目标"));
}

void UiPreviewWindow::markAllFunctionsUnhooked() {
    for (auto& module : modules_) {
        for (auto& function : module.functions) {
            function.hooked = false;
        }
    }
    for (auto& function : currentFunctions_) {
        function.hooked = false;
    }
    for (int row = 0; row < functionTable_->rowCount(); ++row) {
        auto* hookItem = functionTable_->item(row, 3);
        if (hookItem) {
            hookItem->setText(QStringLiteral("未Hook"));
        }
    }
}

int UiPreviewWindow::findProcessRowByPid(DWORD pid) const {
    for (int i = 0; i < processTable_->rowCount(); ++i) {
        auto* pidItem = processTable_->item(i, 0);
        if (!pidItem) continue;
        bool ok = false;
        DWORD rowPid = pidItem->text().toULong(&ok);
        if (ok && rowPid == pid) {
            return i;
        }
    }
    return -1;
}

void UiPreviewWindow::showPrompt(PromptKind kind, const QString& title, const QString& text) const {
    QDialog dlg(const_cast<UiPreviewWindow*>(this));
    dlg.setWindowTitle(title);
    dlg.setModal(true);
    dlg.setMinimumWidth(520);
    dlg.setStyleSheet(
        "QDialog { background:#0e1622; border:1px solid #29405e; }"
        "QLabel#Title { color:#e8f2ff; font-size:18px; font-weight:700; }"
        "QLabel#Body { color:#c9daef; font-size:14px; }"
        "QLabel#Icon { font-size:30px; font-weight:700; }"
        "QPushButton { background:#2463c7; color:#fff; border:1px solid #2b75e5; border-radius:8px; padding:8px 18px; font-weight:600; }"
        "QPushButton:hover { background:#2d78ea; }"
    );
    auto *layout = new QVBoxLayout(&dlg);
    layout->setContentsMargins(16, 14, 16, 14);
    layout->setSpacing(10);

    auto *titleLabel = new QLabel(title, &dlg);
    titleLabel->setObjectName("Title");
    layout->addWidget(titleLabel);

    auto *content = new QHBoxLayout();
    auto *iconLabel = new QLabel(&dlg);
    iconLabel->setObjectName("Icon");
    auto *bodyLabel = new QLabel(text, &dlg);
    bodyLabel->setObjectName("Body");
    bodyLabel->setWordWrap(true);

    if (kind == PromptKind::Info) {
        iconLabel->setText(QStringLiteral("i"));
        iconLabel->setStyleSheet("color:#45a2ff;");
    } else if (kind == PromptKind::Warn) {
        iconLabel->setText(QStringLiteral("!"));
        iconLabel->setStyleSheet("color:#ffb547;");
    } else {
        iconLabel->setText(QStringLiteral("x"));
        iconLabel->setStyleSheet("color:#ff6b6b;");
    }
    content->addWidget(iconLabel);
    content->addWidget(bodyLabel, 1);
    layout->addLayout(content);

    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok, &dlg);
    connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    layout->addWidget(buttons);
    dlg.exec();
}

bool UiPreviewWindow::eventFilter(QObject* watched, QEvent* event) {
    if ((watched == topBar_) &&
        (event->type() == QEvent::MouseButtonPress ||
         event->type() == QEvent::MouseButtonDblClick ||
         event->type() == QEvent::MouseMove ||
         event->type() == QEvent::MouseButtonRelease)) {
        auto* me = static_cast<QMouseEvent*>(event);
        if (event->type() == QEvent::MouseButtonDblClick && me->button() == Qt::LeftButton) {
            QWidget* child = topBar_->childAt(me->position().toPoint());
            if (!(qobject_cast<QPushButton*>(child) || qobject_cast<QLineEdit*>(child) || qobject_cast<QComboBox*>(child))) {
                if (isMaximized()) {
                    showNormal();
                    if (maxBtn_) maxBtn_->setText(QStringLiteral("□"));
                } else {
                    showMaximized();
                    if (maxBtn_) maxBtn_->setText(QStringLiteral("❐"));
                }
                return true;
            }
        }
        if (event->type() == QEvent::MouseButtonPress && me->button() == Qt::LeftButton) {
            QWidget* child = topBar_->childAt(me->position().toPoint());
            if (qobject_cast<QPushButton*>(child) || qobject_cast<QLineEdit*>(child) || qobject_cast<QComboBox*>(child)) {
                return false;
            }
            if (isMaximized()) {
                showNormal();
                if (maxBtn_) maxBtn_->setText(QStringLiteral("□"));
                const QPoint cursorPos = me->globalPosition().toPoint();
                const int grabX = qMax(0, qMin(width() - 1, cursorPos.x() - this->x()));
                moveOffset_ = QPoint(grabX, me->position().toPoint().y());
            } else {
                moveOffset_ = me->globalPosition().toPoint() - frameGeometry().topLeft();
            }
            movingWindow_ = true;
            return true;
        }
        if (event->type() == QEvent::MouseMove && movingWindow_ && (me->buttons() & Qt::LeftButton)) {
            move(me->globalPosition().toPoint() - moveOffset_);
            return true;
        }
        if (event->type() == QEvent::MouseButtonRelease && me->button() == Qt::LeftButton) {
            movingWindow_ = false;
            return true;
        }
    }
    return QMainWindow::eventFilter(watched, event);
}
