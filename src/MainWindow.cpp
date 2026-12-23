#include "MainWindow.h"

#include <QAbstractItemView>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGroupBox>
#include <QHash>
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
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QSignalBlocker>
#include <QLocale>
#include <QSplitter>
#include <QStatusBar>
#include <QTableWidget>
#include <QTabWidget>
#include <QTimer>
#include <QToolBar>
#include <QTreeWidget>
#include <QTreeWidgetItemIterator>
#include <QVBoxLayout>

namespace {
QStringList portTypes(const QJsonObject& port)
{
    QStringList types;
    for (const auto& type : port.value("acceptedTypes").toArray()) types.append(type.toString());
    if (types.isEmpty() && port.contains("type")) types.append(port.value("type").toString());
    return types;
}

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
    runMenu->addAction("执行当前任务", this, [this] {
        if (busy_ || taskId_.isEmpty()) {
            statusBar()->showMessage(busy_ ? "请等待当前执行结束" : "请先选择任务", 3000);
            return;
        }
        startRun("task", "once");
    });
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
    auto* configButton = new QPushButton(QStringLiteral("节点配置"));
    nodeForm->addRow(configButton);
    connect(configButton, &QPushButton::clicked, this, &MainWindow::configureNode);
    auto* initNodeButton = new QPushButton(QStringLiteral("初始化节点"));
    auto* releaseNodeButton = new QPushButton(QStringLiteral("释放节点"));
    nodeRunButton_ = new QPushButton(QStringLiteral("执行节点"));
    auto* bindButton = new QPushButton(QStringLiteral("绑定槽位"));
    auto* unbindButton = new QPushButton(QStringLiteral("解除绑定"));
    nodeActions->addWidget(initNodeButton);
    nodeActions->addWidget(releaseNodeButton);
    nodeActions->addWidget(nodeRunButton_);
    nodeActions->addStretch();
    bindingTable_ = makeTable({"槽位", "名称", "类型", "当前值", "来源 / 绑定", "初始值"});
    bindingTable_->horizontalHeader()->moveSection(5, 3);
    bindingTable_->setColumnHidden(5, true);
    bindingTable_->setColumnWidth(0, 52);
    bindingTable_->setColumnWidth(1, 110);
    bindingTable_->setColumnWidth(2, 78);
    portWarning_ = new QLabel;
    portWarning_->setWordWrap(true);
    portWarning_->hide();
    portGroup_ = new QComboBox;
    auto* rowActions = new QHBoxLayout;
    rowActions->addWidget(bindButton);
    rowActions->addWidget(unbindButton);
    defaultActions_ = new QWidget;
    auto* defaults = new QHBoxLayout(defaultActions_);
    defaults->setContentsMargins(0, 0, 0, 0);
    auto* edit = new QPushButton("填写默认值");
    auto* clear = new QPushButton("清除实例值");
    defaults->addWidget(edit);
    defaults->addWidget(clear);
    rowActions->addWidget(defaultActions_);
    rowActions->addStretch();
    defaultActions_->hide();
    connect(edit, &QPushButton::clicked, this, [this] { editDefault(false); });
    connect(clear, &QPushButton::clicked, this, [this] { editDefault(true); });
    connect(portGroup_, &QComboBox::currentIndexChanged, this, [this] {
        bindingTable_->setRowCount(0);
        refreshBindings();
    });
    connect(bindingTable_, &QTableWidget::cellDoubleClicked, this, [this] {
        if (defaultActions_->isHidden()) bindNode();
        else editDefault(false);
    });
    centerLayout->addWidget(nodeTitle_);
    centerLayout->addLayout(nodeForm);
    centerLayout->addLayout(nodeActions);
    centerLayout->addWidget(portWarning_);
    centerLayout->addWidget(portGroup_);
    centerLayout->addWidget(bindingTable_);
    centerLayout->addLayout(rowActions);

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
    const QStringList headers{"名称", "类型", "初始值", "当前值", "来源"};
    projectVarTable_ = makeTable(headers);
    taskVarTable_ = makeTable(headers);
    for (auto* table : {projectVarTable_, taskVarTable_}) {
        table->horizontalHeader()->setDefaultSectionSize(88);
        connect(table, &QTableWidget::itemSelectionChanged, this, [this, table] {
            if (!table->selectedItems().isEmpty())
                (table == projectVarTable_ ? taskVarTable_ : projectVarTable_)->clearSelection();
        });
    }
    auto* varActions = new QHBoxLayout;
    auto* addProjectVar = new QPushButton(QStringLiteral("新建工程变量"));
    auto* addTaskVar = new QPushButton(QStringLiteral("新建任务变量"));
    auto* editInitial = new QPushButton("修改初始值");
    auto* editVar = new QPushButton("修改当前值");
    auto* resetVar = new QPushButton("重置当前值");
    auto* removeVar = new QPushButton(QStringLiteral("删除变量"));
    varActions->addWidget(addProjectVar);
    varActions->addWidget(addTaskVar);
    auto* valueActions = new QHBoxLayout;
    valueActions->addWidget(editInitial);
    valueActions->addWidget(editVar);
    valueActions->addWidget(resetVar);
    varActions->addWidget(removeVar);
    inspectLayout->addWidget(new QLabel(QStringLiteral("当前工程")));
    inspectLayout->addLayout(projectForm);
    inspectLayout->addWidget(new QLabel(QStringLiteral("工程变量")));
    inspectLayout->addWidget(projectVarTable_);
    inspectLayout->addWidget(new QLabel(QStringLiteral("任务变量")));
    inspectLayout->addWidget(taskVarTable_);
    inspectLayout->addLayout(varActions);
    inspectLayout->addLayout(valueActions);

