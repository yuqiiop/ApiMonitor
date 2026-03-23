#pragma once

#include "ApiMonitorBridge.h"

#include <QMainWindow>
#include <QSet>
#include <QPoint>

class QLabel;
class QLineEdit;
class QComboBox;
class QFrame;
class QTableWidget;
class QTreeWidget;
class QTabWidget;
class QPushButton;
class QEvent;
class QObject;

class UiPreviewWindow final : public QMainWindow {
    Q_OBJECT

public:
    explicit UiPreviewWindow(QWidget* parent = nullptr);

private:
    enum class PromptKind { Info, Warn, Error };
    enum class SearchScope { Process, Module, Function, All };
    void buildUi();
    void wireSignals();
    void refreshProcesses();
    void loadModulesForSelectedProcess();
    void renderModulesAndFunctions();
    void appendLog(const QString& dll, const QString& func, quint64 addr);
    bool ensureSelection(QString* dllOut, QString* funcOut) const;
    void applySearch();
    void applyDiscoverFilter(const QString& rawText);
    void applyEventFilter(const QString& rawText);
    void setDiscoveryControlsEnabled(bool enabled);
    void resetMonitoringUiState();
    void markAllFunctionsUnhooked();
    int findProcessRowByPid(DWORD pid) const;
    void showPrompt(PromptKind kind, const QString& title, const QString& text) const;
    bool eventFilter(QObject* watched, QEvent* event) override;

    ApiMonitorBridge bridge_;
    QVector<ProcessEntry> processes_;
    QVector<ModuleEntry> modules_;
    QVector<FunctionEntry> currentFunctions_;
    QString lastSelectedModule_;
    QString lastSelectedFunction_;
    QSet<DWORD> injectedPids_;
    qint64 lastLogMs_ = 0;
    int skippedLogCount_ = 0;
    bool pipeConnected_ = false;
    DWORD currentPid_ = 0;

    QTabWidget* tabs_ = nullptr;
    QTableWidget* processTable_ = nullptr;
    QTreeWidget* moduleTree_ = nullptr;
    QTableWidget* functionTable_ = nullptr;
    QTableWidget* eventTable_ = nullptr;
    QLineEdit* searchEdit_ = nullptr;
    QComboBox* searchScopeCombo_ = nullptr;
    QFrame* topBar_ = nullptr;
    QPushButton* minBtn_ = nullptr;
    QPushButton* maxBtn_ = nullptr;
    QPushButton* closeBtn_ = nullptr;
    QPushButton* refreshProcessBtn_ = nullptr;
    QPushButton* rescanModuleBtn_ = nullptr;
    QPushButton* startMonitorBtn_ = nullptr;
    QPushButton* stopMonitorBtn_ = nullptr;

    QLabel* pipeStatusLabel_ = nullptr;
    QLabel* monitorStatusLabel_ = nullptr;
    QLabel* targetStatusLabel_ = nullptr;

    bool movingWindow_ = false;
    QPoint moveOffset_;
};
