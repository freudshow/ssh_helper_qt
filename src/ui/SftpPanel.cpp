#include "SftpPanel.h"
#include <QHBoxLayout>
#include <QHeaderView>
#include <QFileDialog>
#include <QInputDialog>
#include <QMessageBox>
#include <QFileInfo>

SftpPanel::SftpPanel(QWidget *parent)
    : QWidget(parent)
{
    setupUi();
}

void SftpPanel::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);
    mainLayout->setContentsMargins(4, 4, 4, 4);
    mainLayout->setSpacing(4);

    // Title
    auto *titleLabel = new QLabel("SFTP Browser");
    titleLabel->setStyleSheet("font-weight: bold; padding: 4px; color: #ccc;");
    mainLayout->addWidget(titleLabel);

    // Path bar
    auto *pathLayout = new QHBoxLayout();
    pathLayout->setContentsMargins(0, 0, 0, 0);
    pathLayout->setSpacing(2);

    m_upBtn = new QToolButton();
    m_upBtn->setText("..");
    m_upBtn->setToolTip("Go up");
    m_upBtn->setFixedSize(28, 24);
    pathLayout->addWidget(m_upBtn);

    m_pathEdit = new QLineEdit();
    m_pathEdit->setPlaceholderText("/path");
    pathLayout->addWidget(m_pathEdit);

    m_refreshBtn = new QToolButton();
    m_refreshBtn->setText("R");
    m_refreshBtn->setToolTip("Refresh");
    m_refreshBtn->setFixedSize(28, 24);
    pathLayout->addWidget(m_refreshBtn);

    mainLayout->addLayout(pathLayout);

    // Toolbar
    auto *toolLayout = new QHBoxLayout();
    toolLayout->setContentsMargins(0, 0, 0, 0);
    toolLayout->setSpacing(2);

    m_downloadBtn = new QToolButton();
    m_downloadBtn->setText("DL");
    m_downloadBtn->setToolTip("Download");
    m_downloadBtn->setFixedSize(36, 24);
    toolLayout->addWidget(m_downloadBtn);

    m_uploadBtn = new QToolButton();
    m_uploadBtn->setText("UL");
    m_uploadBtn->setToolTip("Upload");
    m_uploadBtn->setFixedSize(36, 24);
    toolLayout->addWidget(m_uploadBtn);

    m_mkdirBtn = new QToolButton();
    m_mkdirBtn->setText("+D");
    m_mkdirBtn->setToolTip("New Directory");
    m_mkdirBtn->setFixedSize(36, 24);
    toolLayout->addWidget(m_mkdirBtn);

    m_deleteBtn = new QToolButton();
    m_deleteBtn->setText("Del");
    m_deleteBtn->setToolTip("Delete");
    m_deleteBtn->setFixedSize(36, 24);
    toolLayout->addWidget(m_deleteBtn);

    toolLayout->addStretch();
    mainLayout->addLayout(toolLayout);

    // File tree
    m_tree = new QTreeWidget();
    m_tree->setHeaderLabels({"Name", "Size", "Modified"});
    m_tree->setColumnCount(3);
    m_tree->header()->setStretchLastSection(true);
    m_tree->setRootIsDecorated(false);
    m_tree->setSelectionMode(QAbstractItemView::ExtendedSelection);
    m_tree->setContextMenuPolicy(Qt::CustomContextMenu);
    m_tree->setAlternatingRowColors(true);
    mainLayout->addWidget(m_tree);

    setLayout(mainLayout);

    // Connections
    connect(m_upBtn, &QToolButton::clicked, this, &SftpPanel::onGoUp);
    connect(m_refreshBtn, &QToolButton::clicked, this, &SftpPanel::onRefresh);
    connect(m_pathEdit, &QLineEdit::returnPressed, this, &SftpPanel::onPathEntered);
    connect(m_tree, &QTreeWidget::itemDoubleClicked, this, &SftpPanel::onItemDoubleClicked);
    connect(m_downloadBtn, &QToolButton::clicked, this, &SftpPanel::onDownload);
    connect(m_uploadBtn, &QToolButton::clicked, this, &SftpPanel::onUpload);
    connect(m_mkdirBtn, &QToolButton::clicked, this, &SftpPanel::onMkdir);
    connect(m_deleteBtn, &QToolButton::clicked, this, &SftpPanel::onDelete);
}

void SftpPanel::setSshSession(SshSession *session)
{
    m_sshSession = session;
    if (m_sftpChannel) {
        delete m_sftpChannel;
    }
    m_sftpChannel = new SftpChannel(session, this);

    // Open SFTP if connected
    if (session && session->state() == SshSession::Connected && !session->isSftpOpen()) {
        session->openSftp();
    }

    if (session && session->isSftpOpen()) {
        navigateTo(m_currentPath);
    }
}

void SftpPanel::navigateTo(const QString &path)
{
    m_currentPath = path;
    m_pathEdit->setText(path);
    loadDir(path);
}

void SftpPanel::refresh()
{
    loadDir(m_currentPath);
}

