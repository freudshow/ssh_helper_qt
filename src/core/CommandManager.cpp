#include "CommandManager.h"
#include <QJsonDocument>
#include <QFile>
#include <QDir>
#include <QStandardPaths>

CommandManager* CommandManager::s_instance = nullptr;

CommandManager::CommandManager(QObject *parent)
    : QObject(parent)
{
    load();
}

CommandManager* CommandManager::instance()
{
    if (!s_instance) {
        s_instance = new CommandManager();
    }
    return s_instance;
}

void CommandManager::addToHistory(const QString &cmd)
{
    if (cmd.trimmed().isEmpty())
        return;

    // Remove duplicate if exists
    m_history.removeAll(cmd);
    // Add to front
    m_history.prepend(cmd);
    // Trim to max size
    while (m_history.size() > m_maxHistory) {
        m_history.removeLast();
    }
    saveHistory();
    emit historyChanged();
}

QStringList CommandManager::getHistory() const
{
    return m_history;
}

void CommandManager::clearHistory()
{
    m_history.clear();
    saveHistory();
    emit historyChanged();
}

void CommandManager::setMaxHistorySize(int size)
{
    if (size < 1) size = 1;
    m_maxHistory = size;
    while (m_history.size() > m_maxHistory) {
        m_history.removeLast();
    }
    saveSettings();
    saveHistory();
    emit historyChanged();
}

void CommandManager::addCustomCommand(const CustomCommand &cmd)
{
    m_customCommands.append(cmd);
    saveCustomCommands();
    emit customCommandsChanged();
}

void CommandManager::removeCustomCommand(int index)
{
    if (index >= 0 && index < m_customCommands.size()) {
        m_customCommands.removeAt(index);
        saveCustomCommands();
        emit customCommandsChanged();
    }
}

void CommandManager::updateCustomCommand(int index, const CustomCommand &cmd)
{
    if (index >= 0 && index < m_customCommands.size()) {
        m_customCommands[index] = cmd;
        saveCustomCommands();
        emit customCommandsChanged();
    }
}

QList<CustomCommand> CommandManager::getCustomCommands() const
{
    return m_customCommands;
}

QStringList CommandManager::getCategories() const
{
    QStringList cats;
    for (const auto &cmd : m_customCommands) {
        if (!cmd.category.isEmpty() && !cats.contains(cmd.category))
            cats.append(cmd.category);
    }
    return cats;
}

void CommandManager::addSession(const SessionInfo &session)
{
    m_sessions.append(session);
    saveSessions();
    emit sessionsChanged();
}

void CommandManager::removeSession(const QString &name)
{
    for (int i = 0; i < m_sessions.size(); ++i) {
        if (m_sessions[i].name == name) {
            m_sessions.removeAt(i);
            break;
        }
    }
    saveSessions();
    emit sessionsChanged();
}

void CommandManager::updateSession(const QString &oldName, const SessionInfo &session)
{
    for (int i = 0; i < m_sessions.size(); ++i) {
        if (m_sessions[i].name == oldName) {
            m_sessions[i] = session;
            break;
        }
    }
    saveSessions();
    emit sessionsChanged();
}

QList<SessionInfo> CommandManager::getSessions() const
{
    return m_sessions;
}

SessionInfo CommandManager::getSession(const QString &name) const
{
    for (const auto &s : m_sessions) {
        if (s.name == name)
            return s;
    }
    return SessionInfo();
}

void CommandManager::save()
{
    saveSettings();
    saveHistory();
    saveCustomCommands();
    saveSessions();
}

void CommandManager::load()
{
    loadSettings();
    loadHistory();
    loadCustomCommands();
    loadSessions();
}

QString getDataPath()
{
    QString path = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QDir dir(path);
    if (!dir.exists()) {
        dir.mkpath(".");
    }
    return path;
}

void CommandManager::saveSettings()
{
    QJsonObject obj;
    obj["maxHistory"] = m_maxHistory;

    QFile file(getDataPath() + "/settings.json");
    if (file.open(QFile::WriteOnly)) {
        file.write(QJsonDocument(obj).toJson());
    }
}

