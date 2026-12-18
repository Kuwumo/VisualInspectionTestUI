#include "MainWindow.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonValue>
#include <QLabel>
#include <QLineEdit>
#include <QMenuBar>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>
#include <QVBoxLayout>

namespace {
QTableWidget* makeTable(const QStringList& headers)
{
    auto* table = new QTableWidget(0, headers.size());
    table->setHorizontalHeaderLabels(headers);
    table->horizontalHeader()->setStretchLastSection(true);
    table->verticalHeader()->setVisible(false);
    table->setSelectionBehavior(QAbstractItemView::SelectRows);
    table->setSelectionMode(QAbstractItemView::SingleSelection);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    return table;
}

QString jsonText(const QJsonObject& object)
{
    return QString::fromUtf8(QJsonDocument(object).toJson(QJsonDocument::Compact));
}
}

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    buildUi();
    bindSignals();
    setConnectedUi(false);
    client_.connectToService(QStringLiteral("127.0.0.1"), 7777);
}

void MainWindow::buildUi()
{
    setWindowTitle(QStringLiteral("VisualInspection Runtime 控制台"));
    resize(1280, 800);

    auto* fileMenu = menuBar()->addMenu(QStringLiteral("工程"));
    fileMenu->addAction(QStringLiteral("新建工程"), this, &MainWindow::createProject);
    fileMenu->addAction(QStringLiteral("打开工程"), this, &MainWindow::openProject);
    fileMenu->addAction(QStringLiteral("保存工程"), this, &MainWindow::saveProject);
    fileMenu->addAction(QStringLiteral("工程更名"), this, &MainWindow::renameProject);
    fileMenu->addAction(QStringLiteral("关闭工程"), this, &MainWindow::closeProject);

    auto* taskMenu = menuBar()->addMenu(QStringLiteral("任务"));
    taskMenu->addAction(QStringLiteral("新建任务"), this, &MainWindow::createTask);
    taskMenu->addAction(QStringLiteral("切换选中"), this, &MainWindow::toggleTaskSelected);
    taskMenu->addAction(QStringLiteral("初始化任务"), this, &MainWindow::initializeTask);
    taskMenu->addAction(QStringLiteral("释放任务"), this, &MainWindow::releaseTask);
    taskMenu->addAction(QStringLiteral("删除任务"), this, &MainWindow::removeTask);

    auto* nodeMenu = menuBar()->addMenu(QStringLiteral("节点"));
    nodeMenu->addAction(QStringLiteral("新建节点"), this, &MainWindow::createNode);
    nodeMenu->addAction(QStringLiteral("节点改名"), this, &MainWindow::renameNode);
    nodeMenu->addAction(QStringLiteral("初始化节点"), this, &MainWindow::initializeNode);
    nodeMenu->addAction(QStringLiteral("释放节点"), this, &MainWindow::releaseNode);
    nodeMenu->addAction(QStringLiteral("绑定槽位"), this, &MainWindow::bindNode);
    nodeMenu->addAction(QStringLiteral("解除绑定"), this, &MainWindow::unbindNode);
    nodeMenu->addAction(QStringLiteral("删除节点"), this, &MainWindow::removeNode);

    auto* runMenu = menuBar()->addMenu(QStringLiteral("执行"));
    runMenu->addAction(QStringLiteral("执行一次"), this, [this] { startRun(QStringLiteral("project"), QStringLiteral("once")); });
    runMenu->addAction(QStringLiteral("循环执行"), this, [this] { startRun(QStringLiteral("project"), QStringLiteral("loop")); });
    runMenu->addAction(QStringLiteral("停止执行"), this, &MainWindow::stopRun);

    auto* logMenu = menuBar()->addMenu(QStringLiteral("日志"));
    logMenu->addAction(QStringLiteral("应用更改"), this, &MainWindow::applyLog);
    logMenu->addAction(QStringLiteral("重新加载"), this, &MainWindow::reloadLog);

    auto* toolbar = addToolBar(QStringLiteral("工具"));
    toolbar->setMovable(false);
    toolbar->addAction(QStringLiteral("重新连接"), this, [this] {
        client_.connectToService(QStringLiteral("127.0.0.1"), 7777);
    });
    toolbar->addAction(QStringLiteral("新建工程"), this, &MainWindow::createProject);
    toolbar->addAction(QStringLiteral("打开工程"), this, &MainWindow::openProject);
    toolbar->addAction(QStringLiteral("保存工程"), this, &MainWindow::saveProject);
    toolbar->addSeparator();
    runOnceButton_ = new QPushButton(QStringLiteral("执行一次"));
    runLoopButton_ = new QPushButton(QStringLiteral("循环执行"));
    stopButton_ = new QPushButton(QStringLiteral("停止执行"));
    toolbar->addWidget(runOnceButton_);
    toolbar->addWidget(runLoopButton_);
    toolbar->addWidget(stopButton_);

    connectionLabel_ = new QLabel(QStringLiteral("未连接"));
    statusBar()->addPermanentWidget(connectionLabel_);

    tabs_ = new QTabWidget;
    auto* editPage = new QWidget;
    auto* editLayout = new QHBoxLayout(editPage);
    auto* splitter = new QSplitter;

    tree_ = new QTreeWidget;
    tree_->setHeaderLabel(QStringLiteral("工程结构"));
    tree_->setMinimumWidth(240);

    auto* center = new QWidget;
    auto* centerLayout = new QVBoxLayout(center);
    nodeTitle_ = new QLabel(QStringLiteral("未选择节点"));
    auto* nodeForm = new QFormLayout;
    nodeName_ = new QLabel(QStringLiteral("—"));
    nodeType_ = new QLabel(QStringLiteral("—"));
    nodeState_ = new QLabel(QStringLiteral("—"));
    nodeTask_ = new QLabel(QStringLiteral("—"));
    nodeForm->addRow(QStringLiteral("显示名"), nodeName_);
    nodeForm->addRow(QStringLiteral("类型键"), nodeType_);
    nodeForm->addRow(QStringLiteral("状态"), nodeState_);
    nodeForm->addRow(QStringLiteral("任务"), nodeTask_);
    auto* nodeActions = new QHBoxLayout;
    auto* initNodeButton = new QPushButton(QStringLiteral("初始化节点"));
    auto* releaseNodeButton = new QPushButton(QStringLiteral("释放节点"));
    nodeRunButton_ = new QPushButton(QStringLiteral("执行节点"));
    auto* bindButton = new QPushButton(QStringLiteral("绑定槽位"));
    auto* unbindButton = new QPushButton(QStringLiteral("解除绑定"));
    nodeActions->addWidget(initNodeButton);
    nodeActions->addWidget(releaseNodeButton);
    nodeActions->addWidget(nodeRunButton_);
    nodeActions->addWidget(bindButton);
    nodeActions->addWidget(unbindButton);
    nodeActions->addStretch();
    bindingTable_ = makeTable({QStringLiteral("方向"), QStringLiteral("槽位"), QStringLiteral("变量")});
    centerLayout->addWidget(nodeTitle_);
    centerLayout->addLayout(nodeForm);
    centerLayout->addLayout(nodeActions);
    centerLayout->addWidget(new QLabel(QStringLiteral("已绑定槽位")));
    centerLayout->addWidget(bindingTable_);

    auto* inspect = new QWidget;
    auto* inspectLayout = new QVBoxLayout(inspect);
    auto* projectForm = new QFormLayout;
    projectIdLabel_ = new QLabel(QStringLiteral("—"));
    projectNameLabel_ = new QLabel(QStringLiteral("—"));
    projectPathLabel_ = new QLabel(QStringLiteral("—"));
    projectDirtyLabel_ = new QLabel(QStringLiteral("—"));
    projectForm->addRow(QStringLiteral("编号"), projectIdLabel_);
    projectForm->addRow(QStringLiteral("名称"), projectNameLabel_);
    projectForm->addRow(QStringLiteral("路径"), projectPathLabel_);
    projectForm->addRow(QStringLiteral("修改"), projectDirtyLabel_);
    projectVarTable_ = makeTable({QStringLiteral("名称"), QStringLiteral("类型"), QStringLiteral("值")});
    taskVarTable_ = makeTable({QStringLiteral("名称"), QStringLiteral("类型"), QStringLiteral("值")});
    auto* varActions = new QHBoxLayout;
    auto* addProjectVar = new QPushButton(QStringLiteral("新建工程变量"));
    auto* addTaskVar = new QPushButton(QStringLiteral("新建任务变量"));
    auto* editVar = new QPushButton(QStringLiteral("修改变量"));
    auto* removeVar = new QPushButton(QStringLiteral("删除变量"));
    varActions->addWidget(addProjectVar);
    varActions->addWidget(addTaskVar);
    varActions->addWidget(editVar);
    varActions->addWidget(removeVar);
    inspectLayout->addWidget(new QLabel(QStringLiteral("当前工程")));
    inspectLayout->addLayout(projectForm);
    inspectLayout->addWidget(new QLabel(QStringLiteral("工程变量")));
    inspectLayout->addWidget(projectVarTable_);
    inspectLayout->addWidget(new QLabel(QStringLiteral("任务变量")));
    inspectLayout->addWidget(taskVarTable_);
    inspectLayout->addLayout(varActions);

    splitter->addWidget(tree_);
    splitter->addWidget(center);
    splitter->addWidget(inspect);
    splitter->setStretchFactor(1, 1);
    splitter->setStretchFactor(2, 1);
    editLayout->addWidget(splitter);

    auto* runPage = new QWidget;
    auto* runLayout = new QHBoxLayout(runPage);
    auto* runBox = new QGroupBox(QStringLiteral("当前运行"));
    auto* runForm = new QFormLayout(runBox);
    runIdLabel_ = new QLabel(QStringLiteral("无"));
    runScopeLabel_ = new QLabel(QStringLiteral("—"));
    runModeLabel_ = new QLabel(QStringLiteral("—"));
    runStateLabel_ = new QLabel(QStringLiteral("空闲"));
    runForm->addRow(QStringLiteral("runId"), runIdLabel_);
    runForm->addRow(QStringLiteral("范围"), runScopeLabel_);
    runForm->addRow(QStringLiteral("模式"), runModeLabel_);
    runForm->addRow(QStringLiteral("状态"), runStateLabel_);
    runHistory_ = makeTable({QStringLiteral("runId"), QStringLiteral("目标"), QStringLiteral("模式"), QStringLiteral("状态")});
    runLayout->addWidget(runBox);
    runLayout->addWidget(runHistory_);

    auto* logPage = new QWidget;
    auto* logLayout = new QHBoxLayout(logPage);
    auto* configBox = new QGroupBox(QStringLiteral("生效配置"));
    auto* configForm = new QFormLayout(configBox);
    logLevel_ = new QComboBox;
    logLevel_->addItems({QStringLiteral("trace"), QStringLiteral("debug"), QStringLiteral("info"),
                         QStringLiteral("warn"), QStringLiteral("err"), QStringLiteral("critical")});
    logConsole_ = new QCheckBox(QStringLiteral("输出到控制台"));
    logFile_ = new QLineEdit;
    logRoll_ = new QComboBox;
    logRoll_->addItems({QStringLiteral("off"), QStringLiteral("day"), QStringLiteral("hour")});
    logMaxBytes_ = new QLineEdit;
    logMaxFiles_ = new QSpinBox;
    logMaxFiles_->setRange(1, 200000);
    auto* applyLogButton = new QPushButton(QStringLiteral("应用更改"));
    auto* reloadLogButton = new QPushButton(QStringLiteral("重新加载"));
    configForm->addRow(QStringLiteral("级别"), logLevel_);
    configForm->addRow(QStringLiteral("控制台"), logConsole_);
    configForm->addRow(QStringLiteral("文件"), logFile_);
    configForm->addRow(QStringLiteral("目录滚动"), logRoll_);
    configForm->addRow(QStringLiteral("单文件上限"), logMaxBytes_);
    configForm->addRow(QStringLiteral("备份数"), logMaxFiles_);
    configForm->addRow(applyLogButton);
    configForm->addRow(reloadLogButton);

    auto* writeBox = new QGroupBox(QStringLiteral("写入一条日志"));
    auto* writeForm = new QFormLayout(writeBox);
    writeLevel_ = new QComboBox;
    writeLevel_->addItems({QStringLiteral("warn"), QStringLiteral("info"), QStringLiteral("err"),
                           QStringLiteral("debug"), QStringLiteral("trace"), QStringLiteral("critical")});
    writeMessage_ = new QLineEdit(QStringLiteral("相机未就绪"));
    auto* writeButton = new QPushButton(QStringLiteral("写入日志"));
    writeForm->addRow(QStringLiteral("级别"), writeLevel_);
    writeForm->addRow(QStringLiteral("消息"), writeMessage_);
    writeForm->addRow(writeButton);
    logLayout->addWidget(configBox);
    logLayout->addWidget(writeBox);

    tabs_->addTab(editPage, QStringLiteral("编辑"));
    tabs_->addTab(runPage, QStringLiteral("运行"));
    tabs_->addTab(logPage, QStringLiteral("日志"));

    trafficLog_ = new QPlainTextEdit;
    trafficLog_->setReadOnly(true);
    trafficLog_->setMaximumBlockCount(500);
    trafficLog_->setPlaceholderText(QStringLiteral("连接后显示发出的指令和回复"));

    auto* root = new QWidget;
    auto* rootLayout = new QVBoxLayout(root);
    rootLayout->addWidget(tabs_, 1);
    rootLayout->addWidget(trafficLog_);
    setCentralWidget(root);

    statusRun_ = new QLabel(QStringLiteral("执行器空闲"));
    statusProject_ = new QLabel(QStringLiteral("当前工程 无"));
    statusVersion_ = new QLabel(QStringLiteral("协议 —"));
    statusBar()->addWidget(statusRun_);
    statusBar()->addWidget(statusProject_);
    statusBar()->addPermanentWidget(statusVersion_);

    editButtons_ = {initNodeButton, releaseNodeButton, bindButton, unbindButton,
                    addProjectVar, addTaskVar, editVar, removeVar};
    connect(initNodeButton, &QPushButton::clicked, this, &MainWindow::initializeNode);
    connect(releaseNodeButton, &QPushButton::clicked, this, &MainWindow::releaseNode);
    connect(bindButton, &QPushButton::clicked, this, &MainWindow::bindNode);
    connect(unbindButton, &QPushButton::clicked, this, &MainWindow::unbindNode);
    connect(addProjectVar, &QPushButton::clicked, this, [this] { createVariable(QStringLiteral("project")); });
    connect(addTaskVar, &QPushButton::clicked, this, [this] { createVariable(QStringLiteral("task")); });
    connect(editVar, &QPushButton::clicked, this, &MainWindow::editVariable);
    connect(removeVar, &QPushButton::clicked, this, &MainWindow::removeVariable);
    connect(applyLogButton, &QPushButton::clicked, this, &MainWindow::applyLog);
    connect(reloadLogButton, &QPushButton::clicked, this, &MainWindow::reloadLog);
    connect(writeButton, &QPushButton::clicked, this, &MainWindow::writeLog);
}