    auto* sidebar = new QSplitter(Qt::Vertical);
    sidebar->addWidget(tree_);
    auto* toolsPanel = new QWidget;
    auto* toolsLayout = new QVBoxLayout(toolsPanel);
    toolsLayout->setContentsMargins(0, 0, 0, 0);
    toolbox_ = new QTreeWidget;
    toolbox_->setHeaderLabel(QStringLiteral("工具箱"));
    toolbox_->setMinimumWidth(240);
    toolsLayout->addWidget(toolbox_);
    auto* actions = new QHBoxLayout;
    auto* reload = new QPushButton(QStringLiteral("刷新工具箱"));
    auto* addTool = new QPushButton(QStringLiteral("添加到任务"));
    actions->addWidget(reload);
    actions->addWidget(addTool);
    toolsLayout->addLayout(actions);
    sidebar->addWidget(toolsPanel);
    auto addSelected = [this] {
        auto* item = toolbox_->currentItem();
        if (item && item->parent()) {
            createNodeOfType(item->data(0, Qt::UserRole).toString());
        } else {
            statusBar()->showMessage(QStringLiteral("请先选择工具箱中的工具"), 4000);
        }
    };
    connect(reload, &QPushButton::clicked, this, [this] {
        refreshNodeTypes();
        if (!busy_ && !nodeId_.isEmpty()) refreshNodes();
    });
    connect(addTool, &QPushButton::clicked, this, addSelected);
    connect(toolbox_, &QTreeWidget::itemDoubleClicked, this, [addSelected](QTreeWidgetItem* item) {
        if (item->parent()) addSelected();
    });
    splitter->addWidget(sidebar);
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

    editButtons_ = {edit, clear, addTool, configButton, initNodeButton, releaseNodeButton, bindButton, unbindButton,
                    addProjectVar, addTaskVar, editInitial, editVar, resetVar, removeVar};
    connect(initNodeButton, &QPushButton::clicked, this, &MainWindow::initializeNode);
    connect(releaseNodeButton, &QPushButton::clicked, this, &MainWindow::releaseNode);
    connect(bindButton, &QPushButton::clicked, this, &MainWindow::bindNode);
    connect(unbindButton, &QPushButton::clicked, this, &MainWindow::unbindNode);
    connect(addProjectVar, &QPushButton::clicked, this, [this] { createVariable(QStringLiteral("project")); });
    connect(addTaskVar, &QPushButton::clicked, this, [this] { createVariable(QStringLiteral("task")); });
    connect(editInitial, &QPushButton::clicked, this, [this] { changeVariable("variable.setInitialValue"); });
    connect(editVar, &QPushButton::clicked, this, [this] { changeVariable("variable.setValue"); });
    connect(resetVar, &QPushButton::clicked, this, [this] { changeVariable("variable.reset"); });
    connect(removeVar, &QPushButton::clicked, this, [this] { changeVariable("variable.remove"); });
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
    if (!connected) {
        toolbox_->clear();
        toolbox_->setHeaderLabel(QStringLiteral("工具箱 · 未连接"));
        typeKeys_.clear();
        tools_.clear();
        ++variableSerial_;
        projectVarTable_->setRowCount(0);
        taskVarTable_->setRowCount(0);
        loadPorts({});
        setBusyUi(false);
    }
    connectionLabel_->setText(connected ? QStringLiteral("已连接 127.0.0.1:7777")
                                        : QStringLiteral("未连接 127.0.0.1:7777"));
}

void MainWindow::setBusyUi(bool busy)
{
    const bool finished = busy_ && !busy && client_.isConnected();
    busy_ = busy;
    portGroup_->setEnabled(!busy);
    if (finished) {
        refreshVariables();
        refreshNodes();
    }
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
    if (!client_.isConnected()) return;
    call(QStringLiteral("node.types"), {}, [this](const QJsonObject& reply) {
        toolbox_->clear();
        tools_.clear();
        typeKeys_.clear();
        const auto result = reply.value("result").toObject();
        auto groups = result.value("groups").toArray();
        if (!result.contains("groups")) {
            QJsonArray types;
            for (const auto& key : result.value("typeKeys").toArray())
                types.append(QJsonObject{{"typeKey", key}});
            groups.append(QJsonObject{{"name", QStringLiteral("其他")}, {"types", types}});
        }
        for (const auto& entry : groups) {
            const auto group = entry.toObject();
            QTreeWidgetItem* parent = nullptr;
            for (const auto& value : group.value("types").toArray()) {
                const auto tool = value.toObject();
                const auto key = tool.value("typeKey").toString();
                if (key.isEmpty() || tools_.contains(key)) continue;
                if (!parent) {
                    parent = new QTreeWidgetItem(toolbox_, {group.value("name").toString(group.value("groupId").toString())});
                    parent->setExpanded(true);
                }
                typeKeys_.append(key);
                tools_.insert(key, tool);
                const auto name = tool.value("name").toString();
                auto* item = new QTreeWidgetItem(parent, {name.isEmpty() ? key : name + " · " + key});
                item->setData(0, Qt::UserRole, key);
                item->setToolTip(0, QStringLiteral("%1\n输入 %2 个，输出 %3 个\n双击添加到当前任务")
                    .arg(key).arg(tool.value("inputs").toArray().size()).arg(tool.value("outputs").toArray().size()));
                if (!toolbox_->currentItem()) toolbox_->setCurrentItem(item);
            }
        }
        toolbox_->setHeaderLabel(typeKeys_.isEmpty() ? QStringLiteral("工具箱 · 暂无可用工具")
                                                     : QStringLiteral("工具箱 · %1 个工具").arg(typeKeys_.size()));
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
        QHash<QString, int> nameCounts;
        for (const QJsonValue& value : projects) {
            ++nameCounts[value.toObject().value(QStringLiteral("name")).toString()];
        }
        QTreeWidgetItem* currentItem = nullptr;
        for (const QJsonValue& value : projects) {
            const QJsonObject project = value.toObject();
            const QString name = project.value(QStringLiteral("name")).toString();
            const QString id = project.value(QStringLiteral("projectId")).toString();
            const QString path = project.value(QStringLiteral("path")).toString();
            QString label = name;
            if (nameCounts.value(name) > 1) {
                // Put the session ID first so even clipped rows are distinguishable.
                label = QStringLiteral("#%1 · %2 · %3").arg(id, name,
                    path.isEmpty() ? QStringLiteral("未保存") : path);
            }
            auto* item = new QTreeWidgetItem(tree_, {label});
            item->setToolTip(0, QStringLiteral("%1\n编号：%2\n路径：%3").arg(name, id,
                path.isEmpty() ? QStringLiteral("未保存") : path));
            item->setData(0, Qt::UserRole, QStringLiteral("project"));
            item->setData(0, Qt::UserRole + 1, id);
            if (id == projectId_) {
                currentItem = item;
            }
        }
        if (currentItem) {
            tree_->setCurrentItem(currentItem);
        }
        refreshCurrentProject();
    });
}

