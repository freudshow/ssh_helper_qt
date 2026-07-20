#pragma once

#include <QDialog>
#include <QSpinBox>
#include <QLineEdit>
#include <QFontComboBox>
#include <QCheckBox>
#include <QComboBox>

class SettingsDialog : public QDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);

    int maxHistorySize() const;
    void setMaxHistorySize(int size);

    QString fontFamily() const;
    void setFontFamily(const QString &family);

    int fontSize() const;
    void setFontSize(int size);

    bool confirmOnClose() const;
    void setConfirmOnClose(bool confirm);

    int scrollbackLines() const;
    void setScrollbackLines(int lines);

    QString defaultShell() const;
    void setDefaultShell(const QString &shell);

private:
    void setupUi();
    void loadSettings();
    void saveSettings();

    QSpinBox *m_maxHistorySpin;
    QFontComboBox *m_fontCombo;
    QSpinBox *m_fontSizeSpin;
    QCheckBox *m_confirmCloseCheck;
    QSpinBox *m_scrollbackSpin;
    QComboBox *m_shellCombo;
};
