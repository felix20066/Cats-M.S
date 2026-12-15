#pragma once

#include <QObject>
#include <QHash>
#include <QStringList>
#include <QUrl>

class AppSettings final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY themeChanged)
    Q_PROPERTY(QStringList themes READ themes CONSTANT)
    Q_PROPERTY(int shortcutRevision READ shortcutRevision NOTIFY shortcutsChanged)
    Q_PROPERTY(QUrl backgroundImage READ backgroundImage NOTIFY appearanceChanged)
    Q_PROPERTY(QString customAccentColor READ customAccentColor NOTIFY appearanceChanged)
    Q_PROPERTY(QString customSecondaryColor READ customSecondaryColor NOTIFY appearanceChanged)
    Q_PROPERTY(double panelOpacity READ panelOpacity NOTIFY appearanceChanged)

public:
    explicit AppSettings(QObject *parent = nullptr);
    QString theme() const { return m_theme; }
    QStringList themes() const;
    int shortcutRevision() const { return m_shortcutRevision; }
    QUrl backgroundImage() const { return m_backgroundImage; }
    QString customAccentColor() const { return m_customAccentColor; }
    QString customSecondaryColor() const { return m_customSecondaryColor; }
    double panelOpacity() const { return m_panelOpacity; }

    Q_INVOKABLE void setTheme(const QString &theme);
    Q_INVOKABLE QString shortcut(const QString &action) const;
    Q_INVOKABLE void setShortcut(const QString &action, const QString &sequence);
    Q_INVOKABLE QString mouseAction(const QString &action) const;
    Q_INVOKABLE void setMouseAction(const QString &action, const QString &value);
    Q_INVOKABLE void setBackgroundImage(const QUrl &imageUrl);
    Q_INVOKABLE void setCustomAccentColor(const QString &color);
    Q_INVOKABLE void setCustomSecondaryColor(const QString &color);
    Q_INVOKABLE void setPanelOpacity(double value);
    Q_INVOKABLE void resetCustomAppearance();

signals:
    void themeChanged();
    void shortcutsChanged();
    void mouseActionsChanged();
    void appearanceChanged();

private:
    QString m_theme{QStringLiteral("Cats Velvet")};
    int m_shortcutRevision{0};
    QUrl m_backgroundImage;
    QString m_customAccentColor;
    QString m_customSecondaryColor;
    double m_panelOpacity{0.90};
};
