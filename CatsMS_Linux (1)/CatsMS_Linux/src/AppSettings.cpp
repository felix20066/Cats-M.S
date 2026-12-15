#include "AppSettings.h"

#include <QSettings>
#include <QKeySequence>
#include <QColor>
#include <QFileInfo>

AppSettings::AppSettings(QObject *parent) : QObject(parent)
{
    QSettings settings;
    m_theme = settings.value(QStringLiteral("appearance/theme"), QStringLiteral("Cats Velvet")).toString();
    if (!themes().contains(m_theme)) m_theme = QStringLiteral("Cats Velvet");
    m_backgroundImage = QUrl(settings.value(QStringLiteral("appearance/backgroundImage")).toString());
    m_customAccentColor = settings.value(QStringLiteral("appearance/customAccentColor")).toString();
    m_customSecondaryColor = settings.value(QStringLiteral("appearance/customSecondaryColor")).toString();
    m_panelOpacity = settings.value(QStringLiteral("appearance/panelOpacity"), 0.90).toDouble();
    m_panelOpacity = qBound(0.35, m_panelOpacity, 1.0);
    if (!m_customAccentColor.isEmpty() && !QColor(m_customAccentColor).isValid())
        m_customAccentColor.clear();
    if (!m_customSecondaryColor.isEmpty() && !QColor(m_customSecondaryColor).isValid())
        m_customSecondaryColor.clear();
}

QStringList AppSettings::themes() const
{
    return {
        QStringLiteral("Cats Velvet"),
        QStringLiteral("Midnight"),
        QStringLiteral("Graphite")
    };
}

void AppSettings::setTheme(const QString &theme)
{
    if (!themes().contains(theme) || m_theme == theme) return;
    m_theme = theme;
    QSettings settings;
    settings.setValue(QStringLiteral("appearance/theme"), m_theme);
    settings.sync();
    emit themeChanged();
}

QString AppSettings::shortcut(const QString &action) const
{
    const QSettings settings;
    const QString key = QStringLiteral("shortcuts/") + action;
    if (settings.contains(key)) return settings.value(key).toString();

    static const QHash<QString, QString> defaults{
        {QStringLiteral("playPause"), QStringLiteral("Ctrl+Space")},
        {QStringLiteral("previous"), QStringLiteral("F7")},
        {QStringLiteral("next"), QStringLiteral("F8")},
        {QStringLiteral("seekBack"), QStringLiteral("Alt+Left")},
        {QStringLiteral("seekForward"), QStringLiteral("Alt+Right")},
        {QStringLiteral("openFiles"), QStringLiteral("Ctrl+O")},
        {QStringLiteral("openFolder"), QStringLiteral("Ctrl+Shift+O")},
        {QStringLiteral("focusSearch"), QStringLiteral("Ctrl+F")},
        {QStringLiteral("shuffle"), QStringLiteral("Ctrl+Shift+S")},
        {QStringLiteral("repeat"), QStringLiteral("Ctrl+Shift+R")},
        {QStringLiteral("enqueueSelected"), QStringLiteral("Ctrl+Enter")},
        {QStringLiteral("enqueueNext"), QStringLiteral("Ctrl+Shift+Q")},
        {QStringLiteral("playSelected"), QStringLiteral("Ctrl+Shift+Enter")},
        {QStringLiteral("addToPlaylist"), QStringLiteral("Ctrl+L")}
    };
    return defaults.value(action, QString());
}

void AppSettings::setShortcut(const QString &action, const QString &sequence)
{
    static const QStringList knownActions{
        QStringLiteral("playPause"), QStringLiteral("previous"), QStringLiteral("next"),
        QStringLiteral("seekBack"), QStringLiteral("seekForward"), QStringLiteral("openFiles"),
        QStringLiteral("openFolder"), QStringLiteral("focusSearch"), QStringLiteral("shuffle"),
        QStringLiteral("repeat"), QStringLiteral("enqueueSelected"),
        QStringLiteral("enqueueNext"), QStringLiteral("playSelected"),
        QStringLiteral("addToPlaylist")
    };
    if (!knownActions.contains(action)) return;

    const QString normalized = sequence.trimmed();
    if (!normalized.isEmpty() && QKeySequence::fromString(normalized, QKeySequence::PortableText).isEmpty()) {
        emit shortcutsChanged(); // refresh the editor to its last valid value
        return;
    }

    const QString key = QStringLiteral("shortcuts/") + action;
    QSettings settings;
    settings.setValue(key, normalized);
    settings.sync();
    ++m_shortcutRevision;
    emit shortcutsChanged();
}

QString AppSettings::mouseAction(const QString &action) const
{
    const QSettings settings;
    const QString key = QStringLiteral("mouse/") + action;
    if (settings.contains(key)) return settings.value(key).toString();
    if (action == QStringLiteral("doubleClick")) return QStringLiteral("play");
    if (action == QStringLiteral("middleClick")) return QStringLiteral("queue");
    return QString();
}

void AppSettings::setMouseAction(const QString &action, const QString &value)
{
    const QString key = QStringLiteral("mouse/") + action;
    QSettings settings;
    settings.setValue(key, value);
    settings.sync();
    emit mouseActionsChanged();
}

void AppSettings::setBackgroundImage(const QUrl &imageUrl)
{
    if (!imageUrl.isEmpty() && (!imageUrl.isLocalFile() || !QFileInfo::exists(imageUrl.toLocalFile())))
        return;
    if (m_backgroundImage == imageUrl) return;
    m_backgroundImage = imageUrl;
    QSettings settings;
    settings.setValue(QStringLiteral("appearance/backgroundImage"), m_backgroundImage.toString());
    settings.sync();
    emit appearanceChanged();
}

void AppSettings::setCustomAccentColor(const QString &color)
{
    const QColor parsed(color);
    if (!parsed.isValid()) return;
    const QString normalized = parsed.name(QColor::HexRgb);
    if (m_customAccentColor == normalized) return;
    m_customAccentColor = normalized;
    QSettings settings;
    settings.setValue(QStringLiteral("appearance/customAccentColor"), m_customAccentColor);
    settings.sync();
    emit appearanceChanged();
}

void AppSettings::setCustomSecondaryColor(const QString &color)
{
    const QColor parsed(color);
    if (!parsed.isValid()) return;
    const QString normalized = parsed.name(QColor::HexRgb);
    if (m_customSecondaryColor == normalized) return;
    m_customSecondaryColor = normalized;
    QSettings settings;
    settings.setValue(QStringLiteral("appearance/customSecondaryColor"), m_customSecondaryColor);
    settings.sync();
    emit appearanceChanged();
}

void AppSettings::setPanelOpacity(double value)
{
    const double bounded = qBound(0.35, value, 1.0);
    if (qFuzzyCompare(m_panelOpacity, bounded)) return;
    m_panelOpacity = bounded;
    QSettings settings;
    settings.setValue(QStringLiteral("appearance/panelOpacity"), m_panelOpacity);
    settings.sync();
    emit appearanceChanged();
}

void AppSettings::resetCustomAppearance()
{
    m_backgroundImage = QUrl();
    m_customAccentColor.clear();
    m_customSecondaryColor.clear();
    m_panelOpacity = 0.90;
    QSettings settings;
    settings.remove(QStringLiteral("appearance/backgroundImage"));
    settings.remove(QStringLiteral("appearance/customAccentColor"));
    settings.remove(QStringLiteral("appearance/customSecondaryColor"));
    settings.remove(QStringLiteral("appearance/panelOpacity"));
    settings.sync();
    emit appearanceChanged();
}