void MainWindow::refreshCurrentProject(bool reloadTasks)
{
    call("project.current", {}, [this, reloadTasks, serial = refreshSerial_](const QJsonObject& reply) {
        if (serial != refreshSerial_) return;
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
            loadPorts({});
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
        if (reloadTasks) refreshTasks();
    });
}

void MainWindow::refreshTasks()
{
    if (projectId_.isEmpty()) {
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    call("task.list", params, [this, params](const QJsonObject& reply) {
        if (params.value("projectId") != projectId_) return;
        const QSignalBlocker blocker(tree_);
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
            const auto name = task.value("name").toString();
            auto* item = new QTreeWidgetItem(projectItem, {QString("%1 · %2 · %3")
                .arg(task.value("index").toInt() + 1).arg(name, mark)});
            item->setToolTip(0, name + "\n" + id);
            item->setData(0, Qt::UserRole, QStringLiteral("task"));
            item->setData(0, Qt::UserRole + 1, id);
            if (taskId_ == id) selected = item;
        }
        if (!selected) {
            selected = projectItem->child(0);
            taskId_ = selected ? selected->data(0, Qt::UserRole + 1).toString() : QString();
            nodeId_.clear();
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
        loadPorts({});
        nodeTitle_->setText(QStringLiteral("未选择节点"));
        return;
    }
    QJsonObject params;
    params.insert(QStringLiteral("projectId"), projectId_);
    params.insert(QStringLiteral("taskId"), taskId_);
    call(QStringLiteral("node.list"), params, [this, params](const QJsonObject& reply) {
        if (params.value("projectId") != projectId_ || params.value("taskId") != taskId_) return;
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
        const QSignalBlocker blocker(tree_);
        while (taskItem->childCount() > 0) {
            delete taskItem->takeChild(0);
        }
        taskNodes_ = reply.value("result").toObject().value("nodes").toArray();
        QTreeWidgetItem* selected = nullptr;
        for (const QJsonValue& value : taskNodes_) {
            const QJsonObject node = value.toObject();
            const QString id = node.value(QStringLiteral("nodeId")).toString();
            auto* item = new QTreeWidgetItem(taskItem, {QStringLiteral("%1 %2")
                                                            .arg(node.value(QStringLiteral("index")).toInt())
                                                            .arg(node.value(QStringLiteral("name")).toString())});
            item->setData(0, Qt::UserRole, QStringLiteral("node"));
            item->setData(0, Qt::UserRole + 1, id);
            item->setToolTip(0, id);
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
            call(QStringLiteral("node.get"), getParams, [this, getParams](const QJsonObject& nodeReply) {
                if (getParams.value("projectId") != projectId_ || getParams.value("taskId") != taskId_
                    || getParams.value("nodeId") != nodeId_) return;
                const QJsonObject node = nodeReply.value(QStringLiteral("result")).toObject();
                nodeTitle_->setText(QStringLiteral("节点 %1").arg(node.value(QStringLiteral("nodeId")).toString()));
                nodeName_->setText(node.value(QStringLiteral("name")).toString());
                nodeType_->setText(node.value(QStringLiteral("typeKey")).toString());
                nodeState_->setText(node.value(QStringLiteral("state")).toString());
                nodeTask_->setText(taskId_);
                loadPorts(node);
            });
        } else {
            nodeId_.clear();
            nodeTitle_->setText(QStringLiteral("未选择节点"));
            loadPorts({});
        }
    });
}

void MainWindow::loadPorts(const QJsonObject& node)
{
    const QSignalBlocker blocker(portGroup_);
    const auto oldGroup = portGroup_->currentText();
    const auto oldNode = portNode_;
    portGroup_->clear();
    portNode_ = {};
    ++portSerial_;
    portWarning_->setText(node.value("warning").toString());
    portWarning_->setVisible(!portWarning_->text().isEmpty());
    defaultActions_->hide();
    if (node.isEmpty()) {
        taskNodes_ = {};
        bindingTable_->setRowCount(0);
        return;
    }
    portNode_ = {{"projectId", projectId_}, {"taskId", taskId_}, {"nodeId", nodeId_}};
    const auto tool = tools_.value(node.value("typeKey").toString());
    QJsonArray options, data, inputs;
    const bool legacy = node.value("legacyInputs").toBool() && node.value("typeKey") == "System.Text";
    QJsonArray legacyTypes;
    if (legacy) {
        for (const auto& entry : tool.value("inputs").toArray()) {
            const auto port = entry.toObject();
            if (port.value("role") == "data" && port.contains("acceptedTypes")) {
                legacyTypes = port.value("acceptedTypes").toArray();
                break;
            }
        }
    }
    for (const auto& entry : tool.value("inputs").toArray()) {
        auto port = entry.toObject();
        const int number = port.value("slot").toInt();
        if (legacy && number >= 250) {
            port = {{"slot", number}, {"name", QString("数据%1").arg(number)}, {"role", "data"},
                    {"acceptedTypes", legacyTypes}};
        }
        const auto role = port.value("role").toString();
        if (role == "option") options.append(port);
        else if (role == "data") data.append(port);
        else inputs.append(port);
    }
    // Only query defaults for the displayed page. A tool may declare 256 inputs.
    auto addPages = [this](QString title, const QJsonArray& ports, QString direction) {
        constexpr int pageSize = 20;
        for (int start = 0; start < ports.size(); start += pageSize) {
            QJsonArray page;
            for (int i = start; i < ports.size() && i < start + pageSize; ++i) page.append(ports.at(i));
            auto label = title;
            if (ports.size() > pageSize)
                label += QString(" · %1–%2").arg(page.first().toObject().value("slot").toInt())
                                               .arg(page.last().toObject().value("slot").toInt());
            portGroup_->addItem(label, page);
            portGroup_->setItemData(portGroup_->count()-1, direction, Qt::UserRole+1);
        }
    };
    addPages("输入参数", options, "input");
    addPages("数据输入", data, "input");
    addPages("输入", inputs, "input");
    addPages("输出", tool.value("outputs").toArray(), "output");
    if (oldNode == portNode_ && portGroup_->findText(oldGroup) >= 0) portGroup_->setCurrentText(oldGroup);
    else bindingTable_->setRowCount(0);
    refreshBindings();
}

QJsonObject MainWindow::selectedPort() const
{
    if (busy_ || portNode_.value("projectId") != projectId_ || portNode_.value("taskId") != taskId_
        || portNode_.value("nodeId") != nodeId_) return {};
    const int row = bindingTable_->currentRow();
    if (row < 0) return {};
    return portGroup_->currentData().toJsonArray().at(row).toObject();
}

QString MainWindow::outputLabel(const QJsonObject& variable) const
{
    const int slot = variable.value("slot").toInt();
    for (const auto& entry : taskNodes_) {
        const auto node = entry.toObject();
        if (node.value("nodeId") != variable.value("nodeId")) continue;
        const auto tool = tools_.value(node.value("typeKey").toString());
        for (const auto& output : tool.value("outputs").toArray()) {
            const auto port = output.toObject();
            if (port.value("slot").toInt() == slot)
                return QString("%1 · %2").arg(slot).arg(port.value("name").toString());
        }
    }
    return variable.value("name").toString();
}

void MainWindow::refreshOutputs(const QJsonArray& ports, int serial)
{
    // Public outputs exist independently of any explicit write target.
    auto params = portNode_;
    params.insert("scope", "node");
    call("variable.list", params, [this, params, ports, serial](const QJsonObject& reply) {
        if (serial != portSerial_ || busy_) return;
        QHash<int, QString> ids;
        for (const auto& entry : reply.value("result").toObject().value("variables").toArray()) {
            const auto output = entry.toObject();
            if (output.value("direction") == "output")
                ids.insert(output.value("slot").toInt(), output.value("variableId").toString());
        }
        for (int row = 0; row < ports.size(); ++row) {
            const auto id = ids.value(ports.at(row).toObject().value("slot").toInt());
            if (id.isEmpty()) continue;
            auto query = params;
            query.insert("variableId", id);
            call("variable.get", query, [this, row, serial, id](const QJsonObject& response) {
                if (serial != portSerial_) return;
                const auto output = response.value("result").toObject();
                bindingTable_->item(row, 2)->setText(output.value("type").toString());
                for (int col : {3, 5}) {
                    const auto value = output.value(col == 3 ? "value" : "initialValue");
                    if (value.isUndefined()) continue;
                    auto* item = bindingTable_->item(row, col);
                    const auto text = displayValue(value);
                    item->setText(text.isEmpty() ? "\"\"" : text);
                    item->setToolTip(QString("节点公开输出 #%1（只读）\n%2").arg(id, item->text()));
                }
            });
        }
    });
}

void MainWindow::refreshBindings()
{
    const int serial = ++portSerial_;
    const auto ports = portGroup_->currentData().toJsonArray();
    const auto direction = portGroup_->currentData(Qt::UserRole+1).toString();
    const bool input = direction == "input";
    bindingTable_->setColumnHidden(5, input);
    defaultActions_->setVisible(input);
    if (ports.isEmpty() || busy_) {
        bindingTable_->setRowCount(0);
        return;
    }
    const int selected = bindingTable_->currentRow();
    bindingTable_->setRowCount(0);
    bindingTable_->setRowCount(ports.size());
    for (int i = 0; i < ports.size(); ++i) {
        const auto port = ports.at(i).toObject();
        const auto types = portTypes(port);
        const auto name = port.value("name").toString() + (port.value("required").toBool() ? " *" : "");
        bindingTable_->setItem(i, 0, new QTableWidgetItem(QString::number(port.value("slot").toInt())));
        bindingTable_->setItem(i, 1, new QTableWidgetItem(name));
        bindingTable_->setItem(i, 2, new QTableWidgetItem(types.size() == 1 ? types.first() : "多类型"));
        bindingTable_->item(i, 2)->setToolTip(types.join(", "));
        bindingTable_->setItem(i, 3, new QTableWidgetItem("—"));
        bindingTable_->setItem(i, 4, new QTableWidgetItem(input ? "未设置" : "节点自身"));
        if (!input) bindingTable_->setItem(i, 5, new QTableWidgetItem("—"));
        if (port.contains("defaultValue"))
            bindingTable_->item(i, 1)->setToolTip("工具箱默认值 " + displayValue(port.value("defaultValue")));
    }
    bindingTable_->selectRow(selected >= 0 && selected < ports.size() ? selected : 0);
    if (!input) refreshOutputs(ports, serial);
    call("node.bindings", portNode_, [this, serial, ports, direction, input](const QJsonObject& reply) {
        if (serial != portSerial_) return;
        QHash<int, QJsonObject> bindings;
        for (const auto& entry : reply.value("result").toObject().value("bindings").toArray()) {
            const auto b = entry.toObject();
            if (b.value("direction") == direction) bindings.insert(b.value("slot").toInt(), b.value("variable").toObject());
        }
        for (int i = 0; i < ports.size(); ++i) {
            const int number = ports.at(i).toObject().value("slot").toInt();
            auto variable = bindings.value(number);
            auto* source = bindingTable_->item(i, 4);
            source->setData(Qt::UserRole + 1, variable);
            if (variable.value("scope") == "node") {
                const auto nodeId = variable.value("nodeId").toString();
                source->setText(QString("上游 %1 · #%2").arg(nodeId, variable.value("variableId").toString()));
                source->setData(Qt::UserRole, source->text());
                variable.insert("projectId", portNode_.value("projectId"));
                call("variable.get", variable, [this, serial, i, nodeId](const QJsonObject& response) {
                    if (serial != portSerial_) return;
                    const auto output = response.value("result").toObject();
                    auto* item = bindingTable_->item(i, 4);
                    item->setText(QString("上游 %1 · %2").arg(nodeId, outputLabel(output)));
                    item->setData(Qt::UserRole, item->text());
                    item->setToolTip(item->text() + " (#" + output.value("variableId").toString() + ")");
                });
            } else if (!variable.isEmpty()) {
                const bool task = variable.value("scope") == "task";
                const auto id = variable.value("variableId").toString();
                auto* table = task ? taskVarTable_ : projectVarTable_;
                QString target = (task ? "任务 #" : "工程 #") + id;
                for (int j = 0; j < table->rowCount(); ++j)
                    if (table->item(j, 0)->data(Qt::UserRole).toString() == id)
                        target += " " + table->item(j, 0)->text();
                source->setText(target);
                source->setData(Qt::UserRole, target);
                source->setToolTip(target);
            }
            if (!input) continue;
            auto params = portNode_;
            params.insert("slot", number);
            call("node.default.get", params, [this, serial, i](const QJsonObject& r) {
                if (serial != portSerial_) return;
                const auto result = r.value("result").toObject();
                auto* value = bindingTable_->item(i, 3);
                auto* source = bindingTable_->item(i, 4);
                value->setData(Qt::UserRole, result);
                if (result.contains("value")) {
                    const auto text = displayValue(result.value("value"));
                    value->setText(text.isEmpty() ? "\"\"" : text);
                    value->setToolTip(value->text());
                    bindingTable_->item(i, 2)->setText(result.value("type").toString());
                }
                const auto kind = result.value("source").toString();
                const auto target = source->data(Qt::UserRole).toString();
                if (kind != "variable") {
                    QString label = kind == "instance" ? "实例默认值" : kind == "toolbox" ? "工具箱默认值" : "未设置";
                    if (!target.isEmpty()) label += " · 已绑定 " + target;
                    source->setText(label);
                    source->setToolTip(source->text());
                }
            });
        }
    });
}

void MainWindow::refreshVariables()
{
    ++variableSerial_;
    if (projectId_.isEmpty() || busy_) return;
    refreshCurrentProject(false);
    for (auto* table : {projectVarTable_, taskVarTable_}) {
        const QString scope = table == projectVarTable_ ? "project" : "task";
        const auto params = scopeParams(scope);
        if (table->property("scope").toJsonObject() != params) {
            table->setRowCount(0);
            table->setProperty("scope", params);
        }
        if (scope == "task" && taskId_.isEmpty()) continue;
        call("variable.list", params, [this, table, scope, serial = variableSerial_](const QJsonObject& reply) {
            if (serial != variableSerial_ || busy_) return;
            fillVariableTable(table, reply.value("result").toObject().value("variables").toArray(), scope);
        });
    }
}

void MainWindow::fillVariableTable(QTableWidget* table, const QJsonArray& variables, const QString& scope)
{
    const auto selected = table->selectedItems();
    const auto previous = selected.isEmpty() ? QString() : selected.first()->data(Qt::UserRole).toString();
    table->setRowCount(0);
    table->setRowCount(variables.size());
    for (int row = 0; row < variables.size(); ++row) {
        const auto variable = variables.at(row).toObject();
        const auto id = variable.value("variableId").toString();
        auto* name = new QTableWidgetItem(variable.value("name").toString());
        name->setData(Qt::UserRole, id);
        name->setData(Qt::UserRole + 1, variable.value("isAuto").toBool());
        table->setItem(row, 0, name);
        table->setItem(row, 1, new QTableWidgetItem(variable.value("type").toString()));
        table->setItem(row, 2, new QTableWidgetItem("…"));
        table->setItem(row, 3, new QTableWidgetItem("…"));
        QString source = variable.value("temporary").toBool() ? "临时" : "普通";
        if (variable.value("isAuto").toBool()) {
            source = QString("自动 · %1 · %2 #%3").arg(variable.value("nodeId").toString(),
                variable.value("direction") == "input" ? "输入" : "输出").arg(variable.value("slot").toInt());
        }
        name->setToolTip(QString("%1 (#%2)\n%3").arg(name->text(), id, source));
        table->setItem(row, 4, new QTableWidgetItem(source));
        table->item(row, 4)->setToolTip(source);
        if (id == previous) table->selectRow(row);

        auto params = scopeParams(scope);
        params.insert("variableId", id);
        call("variable.get", params, [this, table, row, serial = variableSerial_](const QJsonObject& reply) {
            if (serial != variableSerial_ || busy_ || row >= table->rowCount()) return;
            const auto result = reply.value("result").toObject();
            for (int column : {2, 3}) {
                const auto value = result.value(column == 2 ? "initialValue" : "value");
                auto* item = table->item(row, column);
                item->setData(Qt::UserRole, value);
                const auto text = displayValue(value);
                item->setText(value.isUndefined() ? "—" : text.isEmpty() ? "\"\"" : text);
                item->setToolTip(item->text());
            }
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
        *ok = text.trimmed() == "null" || text.isEmpty();
        return QJsonValue::Null;
    }
    if (type == "Array" || type == "Struct" || type == "Enum") {
        const auto json = QJsonDocument::fromJson(text.toUtf8());
        *ok = type == "Array" ? json.isArray() : json.isObject();
        return json.isArray() ? QJsonValue(json.array()) : QJsonValue(json.object());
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
        *ok = parsed && qIsFinite(number);
        if (type == "Float" && !qIsFinite(static_cast<float>(number))) *ok = false;
        return number;
    }
    if (type == "Int64") return QString::number(text.toLongLong(ok));
    if (type == "UInt64") return QString::number(text.toULongLong(ok));
    if (type == "UInt32") {
        const auto value = text.toUInt(ok);
        return static_cast<qint64>(value);
    }
    if (type == QStringLiteral("Int8") || type == QStringLiteral("UInt8") || type == QStringLiteral("Int16")
        || type == QStringLiteral("UInt16") || type == QStringLiteral("Int32")
        || type == QStringLiteral("Char")) {
        bool parsed = false;
        const int number = text.toInt(&parsed);
        if (type == "Int8" && (number < -128 || number > 127)) parsed = false;
        if (type == "UInt8" && (number < 0 || number > 255)) parsed = false;
        if (type == "Int16" && (number < -32768 || number > 32767)) parsed = false;
        if (type == "UInt16" && (number < 0 || number > 65535)) parsed = false;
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
        return QString::number(value.toDouble(), 'g', QLocale::FloatingPointShortest);
    }
    if (value.isString()) {
        return value.toString();
    }
    const auto json = value.isArray() ? QJsonDocument(value.toArray()) : QJsonDocument(value.toObject());
    return QString::fromUtf8(json.toJson(QJsonDocument::Compact));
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
    if (kind == QStringLiteral("node")) {
        const auto task = item->parent()->data(0, Qt::UserRole + 1).toString();
        if (task == taskId_ && id == nodeId_) return;
        if (task != taskId_) {
            taskId_ = task;
            refreshVariables();
        }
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
        call(QStringLiteral("project.saveAs"), params, [this](const QJsonObject&) { refreshAll(); });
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
    const auto name = QInputDialog::getText(this, "新建任务", "任务名称", QLineEdit::Normal, "inspect", &ok).trimmed();
    if (!ok || name.isEmpty()) return;
    QJsonObject params{{"projectId", projectId_}, {"name", name}};
    call("task.create", params, [this, params](const QJsonObject& reply) {
        if (params.value("projectId") != projectId_) return;
        taskId_ = reply.value("result").toObject().value("taskId").toString();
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
    call("task.remove", params, [this, params](const QJsonObject&) {
        if (params.value("projectId") != projectId_ || params.value("taskId") != taskId_) return;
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
    call("task.get", getParams, [this, getParams](const QJsonObject& reply) {
        const bool selected = reply.value("result").toObject().value("selected").toBool();
        auto params = getParams;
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
    createNodeOfType({});
}

void MainWindow::createNodeOfType(const QString& key)
{
    if (busy_ || !client_.isConnected()) return;
    if (projectId_.isEmpty() || taskId_.isEmpty()) {
        QMessageBox::information(this, QStringLiteral("添加节点"), QStringLiteral("请先打开工程并选择任务。"));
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
    auto* idEdit = new QLineEdit;
    auto* nameEdit = new QLineEdit;
    auto* typeBox = new QComboBox;
    typeBox->addItems(typeKeys_);
    if (!key.isEmpty()) typeBox->setCurrentText(key);
    auto updateName = [this, nameEdit](const QString& type) {
        if (!nameEdit->isModified()) nameEdit->setText(tools_.value(type).value("name").toString(type));
    };
    updateName(typeBox->currentText());
    connect(typeBox, &QComboBox::currentTextChanged, &dialog, updateName);
    QStringList ids;
    for (QTreeWidgetItemIterator it(tree_); *it; ++it) {
        if ((*it)->data(0, Qt::UserRole) == "node" && (*it)->parent()->data(0, Qt::UserRole + 1) == taskId_)
            ids.append((*it)->data(0, Qt::UserRole + 1).toString());
    }
    int index = 1;
    while (ids.contains(QStringLiteral("node%1").arg(index))) ++index;
    idEdit->setText(QStringLiteral("node%1").arg(index));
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
    call(QStringLiteral("node.create"), params, [this, params, nodeId](const QJsonObject&) {
        if (params.value("projectId") != projectId_ || params.value("taskId") != taskId_) return;
        refreshVariables();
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
    call(QStringLiteral("node.remove"), params, [this, params](const QJsonObject&) {
        if (params.value("projectId") != projectId_ || params.value("taskId") != taskId_) return;
        refreshVariables();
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

void MainWindow::configureNode()
{
    if (nodeId_.isEmpty()) {
        statusBar()->showMessage(QStringLiteral("请先选择节点"), 4000);
        return;
    }
    QJsonObject params{{"projectId", projectId_}, {"taskId", taskId_}, {"nodeId", nodeId_}};
    call("node.config.get", params, [this, params](const QJsonObject& reply) mutable {
        const auto config = reply.value("result").toObject().value("config");
        if (!config.isObject()) return;
        QDialog dialog(this);
        dialog.setWindowTitle(QStringLiteral("节点配置 · %1").arg(params.value("nodeId").toString()));
        dialog.resize(600, 440);
        auto* layout = new QVBoxLayout(&dialog);
        auto* editor = new QPlainTextEdit(QString::fromUtf8(QJsonDocument(config.toObject()).toJson()));
        layout->addWidget(editor);
        auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
        layout->addWidget(buttons);
        connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
        connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
            QJsonParseError error;
            const auto doc = QJsonDocument::fromJson(editor->toPlainText().toUtf8(), &error);
            if (!doc.isObject()) {
                QMessageBox::warning(&dialog, QStringLiteral("配置无效"), error.error == QJsonParseError::NoError
                    ? QStringLiteral("配置必须是 JSON 对象") : error.errorString());
                return;
            }
            params.insert("config", doc.object());
            dialog.accept();
        });
        connect(&client_, &ProtocolClient::disconnected, &dialog, &QDialog::reject);
        if (dialog.exec() == QDialog::Accepted) {
            call("node.config.set", params, [this](const QJsonObject&) {
                statusBar()->showMessage(QStringLiteral("节点配置已应用"), 4000);
                refreshNodes();
            });
        }
    });
}

void MainWindow::editDefault(bool clear)
{
    const auto port = selectedPort();
    if (port.isEmpty() || portGroup_->currentData(Qt::UserRole+1) != "input") return;
    auto params = portNode_;
    params.insert("slot", port.value("slot"));
    const auto info = bindingTable_->item(bindingTable_->currentRow(), 3)->data(Qt::UserRole).toJsonObject();
    const auto instance = info.value("instanceDefault").toObject();
    if (clear) {
        call("node.default.clear", params, [this](const QJsonObject&) { refreshVariables(); refreshBindings(); });
        return;
    }
    QDialog dialog(this);
    dialog.setWindowTitle("输入默认值 · " + port.value("name").toString());
    auto* form = new QFormLayout(&dialog);
    auto* type = new QComboBox;
    type->addItems(portTypes(port));
    type->setCurrentText(instance.value("type").toString(info.value("type").toString("String")));
    auto* edit = new QLineEdit;
    const auto initial = instance.value("value").isUndefined() ? port.value("defaultValue") : instance.value("value");
    if (!initial.isUndefined()) edit->setText(displayValue(initial));
    if (port.contains("defaultValue"))
        form->addRow("工具箱默认值", new QLabel(displayValue(port.value("defaultValue"))));
    if (info.value("source") == "variable") form->addRow(new QLabel("已绑定变量，变量有值时优先使用变量。"));
    form->addRow("类型", type);
    form->addRow("实例默认值", edit);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(&client_, &ProtocolClient::disconnected, &dialog, &QDialog::reject);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, [&] {
        bool ok = false;
        const auto value = parseTypedValue(type->currentText(), edit->text(), &ok);
        if (!ok || type->currentText().isEmpty()) {
            QMessageBox::warning(&dialog, "默认值无效", "请检查类型和取值范围，布尔值可填写 true 或 false。");
            return;
        }
        params.insert("type", type->currentText());
        params.insert("value", value);
        dialog.accept();
    });
    if (dialog.exec() == QDialog::Accepted)
        call("node.default.set", params, [this](const QJsonObject&) { refreshVariables(); refreshBindings(); });
}

void MainWindow::bindNode()
{
    const auto port = selectedPort();
    if (port.isEmpty()) return;
    auto params = portNode_;
    params.insert("direction", portGroup_->currentData(Qt::UserRole+1).toString());
    params.insert("slot", port.value("slot"));
    const auto types = portTypes(port);
    const auto binding = bindingTable_->item(bindingTable_->currentRow(), 4)->data(Qt::UserRole + 1).toJsonObject();
    QDialog dialog(this);
    dialog.setWindowTitle("绑定槽位");
    auto* form = new QFormLayout(&dialog);
    auto* scope = new QComboBox;
    scope->addItem("工程变量", "project");
    scope->addItem("任务变量", "task");
    auto* upstream = new QComboBox;
    if (params.value("direction") == "input") {
        for (const auto& entry : taskNodes_) {
            const auto node = entry.toObject();
            const auto id = node.value("nodeId").toString();
            if (id == nodeId_) break;
            upstream->addItem(QString("%1 · %2 (%3)").arg(node.value("index").toInt())
                                  .arg(node.value("name").toString(), id), id);
        }
        if (upstream->count()) scope->addItem("上游节点输出", "node");
    }
    auto* variableId = new QComboBox;
    variableId->setPlaceholderText("没有匹配类型的变量");
    form->addRow("槽位", new QLabel(bindingTable_->item(bindingTable_->currentRow(), 1)->text()));
    form->addRow("作用域", scope);
    form->addRow("来源节点", upstream);
    form->addRow("变量", variableId);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    auto updateSelection = [=] {
        int index = -1;
        if (scope->currentData().toString() == binding.value("scope").toString()
            && (scope->currentData() != "node" || upstream->currentData().toString() == binding.value("nodeId").toString()))
            index = variableId->findData(binding.value("variableId").toString());
        if (index < 0 && variableId->count()) index = 0;
        variableId->setCurrentIndex(index);
        buttons->button(QDialogButtonBox::Ok)->setEnabled(variableId->currentIndex() >= 0);
    };
    auto fillVariables = [=] {
        const bool nodeScope = scope->currentData() == "node";
        form->setRowVisible(upstream, nodeScope);
        variableId->clear();
        variableId->setPlaceholderText("没有匹配类型的变量");
        if (nodeScope) {
            updateSelection();
            const auto sourceId = upstream->currentData().toString();
            QJsonObject query{{"projectId", params.value("projectId")}, {"taskId", params.value("taskId")},
                              {"scope", "node"}, {"nodeId", sourceId}};
            variableId->setPlaceholderText("正在读取公开输出…");
            call("variable.list", query, [=, guard = QPointer<QComboBox>(upstream)](const QJsonObject& reply) {
                if (!guard || scope->currentData() != "node" || upstream->currentData() != sourceId) return;
                variableId->clear();
                variableId->setPlaceholderText("没有匹配类型的输出");
                for (const auto& entry : reply.value("result").toObject().value("variables").toArray()) {
                    const auto output = entry.toObject();
                    const auto type = output.value("type").toString();
                    if (output.value("direction") != "output" || output.value("nodeId") != sourceId
                        || (!types.isEmpty() && !types.contains(type))) continue;
                    const auto id = output.value("variableId").toString();
                    variableId->addItem(QString("%1 · %2 (#%3)").arg(outputLabel(output), type, id), id);
                }
                updateSelection();
            });
            return;
        }
        auto* table = scope->currentData() == "project" ? projectVarTable_ : taskVarTable_;
        for (int i = 0; i < table->rowCount(); ++i) {
            auto* item = table->item(i, 0);
            const auto id = item->data(Qt::UserRole).toString();
            const auto type = table->item(i, 1)->text();
            if (!types.isEmpty() && !types.contains(type)) continue;
            variableId->addItem(QString("%1 · %2 (#%3)").arg(item->text(), type, id), id);
        }
        updateSelection();
    };
    const int boundScope = scope->findData(binding.value("scope").toString());
    if (boundScope >= 0) {
        scope->setCurrentIndex(boundScope);
        const int source = upstream->findData(binding.value("nodeId").toString());
        if (source >= 0) upstream->setCurrentIndex(source);
    }
    fillVariables();
    connect(scope, &QComboBox::currentIndexChanged, &dialog, fillVariables);
    connect(upstream, &QComboBox::currentIndexChanged, &dialog, fillVariables);
    if (boundScope < 0 && !variableId->count()) {
        scope->setCurrentIndex(1);
        if (!variableId->count() && upstream->count()) scope->setCurrentIndex(2);
    }
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    connect(&client_, &ProtocolClient::disconnected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || variableId->currentIndex() < 0 || selectedPort() != port) return;
    QJsonObject variable{{"scope", scope->currentData().toString()},
                         {"variableId", variableId->currentData().toString()}};
    if (scope->currentData() != "project") variable.insert("taskId", params.value("taskId"));
    if (scope->currentData() == "node") variable.insert("nodeId", upstream->currentData().toString());
    params.insert("variable", variable);
    call("node.bind", params, [this](const QJsonObject&) { refreshVariables(); refreshBindings(); });
}

void MainWindow::unbindNode()
{
    const auto port = selectedPort();
    if (port.isEmpty()) return;
    auto params = portNode_;
    params.insert("direction", portGroup_->currentData(Qt::UserRole+1).toString());
    params.insert("slot", port.value("slot"));
    call("node.unbind", params, [this](const QJsonObject&) { refreshVariables(); refreshBindings(); });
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
    typeBox->addItems({"Bool", "Int32", "Double", "String", "Int64", "UInt64", "Int8", "UInt8",
                       "Int16", "UInt16", "UInt32", "Float", "Char", "Array", "Struct", "Enum", "Unknown"});
    auto* initialEdit = new QLineEdit;
    initialEdit->setPlaceholderText("留空使用类型默认值");
    auto* separate = new QCheckBox("单独设置当前值");
    auto* valueEdit = new QLineEdit;
    valueEdit->setEnabled(false);
    connect(separate, &QCheckBox::toggled, valueEdit, &QWidget::setEnabled);
    connect(separate, &QCheckBox::toggled, &dialog, [initialEdit](bool enabled) {
        initialEdit->setPlaceholderText(enabled ? "请填写初始值" : "留空使用类型默认值");
    });
    auto* temporary = new QCheckBox(QStringLiteral("临时变量"));
    form->addRow(QStringLiteral("名称"), nameEdit);
    form->addRow(QStringLiteral("类型"), typeBox);
    form->addRow("初始值", initialEdit);
    form->addRow(separate);
    form->addRow("当前值", valueEdit);
    form->addRow(temporary);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    form->addRow(buttons);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    if (dialog.exec() != QDialog::Accepted || nameEdit->text().trimmed().isEmpty()) {
        return;
    }
    auto params = scopeParams(scope);
    const auto type = typeBox->currentText();
    params.insert("name", nameEdit->text().trimmed());
    params.insert("type", type);
    params.insert("temporary", temporary->isChecked());
    if (!initialEdit->text().isEmpty() || separate->isChecked()) {
        bool ok = false;
        const auto initial = parseTypedValue(type, initialEdit->text(), &ok);
        if (!ok) {
            QMessageBox::warning(this, "初始值无效", "请按所选类型填写初始值。单独设置当前值时也需填写初始值。");
            return;
        }
        params.insert("initialValue", initial);
        if (separate->isChecked()) {
            const auto current = parseTypedValue(type, valueEdit->text(), &ok);
            if (!ok) {
                QMessageBox::warning(this, "当前值无效", "请按所选类型填写当前值。");
                return;
            }
            params.insert("value", current);
        }
    }
    call("variable.create", params, [this](const QJsonObject&) { refreshVariables(); });
}

void MainWindow::changeVariable(const QString& command)
{
    auto* table = projectVarTable_->selectedItems().isEmpty() ? taskVarTable_ : projectVarTable_;
    if (busy_ || table->selectedItems().isEmpty()) {
        statusBar()->showMessage("请先选择变量", 3000);
        return;
    }
    const int row = table->selectedItems().first()->row();
    auto* name = table->item(row, 0);
    auto params = scopeParams(table == projectVarTable_ ? "project" : "task");
    if (table->property("scope").toJsonObject() != params) return;
    params.insert("variableId", name->data(Qt::UserRole).toString());
    if (command == "variable.remove" && name->data(Qt::UserRole + 1).toBool()) {
        statusBar()->showMessage("自动变量由所属节点管理，不能单独删除。", 4000);
        return;
    }
    if (command == "variable.setInitialValue" || command == "variable.setValue") {
        const bool initial = command == "variable.setInitialValue";
        const auto raw = table->item(row, initial ? 2 : 3)->data(Qt::UserRole);
        if (!raw.isValid()) return;
        const auto type = table->item(row, 1)->text();
        bool ok = false;
        const auto text = QInputDialog::getText(this, initial ? "修改初始值" : "修改当前值",
            name->text() + " · " + type, QLineEdit::Normal, displayValue(raw.toJsonValue()), &ok);
        if (!ok) return;
        const auto value = parseTypedValue(type, text, &ok);
        if (!ok) {
            QMessageBox::warning(this, "值无效", "请按变量类型填写新值。");
            return;
        }
        params.insert("value", value);
    }
    call(command, params, [this](const QJsonObject&) {
        refreshVariables();
        refreshBindings();
    });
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