void MainWindow::bindSignals()
{
    pollTimer_ = new QTimer(this);
    pollTimer_->setInterval(400);
    connect(pollTimer_, &QTimer::timeout, this, [this] {
        if (client_.isConnected()) {
            refreshRun();
            call(QStringLiteral("system.status"), {}, [this](const QJsonObject& reply) {
                if (!reply.value(QStringLiteral("ok")).toBool()) {
                    return;
                }
                const QJsonObject result = reply.value(QStringLiteral("result")).toObject();
                const bool busy = !result.value(QStringLiteral("activeRunId")).isNull();
                setBusyUi(busy);
                if (!busy && busy_) {
                    refreshAll();
                }
            });
        }
    });

    connect(&client_, &ProtocolClient::connected, this, [this] {
        setConnectedUi(true);
        appendLog(QStringLiteral("已连接 127.0.0.1:7777"));
        refreshAll();
        pollTimer_->start();
    });
    connect(&client_, &ProtocolClient::disconnected, this, [this] {
        pollTimer_->stop();
        handlers_.clear();
        setConnectedUi(false);
        appendLog(QStringLiteral("连接已断开"));
    });
    connect(&client_, &ProtocolClient::transportError, this, [this](const QString& message) {
        appendLog(QStringLiteral("传输错误: %1").arg(message));
        connectionLabel_->setText(QStringLiteral("连接失败"));
    });
    connect(&client_, &ProtocolClient::requestSent, this, [this](const QString& id, const QString& cmd, const QJsonObject& request) {
        appendLog(QStringLiteral("→ %1 %2 %3").arg(id, cmd, jsonText(request)));
    });
    connect(&client_, &ProtocolClient::replyReceived, this, [this](const QString& id, const QJsonObject& reply) {
        appendLog(QStringLiteral("← %1").arg(jsonText(reply)));
        if (reply.value(QStringLiteral("error")).toObject().value(QStringLiteral("code")).toString()
            == QStringLiteral("SERVER_BUSY")) {
            QMessageBox::warning(this, QStringLiteral("服务忙"), QStringLiteral("已有控制连接，请关闭另一个客户端后重连。"));
            return;
        }
        const auto handler = handlers_.take(id);
        if (!reply.value(QStringLiteral("ok")).toBool()) {
            showError(reply);
            return;
        }
        if (handler) {
            handler(reply);
        }
    });
    connect(tree_, &QTreeWidget::itemSelectionChanged, this, &MainWindow::onTreeChanged);
    connect(runOnceButton_, &QPushButton::clicked, this, [this] { startRun(QStringLiteral("project"), QStringLiteral("once")); });
    connect(runLoopButton_, &QPushButton::clicked, this, [this] { startRun(QStringLiteral("project"), QStringLiteral("loop")); });
    connect(stopButton_, &QPushButton::clicked, this, &MainWindow::stopRun);
    connect(nodeRunButton_, &QPushButton::clicked, this, [this] { startRun(QStringLiteral("node"), QStringLiteral("once")); });
}

