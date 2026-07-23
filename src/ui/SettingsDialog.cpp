#include "SettingsDialog.h"
#include "core/CommandManager.h"
#include <QVBoxLayout>
#include <QFormLayout>
#include <QDialogButtonBox>
#include <QGroupBox>
#include <QSettings>
#include <QFontDatabase>

SettingsDialog::SettingsDialog(QWidget *parent)
    : QDialog(parent)
{
    setWindowTitle("Settings");
    setMinimumWidth(400);
    setupUi();
    loadSettings();
}

void SettingsDialog::setupUi()
{
    auto *mainLayout = new QVBoxLayout(this);

    // Terminal group
    auto *termGroup = new QGroupBox("Terminal");
    auto *termLayout = new QFormLayout(termGroup);

    m_fontCombo = new QFontComboBox();
    m_fontCombo->setFontFilters(QFontComboBox::MonospacedFonts);
    termLayout->addRow("Font:", m_fontCombo);

    m_fontSizeSpin = new QSpinBox();
    m_fontSizeSpin->setRange(6, 72);
    m_fontSizeSpin->setValue(12);
    termLayout->addRow("Font Size:", m_fontSizeSpin);

    m_scrollbackSpin = new QSpinBox();
    m_scrollbackSpin->setRange(100, 100000);
    m_scrollbackSpin->setSingleStep(100);
    m_scrollbackSpin->setValue(10000);
    termLayout->addRow("Scrollback Lines:", m_scrollbackSpin);

    m_shellCombo = new QComboBox();
    m_shellCombo->addItems({"bash", "zsh", "fish", "sh", "csh", "tcsh"});
    m_shellCombo->setEditable(true);
    termLayout->addRow("Default Shell:", m_shellCombo);

    termGroup->setLayout(termLayout);
    mainLayout->addWidget(termGroup);

    // History group
    auto *histGroup = new QGroupBox("Command History");
    auto *histLayout = new QFormLayout(histGroup);

    m_maxHistorySpin = new QSpinBox();
    m_maxHistorySpin->setRange(10, 100000);
    m_maxHistorySpin->setSingleStep(100);
    m_maxHistorySpin->setValue(1000);
    m_maxHistorySpin->setToolTip("Maximum number of commands to remember");
    histLayout->addRow("Max History Size:", m_maxHistorySpin);

    histGroup->setLayout(histLayout);
    mainLayout->addWidget(histGroup);

    // Behavior group
    auto *behavGroup = new QGroupBox("Behavior");
    auto *behavLayout = new QFormLayout(behavGroup);

    m_confirmCloseCheck = new QCheckBox("Confirm before closing sessions");
    behavLayout->addRow(m_confirmCloseCheck);

    behavGroup->setLayout(behavLayout);
    mainLayout->addWidget(behavGroup);

    mainLayout->addStretch();

    // Buttons
    auto *buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, [this]() {
        saveSettings();
        accept();
    });
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    mainLayout->addWidget(buttons);

    setLayout(mainLayout);
}

void SettingsDialog::loadSettings()
{
    QSettings settings;
    m_maxHistorySpin->setValue(CommandManager::instance()->maxHistorySize());
    const QString defaultFixedFont = QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
    m_fontCombo->setCurrentFont(QFont(settings.value("terminal/font", defaultFixedFont).toString()));
    m_fontSizeSpin->setValue(settings.value("terminal/fontSize", 12).toInt());
    m_scrollbackSpin->setValue(settings.value("terminal/scrollback", 10000).toInt());
    m_shellCombo->setCurrentText(settings.value("terminal/shell", "bash").toString());
    m_confirmCloseCheck->setChecked(settings.value("behavior/confirmClose", true).toBool());
}

void SettingsDialog::saveSettings()
{
    CommandManager::instance()->setMaxHistorySize(m_maxHistorySpin->value());

    QSettings settings;
    settings.setValue("terminal/font", m_fontCombo->currentFont().family());
    settings.setValue("terminal/fontSize", m_fontSizeSpin->value());
    settings.setValue("terminal/scrollback", m_scrollbackSpin->value());
    settings.setValue("terminal/shell", m_shellCombo->currentText());
    settings.setValue("behavior/confirmClose", m_confirmCloseCheck->isChecked());
}

int SettingsDialog::maxHistorySize() const { return m_maxHistorySpin->value(); }
void SettingsDialog::setMaxHistorySize(int size) { m_maxHistorySpin->setValue(size); }
QString SettingsDialog::fontFamily() const { return m_fontCombo->currentFont().family(); }
void SettingsDialog::setFontFamily(const QString &family) { m_fontCombo->setCurrentFont(QFont(family)); }
int SettingsDialog::fontSize() const { return m_fontSizeSpin->value(); }
void SettingsDialog::setFontSize(int size) { m_fontSizeSpin->setValue(size); }
bool SettingsDialog::confirmOnClose() const { return m_confirmCloseCheck->isChecked(); }
void SettingsDialog::setConfirmOnClose(bool confirm) { m_confirmCloseCheck->setChecked(confirm); }
int SettingsDialog::scrollbackLines() const { return m_scrollbackSpin->value(); }
void SettingsDialog::setScrollbackLines(int lines) { m_scrollbackSpin->setValue(lines); }
QString SettingsDialog::defaultShell() const { return m_shellCombo->currentText(); }
void SettingsDialog::setDefaultShell(const QString &shell) { m_shellCombo->setCurrentText(shell); }