void CommandManager::loadSettings()
{
    QFile file(getDataPath() + "/settings.json");
    if (file.open(QFile::ReadOnly)) {
        QJsonObject obj = QJsonDocument::fromJson(file.readAll()).object();
        m_maxHistory = obj.value("maxHistory").toInt(1000);
    }
}

void CommandManager::saveSessions()
{
    QJsonArray arr;
    for (const auto &s : m_sessions) {
        QJsonObject obj;
        obj["name"] = s.name;
        obj["host"] = s.host;
        obj["port"] = s.port;
        obj["username"] = s.username;
        obj["password"] = s.password;
        obj["keyFile"] = s.keyFile;
        obj["useKeyAuth"] = s.useKeyAuth;
        obj["startupCommands"] = s.startupCommands;
        obj["fontSize"] = s.fontSize;
        obj["fontFamily"] = s.fontFamily;
        arr.append(obj);
    }

    QFile file(getDataPath() + "/sessions.json");
    if (file.open(QFile::WriteOnly)) {
        file.write(QJsonDocument(arr).toJson());
    }
}

void CommandManager::loadSessions()
{
    QFile file(getDataPath() + "/sessions.json");
    if (file.open(QFile::ReadOnly)) {
        QJsonArray arr = QJsonDocument::fromJson(file.readAll()).array();
        m_sessions.clear();
        for (const auto &val : arr) {
            QJsonObject obj = val.toObject();
            SessionInfo s;
            s.name = obj["name"].toString();
            s.host = obj["host"].toString();
            s.port = obj["port"].toInt(22);
            s.username = obj["username"].toString();
            s.password = obj["password"].toString();
            s.keyFile = obj["keyFile"].toString();
            s.useKeyAuth = obj["useKeyAuth"].toBool();
            s.startupCommands = obj["startupCommands"].toString();
            s.fontSize = obj["fontSize"].toInt(12);
            s.fontFamily = obj["fontFamily"].toString("Consolas");
            m_sessions.append(s);
        }
    }
}

void CommandManager::saveCustomCommands()
{
    QJsonArray arr;
    for (const auto &cmd : m_customCommands) {
        QJsonObject obj;
        obj["name"] = cmd.name;
        obj["command"] = cmd.command;
        obj["description"] = cmd.description;
        obj["category"] = cmd.category;
        obj["sortOrder"] = cmd.sortOrder;
        arr.append(obj);
    }

    QFile file(getDataPath() + "/custom_commands.json");
    if (file.open(QFile::WriteOnly)) {
        file.write(QJsonDocument(arr).toJson());
    }
}

void CommandManager::loadCustomCommands()
{
    QFile file(getDataPath() + "/custom_commands.json");
    if (file.open(QFile::ReadOnly)) {
        QJsonArray arr = QJsonDocument::fromJson(file.readAll()).array();
        m_customCommands.clear();
        for (const auto &val : arr) {
            QJsonObject obj = val.toObject();
            CustomCommand cmd;
            cmd.name = obj["name"].toString();
            cmd.command = obj["command"].toString();
            cmd.description = obj["description"].toString();
            cmd.category = obj["category"].toString();
            cmd.sortOrder = obj["sortOrder"].toInt();
            m_customCommands.append(cmd);
        }
    }
}

void CommandManager::saveHistory()
{
    QJsonArray arr;
    for (const auto &h : m_history) {
        arr.append(h);
    }

    QFile file(getDataPath() + "/history.json");
    if (file.open(QFile::WriteOnly)) {
        file.write(QJsonDocument(arr).toJson());
    }
}

void CommandManager::loadHistory()
{
    QFile file(getDataPath() + "/history.json");
    if (file.open(QFile::ReadOnly)) {
        QJsonArray arr = QJsonDocument::fromJson(file.readAll()).array();
        m_history.clear();
        for (const auto &val : arr) {
            m_history.append(val.toString());
        }
        // Trim if needed
        while (m_history.size() > m_maxHistory) {
            m_history.removeLast();
        }
    }
}