void MainWindow::call(const QString& cmd, const QJsonObject& params, ReplyHandler handler)
{
    if (!client_.isConnected()) {
        appendLog(QStringLiteral("尚未连接，未发送 %1").arg(cmd));
        return;
    }
    const QString id = client_.send(cmd, params);
    handlers_.insert(id, std::move(handler));
}

void MainWindow::appendLog(const QString& text)
{
    trafficLog_->appendPlainText(text);
}

void MainWindow::showError(const QJsonObject& reply)
{
    const QJsonObject error = reply.value(QStringLiteral("error")).toObject();
    const QString code = error.value(QStringLiteral("code")).toString();
    const QString message = error.value(QStringLiteral("message")).toString();
    statusBar()->showMessage(QStringLiteral("%1: %2").arg(code, message), 6000);
}

void MainWindow::setConnectedUi(bool connected)
{
    connectionLabel_->setText(connected ? QStringLiteral("已连接 127.0.0.1:7777")
                                        : QStringLiteral("未连接 127.0.0.1:7777"));
}

void MainWindow::setBusyUi(bool busy)
{
    busy_ = busy;
    statusRun_->setText(busy ? QStringLiteral("执行器运行中") : QStringLiteral("执行器空闲"));
    runOnceButton_->setEnabled(!busy);
    runLoopButton_->setEnabled(!busy);
    nodeRunButton_->setEnabled(!busy);
    stopButton_->setEnabled(busy);
    for (QPushButton* button : editButtons_) {
        button->setEnabled(!busy);
    }
}

