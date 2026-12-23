#pragma once

#include "ProtocolClient.h"

#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QList>
#include <QMainWindow>
#include <QString>
#include <QStringList>
#include <functional>

class QCheckBox;
class QComboBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPlainTextEdit;
class QPushButton;
class QSpinBox;
class QTableWidget;
class QTabWidget;
class QTimer;
class QTreeWidget;
class QTreeWidgetItem;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private:
    using ReplyHandler = std::function<void(const QJsonObject&)>;

    void buildUi();
    void bindSignals();
    void call(const QString& cmd, const QJsonObject& params, ReplyHandler handler);
    void appendLog(const QString& text);
    void showError(const QJsonObject& reply);
    void setConnectedUi(bool connected);
    void setBusyUi(bool busy);
    void refreshAll();
    void refreshProjects();
    void refreshCurrentProject(bool reloadTasks = true);
    void refreshTasks();
    void refreshNodes();
    void refreshBindings();
    void refreshOutputs(const QJsonArray& ports, int serial);
    QString outputLabel(const QJsonObject& variable) const;
    void loadPorts(const QJsonObject& node);
    void editDefault(bool clear);
    QJsonObject selectedPort() const;
    void refreshVariables();
    void refreshRun();
    void refreshLog();
    void refreshNodeTypes();
    void fillVariableTable(QTableWidget* table, const QJsonArray& variables, const QString& scope);
    QString currentProjectId() const;
    QString selectedTaskId() const;
    QString selectedNodeId() const;
    QJsonObject scopeParams(const QString& scope) const;
    QJsonValue parseTypedValue(const QString& type, const QString& text, bool* ok) const;
    QString displayValue(const QJsonValue& value) const;
    void onTreeChanged();
    void createProject();
    void openProject();
    void saveProject();
    void closeProject();
    void renameProject();
    void createTask();
    void removeTask();
    void toggleTaskSelected();
    void initializeTask();
    void releaseTask();
    void createNode();
    void createNodeOfType(const QString& key);
    void removeNode();
    void renameNode();
    void initializeNode();
    void releaseNode();
    void bindNode();
    void configureNode();
    void unbindNode();
    void createVariable(const QString& scope);
    void changeVariable(const QString& command);
    void startRun(const QString& scope, const QString& mode);
    void stopRun();
    void applyLog();
    void reloadLog();
    void writeLog();

    ProtocolClient client_;
    QHash<QString, ReplyHandler> handlers_;
    QTimer* pollTimer_ = nullptr;

    QLabel* connectionLabel_ = nullptr;
    QTabWidget* tabs_ = nullptr;
    QTreeWidget* tree_ = nullptr;
    QLabel* nodeTitle_ = nullptr;
    QLabel* nodeName_ = nullptr;
    QLabel* nodeType_ = nullptr;
    QLabel* nodeState_ = nullptr;
    QLabel* nodeTask_ = nullptr;
    QTableWidget* bindingTable_ = nullptr;
    QComboBox* portGroup_ = nullptr;
    QLabel* portWarning_ = nullptr;
    QWidget* defaultActions_ = nullptr;
    QJsonObject portNode_;
    QJsonArray taskNodes_;
    int portSerial_ = 0;
    QLabel* projectIdLabel_ = nullptr;
    QLabel* projectNameLabel_ = nullptr;
    QLabel* projectPathLabel_ = nullptr;
    QLabel* projectDirtyLabel_ = nullptr;
    QTableWidget* projectVarTable_ = nullptr;
    QTableWidget* taskVarTable_ = nullptr;
    QLabel* runIdLabel_ = nullptr;
    QLabel* runScopeLabel_ = nullptr;
    QLabel* runModeLabel_ = nullptr;
    QLabel* runStateLabel_ = nullptr;
    QTableWidget* runHistory_ = nullptr;
    QComboBox* logLevel_ = nullptr;
    QCheckBox* logConsole_ = nullptr;
    QLineEdit* logFile_ = nullptr;
    QComboBox* logRoll_ = nullptr;
    QLineEdit* logMaxBytes_ = nullptr;
    QSpinBox* logMaxFiles_ = nullptr;
    QComboBox* writeLevel_ = nullptr;
    QLineEdit* writeMessage_ = nullptr;
    QPlainTextEdit* trafficLog_ = nullptr;
    QLabel* statusRun_ = nullptr;
    QLabel* statusProject_ = nullptr;
    QLabel* statusVersion_ = nullptr;
    QList<QPushButton*> editButtons_;
    QPushButton* runOnceButton_ = nullptr;
    QPushButton* runLoopButton_ = nullptr;
    QPushButton* stopButton_ = nullptr;
    QPushButton* nodeRunButton_ = nullptr;

    QString projectId_;
    QString taskId_;
    QString nodeId_;
    QString runId_;
    QStringList typeKeys_;
    QTreeWidget* toolbox_ = nullptr;
    QHash<QString, QJsonObject> tools_;
    bool busy_ = false;
    int refreshSerial_ = 0;
    int variableSerial_ = 0;
};