void SftpPanel::loadDir(const QString &path)
{
    m_tree->clear();

    if (!m_sftpChannel || !m_sshSession || !m_sshSession->isSftpOpen()) {
        auto *item = new QTreeWidgetItem(m_tree);
        item->setText(0, "Not connected");
        return;
    }

    auto files = m_sftpChannel->listDir(path);
    addFileItems(files);
    emit pathChanged(path);
}

void SftpPanel::addFileItems(const QList<SftpFileInfo> &files)
{
    // Sort: dirs first, then by name
    QList<SftpFileInfo> sorted = files;
    std::sort(sorted.begin(), sorted.end(), [](const SftpFileInfo &a, const SftpFileInfo &b) {
        if (a.isDir != b.isDir) return a.isDir > b.isDir;
        return a.name.toLower() < b.name.toLower();
    });

    for (const auto &f : sorted) {
        auto *item = new QTreeWidgetItem(m_tree);
        item->setText(0, f.isDir ? "[ " + f.name + " ]" : f.name);
        item->setData(0, Qt::UserRole, f.name);
        item->setData(0, Qt::UserRole + 1, f.isDir);

        if (f.isDir) {
            item->setIcon(0, style()->standardIcon(QStyle::SP_DirIcon));
        } else {
            item->setIcon(0, style()->standardIcon(QStyle::SP_FileIcon));
            // Format size
            QString sizeStr;
            if (f.size < 1024) sizeStr = QString::number(f.size) + " B";
            else if (f.size < 1024 * 1024) sizeStr = QString::number(f.size / 1024) + " KB";
            else if (f.size < 1024 * 1024 * 1024) sizeStr = QString::number(f.size / (1024*1024)) + " MB";
            else sizeStr = QString::number(f.size / (1024*1024*1024)) + " GB";
            item->setText(1, sizeStr);
        }

        if (f.modified.isValid()) {
            item->setText(2, f.modified.toString("yyyy-MM-dd HH:mm"));
        }
    }
}

void SftpPanel::onItemDoubleClicked(QTreeWidgetItem *item, int)
{
    if (!item) return;

    QString name = item->data(0, Qt::UserRole).toString();
    bool isDir = item->data(0, Qt::UserRole + 1).toBool();

    if (isDir) {
        QString newPath = m_currentPath;
        if (!newPath.endsWith('/')) newPath += '/';
        newPath += name;
        navigateTo(newPath);
    } else {
        QString fullPath = m_currentPath;
        if (!fullPath.endsWith('/')) fullPath += '/';
        fullPath += name;
        emit fileDoubleClicked(fullPath);
    }
}

void SftpPanel::onPathEntered()
{
    navigateTo(m_pathEdit->text());
}

void SftpPanel::onGoUp()
{
    int idx = m_currentPath.lastIndexOf('/');
    if (idx > 0) {
        navigateTo(m_currentPath.left(idx));
    } else {
        navigateTo("/");
    }
}

void SftpPanel::onRefresh()
{
    refresh();
}

void SftpPanel::onDownload()
{
    auto *item = m_tree->currentItem();
    if (!item) return;

    QString name = item->data(0, Qt::UserRole).toString();
    bool isDir = item->data(0, Qt::UserRole + 1).toBool();
    if (isDir) return;

    QString remotePath = m_currentPath;
    if (!remotePath.endsWith('/')) remotePath += '/';
    remotePath += name;

    QString localPath = QFileDialog::getSaveFileName(this, "Download File", name);
    if (localPath.isEmpty()) return;

    if (m_sftpChannel && m_sftpChannel->downloadFile(remotePath, localPath)) {
        QMessageBox::information(this, "Download", "Download complete!");
    }
}

void SftpPanel::onUpload()
{
    QString localPath = QFileDialog::getOpenFileName(this, "Upload File");
    if (localPath.isEmpty()) return;

    QFileInfo fi(localPath);
    QString remotePath = m_currentPath;
    if (!remotePath.endsWith('/')) remotePath += '/';
    remotePath += fi.fileName();

    if (m_sftpChannel && m_sftpChannel->uploadFile(localPath, remotePath)) {
        QMessageBox::information(this, "Upload", "Upload complete!");
        refresh();
    }
}

void SftpPanel::onMkdir()
{
    bool ok;
    QString name = QInputDialog::getText(this, "New Directory", "Name:", QLineEdit::Normal, "", &ok);
    if (!ok || name.isEmpty()) return;

    QString path = m_currentPath;
    if (!path.endsWith('/')) path += '/';
    path += name;

    if (m_sftpChannel && m_sftpChannel->mkdir(path)) {
        refresh();
    }
}

void SftpPanel::onDelete()
{
    auto *item = m_tree->currentItem();
    if (!item) return;

    QString name = item->data(0, Qt::UserRole).toString();
    bool isDir = item->data(0, Qt::UserRole + 1).toBool();

    QString path = m_currentPath;
    if (!path.endsWith('/')) path += '/';
    path += name;

    if (QMessageBox::question(this, "Delete", "Delete " + name + "?") == QMessageBox::Yes) {
        if (isDir) {
            if (m_sftpChannel) m_sftpChannel->deleteDir(path);
        } else {
            if (m_sftpChannel) m_sftpChannel->deleteFile(path);
        }
        refresh();
    }
}