void MainWindow::refreshAll()
{
    ++refreshSerial_;
    call(QStringLiteral("system.ping"), {}, [](const QJsonObject&) {});
    call(QStringLiteral("system.version"), {}, [this](const QJsonObject& reply) {
        const QJsonObject result = reply.value(QStringLiteral("result")).toObject();
        statusVersion_->setText(QStringLiteral("协议 v%1 · VICore %2")
                                    .arg(result.value(QStringLiteral("protocol")).toInt())
                                    .arg(result.value(QStringLiteral("coreVersion")).toString()));
    });
    refreshNodeTypes();
    refreshProjects();
    refreshRun();
    refreshLog();
}

void MainWindow::refreshNodeTypes()
{
    call(QStringLiteral("node.types"), {}, [this](const QJsonObject& reply) {
        typeKeys_.clear();
        const QJsonArray keys = reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("typeKeys")).toArray();
        for (const QJsonValue& key : keys) {
            typeKeys_.append(key.toString());
        }
    });
}

void MainWindow::refreshProjects()
{
    const int serial = refreshSerial_;
    call(QStringLiteral("project.list"), {}, [this, serial](const QJsonObject& reply) {
        if (serial != refreshSerial_) {
            return;
        }
        const QJsonObject result = reply.value(QStringLiteral("result")).toObject();
        projectId_ = result.value(QStringLiteral("currentProjectId")).toString();
        tree_->clear();
        const QJsonArray projects = result.value(QStringLiteral("projects")).toArray();
        QTreeWidgetItem* currentItem = nullptr;
        for (const QJsonValue& value : projects) {
            const QJsonObject project = value.toObject();
            auto* item = new QTreeWidgetItem(tree_, {project.value(QStringLiteral("name")).toString()});
            item->setData(0, Qt::UserRole, QStringLiteral("project"));
            item->setData(0, Qt::UserRole + 1, project.value(QStringLiteral("projectId")).toString());
            if (project.value(QStringLiteral("projectId")).toString() == projectId_) {
                currentItem = item;
            }
        }
        if (currentItem) {
            tree_->setCurrentItem(currentItem);
        }
        refreshCurrentProject();
    });
}

void MainWindow::refreshCurrentProject()
{
    call(QStringLiteral("project.current"), {}, [this](const QJsonObject& reply) {
        const QJsonValue projectValue = reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("project"));
        if (projectValue.isNull()) {
            projectId_.clear();
            taskId_.clear();
            nodeId_.clear();
            projectIdLabel_->setText(QStringLiteral("—"));
            projectNameLabel_->setText(QStringLiteral("—"));
            projectPathLabel_->setText(QStringLiteral("—"));
            projectDirtyLabel_->setText(QStringLiteral("—"));
            statusProject_->setText(QStringLiteral("当前工程 无"));
            projectVarTable_->setRowCount(0);
            taskVarTable_->setRowCount(0);
            bindingTable_->setRowCount(0);
            return;
        }
        const QJsonObject project = projectValue.toObject();
        projectId_ = project.value(QStringLiteral("projectId")).toString();
        projectIdLabel_->setText(projectId_);
        projectNameLabel_->setText(project.value(QStringLiteral("name")).toString());
        const QJsonValue path = project.value(QStringLiteral("path"));
        projectPathLabel_->setText(path.isNull() ? QStringLiteral("未保存") : path.toString());
        const QJsonValue dirty = project.value(QStringLiteral("dirty"));
        projectDirtyLabel_->setText(dirty.isNull() ? QStringLiteral("执行中")
                                                   : (dirty.toBool() ? QStringLiteral("未保存") : QStringLiteral("已保存")));
        statusProject_->setText(QStringLiteral("当前工程 %1").arg(projectId_));
        refreshTasks();
        refreshVariables();
    });
}

void MainWindow::refreshTasks()
{
    if (projectId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    call(QStringLiteral("task.list"), params, [this](const QJsonObject& reply) {
        QTreeWidgetItem* projectItem = nullptr;
        for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
            if (tree_->topLevelItem(i)->data(0, Qt::UserRole + 1).toString() == projectId_) {
                projectItem = tree_->topLevelItem(i);
                break;
            }
        }
        if (!projectItem) {
            return;
        }
        while (projectItem->childCount() > 0) {
            delete projectItem->takeChild(0);
        }
        const QJsonArray tasks = reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("tasks")).toArray();
        QTreeWidgetItem* selected = nullptr;
        for (const QJsonValue& value : tasks) {
            const QJsonObject task = value.toObject();
            const QString id = task.value(QStringLiteral("taskId")).toString();
            const QString mark = task.value(QStringLiteral("selected")).toBool() ? QStringLiteral("已选中")
                                                                                : QStringLiteral("未选中");
            auto* item = new QTreeWidgetItem(projectItem, {QStringLiteral("%1 · %2").arg(id, mark)});
            item->setData(0, Qt::UserRole, QStringLiteral("task"));
            item->setData(0, Qt::UserRole + 1, id);
            if (taskId_.isEmpty() || taskId_ == id) {
                selected = item;
                taskId_ = id;
            }
        }
        projectItem->setExpanded(true);
        if (selected) {
            tree_->setCurrentItem(selected);
        }
        refreshNodes();
        refreshVariables();
    });
}

void MainWindow::refreshNodes()
{
    if (projectId_.isEmpty() || taskId_.isEmpty()) {
        nodeTitle_->setText(QStringLiteral("未选择节点"));
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    call(QStringLiteral("node.list"), params, [this](const QJsonObject& reply) {
        QTreeWidgetItem* taskItem = nullptr;
        for (int i = 0; i < tree_->topLevelItemCount(); ++i) {
            QTreeWidgetItem* projectItem = tree_->topLevelItem(i);
            for (int j = 0; j < projectItem->childCount(); ++j) {
                if (projectItem->child(j)->data(0, Qt::UserRole + 1).toString() == taskId_) {
                    taskItem = projectItem->child(j);
                }
            }
        }
        if (!taskItem) {
            return;
        }
        while (taskItem->childCount() > 0) {
            delete taskItem->takeChild(0);
        }
        const QJsonArray nodes = reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("nodes")).toArray();
        QTreeWidgetItem* selected = nullptr;
        for (const QJsonValue& value : nodes) {
            const QJsonObject node = value.toObject();
            const QString id = node.value(QStringLiteral("nodeId")).toString();
            auto* item = new QTreeWidgetItem(taskItem, {QStringLiteral("%1 %2")
                                                            .arg(node.value(QStringLiteral("index")).toInt())
                                                            .arg(node.value(QStringLiteral("name")).toString())});
            item->setData(0, Qt::UserRole, QStringLiteral("node"));
            item->setData(0, Qt::UserRole + 1, id);
            if (nodeId_.isEmpty() || nodeId_ == id) {
                selected = item;
                nodeId_ = id;
            }
        }
        taskItem->setExpanded(true);
        if (selected) {
            tree_->setCurrentItem(selected);
            QJsonObject getParams;
            getParams.insert(QStringLiteral("projectId"), projectId_);
            getParams.insert(QStringLiteral("taskId"), taskId_);
            getParams.insert(QStringLiteral("nodeId"), nodeId_);
            call(QStringLiteral("node.get"), getParams, [this](const QJsonObject& nodeReply) {
                const QJsonObject node = nodeReply.value(QStringLiteral("result")).toObject();
                nodeTitle_->setText(QStringLiteral("节点 %1").arg(node.value(QStringLiteral("nodeId")).toString()));
                nodeName_->setText(node.value(QStringLiteral("name")).toString());
                nodeType_->setText(node.value(QStringLiteral("typeKey")).toString());
                nodeState_->setText(node.value(QStringLiteral("state")).toString());
                nodeTask_->setText(taskId_);
            });
            refreshBindings();
        } else {
            nodeId_.clear();
            nodeTitle_->setText(QStringLiteral("未选择节点"));
            bindingTable_->setRowCount(0);
        }
    });
}

