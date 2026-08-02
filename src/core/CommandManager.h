#pragma once

#include <QObject>
#include <QStringList>
#include <QJsonObject>
#include <QJsonArray>

// Represents a custom command
struct CustomCommand {
    QString name;
    QString command;
    QString description;
    QString category;
    int sortOrder = 0;
};

// Represents a saved session
struct SessionInfo {
    QString id;
    QString name;
    QString host;
    int port = 22;
    QString username;
    QString password;       // Stored encrypted ideally
    QString keyFile;
    bool useKeyAuth = false;
    QString startupCommands;
    int fontSize = 12;
    QString fontFamily;
};

class CommandManager : public QObject
{
    Q_OBJECT

public:
    static CommandManager* instance();

    // Command history
    void addToHistory(const QString &cmd);
    QStringList getHistory() const;
    void clearHistory();
    int maxHistorySize() const { return m_maxHistory; }
    void setMaxHistorySize(int size);

    // Custom commands
    void addCustomCommand(const CustomCommand &cmd);
    void removeCustomCommand(int index);
    void updateCustomCommand(int index, const CustomCommand &cmd);
    QList<CustomCommand> getCustomCommands() const;
    QStringList getCategories() const;

    // Saved sessions
    void addSession(const SessionInfo &session);
    SessionInfo saveSession(SessionInfo session);
    bool removeSession(const QString &id);
    bool updateSession(const QString &id, SessionInfo session);
    SessionInfo getSessionById(const QString &id) const;
    SessionInfo cloneSession(const QString &id);
    QList<SessionInfo> getSessions() const;
    SessionInfo getSession(const QString &name) const;

    // Persistence
    void save();
    void load();

signals:
    void historyChanged();
    void customCommandsChanged();
    void sessionsChanged();

private:
    explicit CommandManager(QObject *parent = nullptr);
    void saveSettings();
    void loadSettings();
    void saveSessions();
    void loadSessions();
    void saveCustomCommands();
    void loadCustomCommands();
    void saveHistory();
    void loadHistory();

    QStringList m_history;
    QList<CustomCommand> m_customCommands;
    QList<SessionInfo> m_sessions;
    int m_maxHistory = 1000;
    static CommandManager *s_instance;
};
