#include "CommandPanel.h"
#include <QVBoxLayout>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QMessageBox>
#include <QHeaderView>

CommandPanel::CommandPanel(QWidget *parent)
    : QWidget(parent)
{
    setupUi();

    connect(CommandManager::instance(), &CommandManager::customCommandsChanged,
            this, &CommandPanel::refreshCustomCommands);
    connect(CommandManager::instance(), &CommandManager::historyChanged,
            this, &CommandPanel::refreshHistory);

    refreshCustomCommands();
    refreshHistory();
}

void CommandPanel::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    auto *titleLabel = new QLabel("Commands");
    titleLabel->setStyleSheet("font-weight: bold; padding: 4px; color: #ccc;");
    mainLayout->addWidget(titleLabel);

    m_tabs = new QTabWidget();

    // ---- Custom Commands Tab ----
    auto *cmdWidget = new QWidget();
    auto *cmdLayout = new QVBoxLayout(cmdWidget);
    cmdLayout->setContentsMargins(4, 4, 4, 4);
    cmdLayout->setSpacing(4);

    m_cmdTree = new QTreeWidget();
    m_cmdTree->setHeaderLabels({"Name", "Command"});
    m_cmdTree->setColumnCount(2);
    m_cmdTree->header()->setStretchLastSection(true);
    m_cmdTree->setRootIsDecorated(false);
    m_cmdTree->setAlternatingRowColors(true);
    cmdLayout->addWidget(m_cmdTree);

    auto *cmdBtnLayout = new QHBoxLayout();
    cmdBtnLayout->setContentsMargins(0, 0, 0, 0);
    m_addBtn = new QPushButton("+");
    m_addBtn->setFixedSize(28, 24);
    m_addBtn->setToolTip("Add Command");
    cmdBtnLayout->addWidget(m_addBtn);

    m_editBtn = new QPushButton("E");
    m_editBtn->setFixedSize(28, 24);
    m_editBtn->setToolTip("Edit Command");
    cmdBtnLayout->addWidget(m_editBtn);

    m_removeBtn = new QPushButton("-");
    m_removeBtn->setFixedSize(28, 24);
    m_removeBtn->setToolTip("Remove Command");
    cmdBtnLayout->addWidget(m_removeBtn);

    m_runBtn = new QPushButton(">");
    m_runBtn->setFixedSize(28, 24);
    m_runBtn->setToolTip("Run Command");
    cmdBtnLayout->addWidget(m_runBtn);

    cmdBtnLayout->addStretch();
    cmdLayout->addLayout(cmdBtnLayout);
    cmdWidget->setLayout(cmdLayout);

    m_tabs->addTab(cmdWidget, "Custom");

    // ---- History Tab ----
    auto *histWidget = new QWidget();
    auto *histLayout = new QVBoxLayout(histWidget);
    histLayout->setContentsMargins(4, 4, 4, 4);
    histLayout->setSpacing(4);

    m_filterEdit = new QLineEdit();
    m_filterEdit->setPlaceholderText("Filter history...");
    m_filterEdit->setClearButtonEnabled(true);
    histLayout->addWidget(m_filterEdit);

    m_historyList = new QListWidget();
    m_historyList->setAlternatingRowColors(true);
    histLayout->addWidget(m_historyList);

    auto *histBtnLayout = new QHBoxLayout();
    histBtnLayout->setContentsMargins(0, 0, 0, 0);

    m_historyCountLabel = new QLabel("0 items");
    histBtnLayout->addWidget(m_historyCountLabel);
    histBtnLayout->addStretch();

    m_clearHistoryBtn = new QPushButton("Clear");
    m_clearHistoryBtn->setFixedSize(50, 24);
    histBtnLayout->addWidget(m_clearHistoryBtn);

    histLayout->addLayout(histBtnLayout);
    histWidget->setLayout(histLayout);

    m_tabs->addTab(histWidget, "History");

    mainLayout->addWidget(m_tabs);
    setLayout(mainLayout);

    // Connections
    connect(m_addBtn, &QPushButton::clicked, this, &CommandPanel::onAddCommand);
    connect(m_editBtn, &QPushButton::clicked, this, &CommandPanel::onEditCommand);
    connect(m_removeBtn, &QPushButton::clicked, this, &CommandPanel::onRemoveCommand);
    connect(m_runBtn, &QPushButton::clicked, this, &CommandPanel::onRunCommand);
    connect(m_cmdTree, &QTreeWidget::itemDoubleClicked, [this](QTreeWidgetItem *, int) {
        onRunCommand();
    });
    connect(m_historyList, &QListWidget::itemDoubleClicked, this, &CommandPanel::onHistoryItemClicked);
    connect(m_filterEdit, &QLineEdit::textChanged, this, &CommandPanel::onFilterChanged);
    connect(m_clearHistoryBtn, &QPushButton::clicked, [this]() {
        if (QMessageBox::question(this, "Clear History", "Clear all command history?") == QMessageBox::Yes) {
            CommandManager::instance()->clearHistory();
        }
    });
}