void MainWindow::refreshBindings()
{
    if (projectId_.isEmpty() || taskId_.isEmpty() || nodeId_.isEmpty()) {
        bindingTable_->setRowCount(0);
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    params.insert(QStringLiteral("nodeId"), nodeId_);
    call(QStringLiteral("node.bindings"), params, [this](const QJsonObject& reply) {
        const QJsonArray bindings = reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("bindings")).toArray();
        bindingTable_->setRowCount(bindings.size());
        for (int i = 0; i < bindings.size(); ++i) {
            const QJsonObject binding = bindings.at(i).toObject();
            const QJsonObject variable = binding.value(QStringLiteral("variable")).toObject();
            QString target = variable.value(QStringLiteral("scope")).toString() + QStringLiteral(" / ")
                + variable.value(QStringLiteral("variableId")).toString();
            if (variable.contains(QStringLiteral("taskId"))) {
                target = QStringLiteral("任务 %1 / %2")
                             .arg(variable.value(QStringLiteral("taskId")).toString(),
                                  variable.value(QStringLiteral("variableId")).toString());
            }
            bindingTable_->setItem(i, 0, new QTableWidgetItem(binding.value(QStringLiteral("direction")).toString()));
            bindingTable_->setItem(i, 1, new QTableWidgetItem(QString::number(binding.value(QStringLiteral("slot")).toInt())));
            bindingTable_->setItem(i, 2, new QTableWidgetItem(target));
        }
    });
}

void MainWindow::refreshVariables()
{
    if (projectId_.isEmpty()) {
        return;
    }
    QJsonObject projectParams;
    projectParams.insert(QStringLiteral("projectId"), projectId_);
    projectParams.insert(QStringLiteral("scope"), QStringLiteral("project"));
    call(QStringLiteral("variable.list"), projectParams, [this](const QJsonObject& reply) {
        fillVariableTable(projectVarTable_,
                          reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("variables")).toArray(),
                          QStringLiteral("project"));
    });
    if (taskId_.isEmpty()) {
        taskVarTable_->setRowCount(0);
        return;
    }
    QJsonObject taskParams;
    taskParams.insert(QStringLiteral("projectId"), projectId_);
    taskParams.insert(QStringLiteral("scope"), QStringLiteral("task"));
    taskParams.insert(QStringLiteral("taskId"), taskId_);
    call(QStringLiteral("variable.list"), taskParams, [this](const QJsonObject& reply) {
        fillVariableTable(taskVarTable_,
                          reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("variables")).toArray(),
                          QStringLiteral("task"));
    });
}

void MainWindow::fillVariableTable(QTableWidget* table, const QJsonArray& variables, const QString& scope)
{
    table->setRowCount(variables.size());
    for (int i = 0; i < variables.size(); ++i) {
        const QJsonObject variable = variables.at(i).toObject();
        table->setItem(i, 0, new QTableWidgetItem(variable.value(QStringLiteral("name")).toString()));
        table->setItem(i, 1, new QTableWidgetItem(variable.value(QStringLiteral("type")).toString()));
        table->setItem(i, 2, new QTableWidgetItem(QStringLiteral("…")));
        table->item(i, 0)->setData(Qt::UserRole, variable.value(QStringLiteral("variableId")).toString());
        table->item(i, 0)->setData(Qt::UserRole + 1, scope);
        table->item(i, 0)->setData(Qt::UserRole + 2, variable.value(QStringLiteral("type")).toString());

        QJsonObject params = scopeParams(scope);
        params.insert(QStringLiteral("variableId"), variable.value(QStringLiteral("variableId")).toString());
        const int row = i;
        call(QStringLiteral("variable.get"), params, [this, table, row](const QJsonObject& reply) {
            if (row >= table->rowCount()) {
                return;
            }
            table->setItem(row, 2, new QTableWidgetItem(displayValue(reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("value")))));
        });
    }
}

void MainWindow::refreshRun()
{
    call(QStringLiteral("run.latest"), {}, [this](const QJsonObject& reply) {
        const QJsonValue runValue = reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("run"));
        if (runValue.isNull()) {
            runId_.clear();
            runIdLabel_->setText(QStringLiteral("无"));
            runScopeLabel_->setText(QStringLiteral("—"));
            runModeLabel_->setText(QStringLiteral("—"));
            runStateLabel_->setText(QStringLiteral("空闲"));
            runHistory_->setRowCount(0);
            return;
        }
        const QJsonObject run = runValue.toObject();
        runId_ = run.value(QStringLiteral("runId")).toString();
        runIdLabel_->setText(runId_);
        QString scope = QStringLiteral("工程 %1").arg(run.value(QStringLiteral("projectId")).toString());
        if (!run.value(QStringLiteral("taskId")).isNull()) {
            scope = QStringLiteral("任务 %1").arg(run.value(QStringLiteral("taskId")).toString());
        }
        if (!run.value(QStringLiteral("nodeId")).isNull()) {
            scope = QStringLiteral("节点 %1").arg(run.value(QStringLiteral("nodeId")).toString());
        }
        runScopeLabel_->setText(scope);
        runModeLabel_->setText(run.value(QStringLiteral("mode")).toString());
        runStateLabel_->setText(run.value(QStringLiteral("state")).toString());
        runHistory_->setRowCount(1);
        runHistory_->setItem(0, 0, new QTableWidgetItem(runId_));
        runHistory_->setItem(0, 1, new QTableWidgetItem(scope));
        runHistory_->setItem(0, 2, new QTableWidgetItem(run.value(QStringLiteral("mode")).toString()));
        runHistory_->setItem(0, 3, new QTableWidgetItem(run.value(QStringLiteral("state")).toString()));
        const QString state = run.value(QStringLiteral("state")).toString();
        setBusyUi(state == QStringLiteral("running") || state == QStringLiteral("stopping"));
    });
}

void MainWindow::refreshLog()
{
    call(QStringLiteral("log.get"), {}, [this](const QJsonObject& reply) {
        const QJsonObject result = reply.value(QStringLiteral("result")).toObject();
        logLevel_->setCurrentText(result.value(QStringLiteral("level")).toString());
        logConsole_->setChecked(result.value(QStringLiteral("console")).toBool());
        logFile_->setText(result.value(QStringLiteral("file")).toString());
        logRoll_->setCurrentText(result.value(QStringLiteral("directory_roll")).toString());
        logMaxBytes_->setText(result.value(QStringLiteral("max_bytes")).toString());
        logMaxFiles_->setValue(result.value(QStringLiteral("max_files")).toInt());
    });
}

QString MainWindow::currentProjectId() const { return projectId_; }
QString MainWindow::selectedTaskId() const { return taskId_; }
QString MainWindow::selectedNodeId() const { return nodeId_; }

QJsonObject MainWindow::scopeParams(const QString& scope) const
{
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("scope"), scope);
    if (scope == QStringLiteral("task")) {
        params.insert(QStringLiteral("taskId"), taskId_);
    }
    return params;
}

QJsonValue MainWindow::parseTypedValue(const QString& type, const QString& text, bool* ok) const
{
    *ok = true;
    if (type == QStringLiteral("Unknown")) {
        return QJsonValue::Null;
    }
    if (type == QStringLiteral("Bool")) {
        if (text == QStringLiteral("true") || text == QStringLiteral("1")) {
            return true;
        }
        if (text == QStringLiteral("false") || text == QStringLiteral("0")) {
            return false;
        }
        *ok = false;
        return {};
    }
    if (type == QStringLiteral("String")) {
        return text;
    }
    if (type == QStringLiteral("Float") || type == QStringLiteral("Double")) {
        bool parsed = false;
        const double number = text.toDouble(&parsed);
        *ok = parsed;
        return number;
    }
    if (type == QStringLiteral("Int64") || type == QStringLiteral("UInt64")) {
        return text;
    }
    if (type == QStringLiteral("Int8") || type == QStringLiteral("UInt8") || type == QStringLiteral("Int16")
        || type == QStringLiteral("UInt16") || type == QStringLiteral("Int32") || type == QStringLiteral("UInt32")
        || type == QStringLiteral("Char")) {
        bool parsed = false;
        const int number = text.toInt(&parsed);
        *ok = parsed;
        return number;
    }
    *ok = false;
    return {};
}

QString MainWindow::displayValue(const QJsonValue& value) const
{
    if (value.isNull() || value.isUndefined()) {
        return QStringLiteral("null");
    }
    if (value.isBool()) {
        return value.toBool() ? QStringLiteral("true") : QStringLiteral("false");
    }
    if (value.isDouble()) {
        return QString::number(value.toDouble());
    }
    if (value.isString()) {
        return value.toString();
    }
    return QString::fromUtf8(QJsonDocument(value.toObject()).toJson(QJsonDocument::Compact));
}

void MainWindow::onTreeChanged()
{
    QTreeWidgetItem* item = tree_->currentItem();
    if (!item) {
        return;
    }
    const QString kind = item->data(0, Qt::UserRole).toString();
    const QString id = item->data(0, Qt::UserRole + 1).toString();
    if (kind == QStringLiteral("project") && id != projectId_) {
        QJsonObject params;
        params.insert(QStringLiteral("projectId"), id);
        call(QStringLiteral("project.switch"), params, [this](const QJsonObject&) {
            taskId_.clear();
            nodeId_.clear();
            refreshAll();
        });
        return;
    }
    if (kind == QStringLiteral("task") && id != taskId_) {
        taskId_ = id;
        nodeId_.clear();
        refreshNodes();
        refreshVariables();
        return;
    }
    if (kind == QStringLiteral("node") && id != nodeId_) {
        nodeId_ = id;
        refreshNodes();
    }
}

void MainWindow::createProject()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("新建工程"), QStringLiteral("工程名称"),
                                               QLineEdit::Normal, QStringLiteral("瓶盖检测"), &ok);
    if (!ok || name.trimmed().isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("name"), name.trimmed());
    call(QStringLiteral("project.create"), params, [this](const QJsonObject&) {
        taskId_.clear();
        nodeId_.clear();
        refreshAll();
    });
}

void MainWindow::openProject()
{
    bool ok = false;
    const QString path = QInputDialog::getText(this, QStringLiteral("打开工程"),
                                               QStringLiteral("相对 projects/ 的路径"),
                                               QLineEdit::Normal, QStringLiteral("cap.vipro"), &ok);
    if (!ok || path.trimmed().isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("path"), path.trimmed());
    call(QStringLiteral("project.open"), params, [this](const QJsonObject&) {
        taskId_.clear();
        nodeId_.clear();
        refreshAll();
    });
}