void CommandPanel::onAddCommand()
{
    bool ok;
    QString name = QInputDialog::getText(this, "Add Command", "Name:", QLineEdit::Normal, "", &ok);
    if (!ok || name.isEmpty()) return;

    QString cmd = QInputDialog::getText(this, "Add Command", "Command:", QLineEdit::Normal, "", &ok);
    if (!ok || cmd.isEmpty()) return;

    QString cat = QInputDialog::getText(this, "Add Command", "Category (optional):", QLineEdit::Normal, "General", &ok);

    CustomCommand cc;
    cc.name = name;
    cc.command = cmd;
    cc.category = ok ? cat : "General";
    CommandManager::instance()->addCustomCommand(cc);
}

void CommandPanel::onEditCommand()
{
    auto *item = m_cmdTree->currentItem();
    if (!item) return;

    int idx = m_cmdTree->indexOfTopLevelItem(item);
    if (idx < 0) return;

    auto cmds = CommandManager::instance()->getCustomCommands();
    if (idx >= cmds.size()) return;

    CustomCommand cc = cmds[idx];

    bool ok;
    QString name = QInputDialog::getText(this, "Edit Command", "Name:", QLineEdit::Normal, cc.name, &ok);
    if (!ok) return;

    QString cmd = QInputDialog::getText(this, "Edit Command", "Command:", QLineEdit::Normal, cc.command, &ok);
    if (!ok) return;

    QString cat = QInputDialog::getText(this, "Edit Command", "Category:", QLineEdit::Normal, cc.category, &ok);

    cc.name = name;
    cc.command = cmd;
    cc.category = ok ? cat : cc.category;
    CommandManager::instance()->updateCustomCommand(idx, cc);
}

void CommandPanel::onRemoveCommand()
{
    auto *item = m_cmdTree->currentItem();
    if (!item) return;

    int idx = m_cmdTree->indexOfTopLevelItem(item);
    if (QMessageBox::question(this, "Remove", "Remove this command?") == QMessageBox::Yes) {
        CommandManager::instance()->removeCustomCommand(idx);
    }
}

void CommandPanel::onRunCommand()
{
    auto *item = m_cmdTree->currentItem();
    if (!item) return;

    int idx = m_cmdTree->indexOfTopLevelItem(item);
    auto cmds = CommandManager::instance()->getCustomCommands();
    if (idx >= 0 && idx < cmds.size()) {
        emit executeCommand(cmds[idx].command);
    }
}

void CommandPanel::onHistoryItemClicked(QListWidgetItem *item)
{
    if (!item) return;
    emit executeCommand(item->text());
}

void CommandPanel::onFilterChanged(const QString &text)
{
    for (int i = 0; i < m_historyList->count(); ++i) {
        auto *item = m_historyList->item(i);
        item->setHidden(!text.isEmpty() && !item->text().contains(text, Qt::CaseInsensitive));
    }
}

void CommandPanel::refreshCustomCommands()
{
    m_cmdTree->clear();
    auto cmds = CommandManager::instance()->getCustomCommands();

    // Group by category
    QStringList categories = CommandManager::instance()->getCategories();
    if (categories.isEmpty()) categories << "General";

    for (const QString &cat : categories) {
        auto *catItem = new QTreeWidgetItem(m_cmdTree);
        catItem->setText(0, cat);
        catItem->setExpanded(true);

        for (const auto &cmd : cmds) {
            if (cmd.category == cat || (cat == "General" && cmd.category.isEmpty())) {
                auto *cmdItem = new QTreeWidgetItem(catItem);
                cmdItem->setText(0, cmd.name);
                cmdItem->setText(1, cmd.command);
                cmdItem->setToolTip(1, cmd.command);
            }
        }
    }
}

void CommandPanel::refreshHistory()
{
    m_historyList->clear();
    auto history = CommandManager::instance()->getHistory();
    for (const auto &h : history) {
        m_historyList->addItem(h);
    }
    m_historyCountLabel->setText(QString("%1 / %2 items")
        .arg(history.size()).arg(CommandManager::instance()->maxHistorySize()));
}