void MainWindow::saveProject()
{
    if (projectId_.isEmpty()) {
        return;
    }
    if (projectPathLabel_->text() == QStringLiteral("未保存")) {
        bool ok = false;
        const QString path = QInputDialog::getText(this, QStringLiteral("首次保存"),
                                                   QStringLiteral("相对 projects/ 的路径"),
                                                   QLineEdit::Normal, QStringLiteral("cap.vipro"), &ok);
        if (!ok || path.trimmed().isEmpty()) {
            return;
        }
        QJsonObject params;
        params.insert(QStringLiteral("projectId"), projectId_);
        params.insert(QStringLiteral("path"), path.trimmed());
        params.insert(QStringLiteral("overwrite"), false);
        call(QStringLiteral("project.saveAs"), params, [this](const QJsonObject&) { refreshCurrentProject(); });
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    call(QStringLiteral("project.save"), params, [this](const QJsonObject&) { refreshCurrentProject(); });
}

void MainWindow::closeProject()
{
    if (projectId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("discardUnsavedChanges"), false);
    call(QStringLiteral("project.close"), params, [this](const QJsonObject&) {
        taskId_.clear();
        nodeId_.clear();
        refreshAll();
    });
}

void MainWindow::renameProject()
{
    if (projectId_.isEmpty()) {
        return;
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("工程更名"), QStringLiteral("新名称"),
                                               QLineEdit::Normal, projectNameLabel_->text(), &ok);
    if (!ok || name.trimmed().isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("name"), name.trimmed());
    call(QStringLiteral("project.rename"), params, [this](const QJsonObject&) { refreshAll(); });
}

void MainWindow::createTask()
{
    if (projectId_.isEmpty()) {
        return;
    }
    bool ok = false;
    const QString taskId = QInputDialog::getText(this, QStringLiteral("新建任务"), QStringLiteral("任务 ID"),
                                                 QLineEdit::Normal, QStringLiteral("inspect"), &ok);
    if (!ok || taskId.trimmed().isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId.trimmed());
    call(QStringLiteral("task.create"), params, [this, taskId](const QJsonObject&) {
        taskId_ = taskId.trimmed();
        nodeId_.clear();
        refreshTasks();
    });
}

void MainWindow::removeTask()
{
    if (projectId_.isEmpty() || taskId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    call(QStringLiteral("task.remove"), params, [this](const QJsonObject&) {
        taskId_.clear();
        nodeId_.clear();
        refreshTasks();
    });
}

void MainWindow::toggleTaskSelected()
{
    if (projectId_.isEmpty() || taskId_.isEmpty()) {
        return;
    }
    QJsonObject getParams;
    getParams.insert(QStringLiteral("projectId"), projectId_);
    getParams.insert(QStringLiteral("taskId"), taskId_);
    call(QStringLiteral("task.get"), getParams, [this](const QJsonObject& reply) {
        const bool selected = reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("selected")).toBool();
        QJsonObject params;
        params.insert(QStringLiteral("projectId"), projectId_);
        params.insert(QStringLiteral("taskId"), taskId_);
        params.insert(QStringLiteral("selected"), !selected);
        call(QStringLiteral("task.setSelected"), params, [this](const QJsonObject&) { refreshTasks(); });
    });
}

void MainWindow::initializeTask()
{
    if (projectId_.isEmpty() || taskId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    call(QStringLiteral("task.initialize"), params, [this](const QJsonObject&) { refreshNodes(); });
}

void MainWindow::releaseTask()
{
    if (projectId_.isEmpty() || taskId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    call(QStringLiteral("task.release"), params, [this](const QJsonObject&) { refreshNodes(); });
}

void MainWindow::createNode()
{
    if (projectId_.isEmpty() || taskId_.isEmpty()) {
        return;
    }
    if (typeKeys_.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("没有节点类型"),
                                 QStringLiteral("当前服务没有注册节点工厂，无法创建算法节点。"));
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("新建节点"));
    auto* form = new QFormLayout(&dialog);
    auto* idEdit = new QLineEdit(QStringLiteral("check"));
    auto* nameEdit = new QLineEdit(QStringLiteral("阈值检测"));
    auto* typeBox = new QComboBox;
    typeBox->addItems(typeKeys_);
    form->addRow(QStringLiteral("节点 ID"), idEdit);
    form->addRow(QStringLiteral("显示名"), nameEdit);
    form->addRow(QStringLiteral("类型键"), typeBox);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    const QString nodeId = idEdit->text().trimmed();
    params.insert(QStringLiteral("nodeId"), nodeId);
    params.insert(QStringLiteral("typeKey"), typeBox->currentText());
    params.insert(QStringLiteral("name"), nameEdit->text());
    call(QStringLiteral("node.create"), params, [this, nodeId](const QJsonObject&) {
        nodeId_ = nodeId;
        refreshNodes();
    });
}

void MainWindow::removeNode()
{
    if (projectId_.isEmpty() || taskId_.isEmpty() || nodeId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    params.insert(QStringLiteral("nodeId"), nodeId_);
    call(QStringLiteral("node.remove"), params, [this](const QJsonObject&) {
        nodeId_.clear();
        refreshNodes();
    });
}

void MainWindow::renameNode()
{
    if (projectId_.isEmpty() || taskId_.isEmpty() || nodeId_.isEmpty()) {
        return;
    }
    bool ok = false;
    const QString name = QInputDialog::getText(this, QStringLiteral("节点改名"), QStringLiteral("显示名"),
                                               QLineEdit::Normal, nodeName_->text(), &ok);
    if (!ok) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    params.insert(QStringLiteral("nodeId"), nodeId_);
    params.insert(QStringLiteral("name"), name);
    call(QStringLiteral("node.rename"), params, [this](const QJsonObject&) { refreshNodes(); });
}

void MainWindow::initializeNode()
{
    if (projectId_.isEmpty() || taskId_.isEmpty() || nodeId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    params.insert(QStringLiteral("nodeId"), nodeId_);
    call(QStringLiteral("node.initialize"), params, [this](const QJsonObject&) { refreshNodes(); });
}

void MainWindow::releaseNode()
{
    if (projectId_.isEmpty() || taskId_.isEmpty() || nodeId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    params.insert(QStringLiteral("nodeId"), nodeId_);
    call(QStringLiteral("node.release"), params, [this](const QJsonObject&) { refreshNodes(); });
}

void MainWindow::bindNode()
{
    if (projectId_.isEmpty() || taskId_.isEmpty() || nodeId_.isEmpty()) {
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(QStringLiteral("绑定槽位"));
    auto* form = new QFormLayout(&dialog);
    auto* direction = new QComboBox;
    direction->addItems({QStringLiteral("input"), QStringLiteral("output")});
    auto* slot = new QSpinBox;
    slot->setRange(0, 255);
    auto* scope = new QComboBox;
    scope->addItems({QStringLiteral("project"), QStringLiteral("task")});
    auto* variableId = new QLineEdit;
    form->addRow(QStringLiteral("方向"), direction);
    form->addRow(QStringLiteral("槽位"), slot);
    form->addRow(QStringLiteral("作用域"), scope);
    form->addRow(QStringLiteral("变量 ID"), variableId);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || variableId->text().trimmed().isEmpty()) {
        return;
    }
    QJsonObject variable;
    variable.insert(QStringLiteral("scope"), scope->currentText());
    variable.insert(QStringLiteral("variableId"), variableId->text().trimmed());
    if (scope->currentText() == QStringLiteral("task")) {
        variable.insert(QStringLiteral("taskId"), taskId_);
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    params.insert(QStringLiteral("nodeId"), nodeId_);
    params.insert(QStringLiteral("direction"), direction->currentText());
    params.insert(QStringLiteral("slot"), slot->value());
    params.insert(QStringLiteral("variable"), variable);
    call(QStringLiteral("node.bind"), params, [this](const QJsonObject&) { refreshBindings(); });
}

void MainWindow::unbindNode()
{
    const int row = bindingTable_->currentRow();
    if (row < 0 || projectId_.isEmpty() || taskId_.isEmpty() || nodeId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    params.insert(QStringLiteral("nodeId"), nodeId_);
    params.insert(QStringLiteral("direction"), bindingTable_->item(row, 0)->text());
    params.insert(QStringLiteral("slot"), bindingTable_->item(row, 1)->text().toInt());
    call(QStringLiteral("node.unbind"), params, [this](const QJsonObject&) { refreshBindings(); });
}

void MainWindow::createVariable(const QString& scope)
{
    if (projectId_.isEmpty() || (scope == QStringLiteral("task") && taskId_.isEmpty())) {
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle(scope == QStringLiteral("task") ? QStringLiteral("新建任务变量")
                                                          : QStringLiteral("新建工程变量"));
    auto* form = new QFormLayout(&dialog);
    auto* nameEdit = new QLineEdit;
    auto* typeBox = new QComboBox;
    typeBox->addItems({QStringLiteral("Bool"), QStringLiteral("Int32"), QStringLiteral("Double"),
                       QStringLiteral("String"), QStringLiteral("Int64")});
    auto* valueEdit = new QLineEdit;
    auto* temporary = new QCheckBox(QStringLiteral("临时变量"));
    form->addRow(QStringLiteral("名称"), nameEdit);
    form->addRow(QStringLiteral("类型"), typeBox);
    form->addRow(QStringLiteral("值"), valueEdit);
    form->addRow(temporary);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || nameEdit->text().trimmed().isEmpty()) {
        return;
    }
    bool ok = false;
    const QJsonValue value = parseTypedValue(typeBox->currentText(), valueEdit->text(), &ok);
    if (!ok) {
        QMessageBox::warning(this, QStringLiteral("值无效"), QStringLiteral("请按所选类型填写变量值。"));
        return;
    }
    QJsonObject params = scopeParams(scope);
    params.insert(QStringLiteral("name"), nameEdit->text().trimmed());
    params.insert(QStringLiteral("type"), typeBox->currentText());
    params.insert(QStringLiteral("temporary"), temporary->isChecked());
    params.insert(QStringLiteral("value"), value);
    call(QStringLiteral("variable.create"), params, [this](const QJsonObject&) { refreshVariables(); });
}

void MainWindow::editVariable()
{
    QTableWidget* table = projectVarTable_->hasFocus() || projectVarTable_->currentRow() >= 0 ? projectVarTable_
                                                                                             : taskVarTable_;
    if (taskVarTable_->hasFocus() || (taskVarTable_->currentRow() >= 0 && projectVarTable_->currentRow() < 0)) {
        table = taskVarTable_;
    }
    const int row = table->currentRow();
    if (row < 0) {
        return;
    }
    const QString variableId = table->item(row, 0)->data(Qt::UserRole).toString();
    const QString scope = table->item(row, 0)->data(Qt::UserRole + 1).toString();
    const QString type = table->item(row, 0)->data(Qt::UserRole + 2).toString();
    bool ok = false;
    const QString text = QInputDialog::getText(this, QStringLiteral("修改变量"), QStringLiteral("新值"),
                                               QLineEdit::Normal, table->item(row, 2)->text(), &ok);
    if (!ok) {
        return;
    }
    const QJsonValue value = parseTypedValue(type, text, &ok);
    if (!ok) {
        QMessageBox::warning(this, QStringLiteral("值无效"), QStringLiteral("请按变量类型填写新值。"));
        return;
    }
    QJsonObject params = scopeParams(scope);
    params.insert(QStringLiteral("variableId"), variableId);
    params.insert(QStringLiteral("value"), value);
    call(QStringLiteral("variable.setValue"), params, [this](const QJsonObject&) { refreshVariables(); });
}

void MainWindow::removeVariable()
{
    QTableWidget* table = taskVarTable_->currentRow() >= 0 && projectVarTable_->currentRow() < 0 ? taskVarTable_
                                                                                                  : projectVarTable_;
    if (taskVarTable_->hasFocus()) {
        table = taskVarTable_;
    }
    const int row = table->currentRow();
    if (row < 0) {
        return;
    }
    QJsonObject params = scopeParams(table->item(row, 0)->data(Qt::UserRole + 1).toString());
    params.insert(QStringLiteral("variableId"), table->item(row, 0)->data(Qt::UserRole).toString());
    call(QStringLiteral("variable.remove"), params, [this](const QJsonObject&) { refreshVariables(); });
}

void MainWindow::startRun(const QString& scope, const QString& mode)
{
    if (projectId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("mode"), mode);
    QString cmd = QStringLiteral("project.run");
    if (scope == QStringLiteral("task") || scope == QStringLiteral("node")) {
        if (taskId_.isEmpty()) {
            return;
        }
        params.insert(QStringLiteral("taskId"), taskId_);
        cmd = QStringLiteral("task.run");
    }
    if (scope == QStringLiteral("node")) {
        if (nodeId_.isEmpty()) {
            return;
        }
        params.insert(QStringLiteral("nodeId"), nodeId_);
        cmd = QStringLiteral("node.run");
    }
    call(cmd, params, [this](const QJsonObject& reply) {
        runId_ = reply.value(QStringLiteral("result")).toObject().value(QStringLiteral("runId")).toString();
        tabs_->setCurrentIndex(1);
        setBusyUi(true);
        refreshRun();
    });
}

void MainWindow::stopRun()
{
    if (runId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("runId"), runId_);
    call(QStringLiteral("run.stop"), params, [this](const QJsonObject&) { refreshRun(); });
}

void MainWindow::applyLog()
{
    QJsonObject changes;
    changes.insert(QStringLiteral("level"), logLevel_->currentText());
    changes.insert(QStringLiteral("console"), logConsole_->isChecked());
    changes.insert(QStringLiteral("file"), logFile_->text().trimmed());
    changes.insert(QStringLiteral("directory_roll"), logRoll_->currentText());
    changes.insert(QStringLiteral("max_bytes"), logMaxBytes_->text().trimmed());
    changes.insert(QStringLiteral("max_files"), logMaxFiles_->value());
    QJsonObject params;
    params.insert(QStringLiteral("changes"), changes);
    call(QStringLiteral("log.update"), params, [this](const QJsonObject&) { refreshLog(); });
}

void MainWindow::reloadLog()
{
    call(QStringLiteral("log.reload"), {}, [this](const QJsonObject&) { refreshLog(); });
}

void MainWindow::writeLog()
{
    QJsonObject params;
    params.insert(QStringLiteral("level"), writeLevel_->currentText());
    params.insert(QStringLiteral("message"), writeMessage_->text());
    call(QStringLiteral("log.write"), params, [](const QJsonObject&) {});
}
