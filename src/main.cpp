#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QIcon>

#include "AppSettings.h"
#include "PlayerController.h"
#include "PlaylistModel.h"
#include "TrackModel.h"

int main(int argc, char *argv[])
{
    QGuiApplication app(argc, argv);
    QGuiApplication::setApplicationName(QStringLiteral("Cats M.S"));
    QGuiApplication::setApplicationVersion(QStringLiteral("3.0.0"));
    QGuiApplication::setOrganizationName(QStringLiteral("Cats"));
    app.setWindowIcon(QIcon(QStringLiteral(":/cats/resources/logo.png")));

    AppSettings appSettings;
    TrackModel library;
    PlaylistModel playlists(&library);
    PlayerController player(&library);

    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty(QStringLiteral("appSettings"), &appSettings);
    engine.rootContext()->setContextProperty(QStringLiteral("trackLibrary"), &library);
    engine.rootContext()->setContextProperty(QStringLiteral("playlists"), &playlists);
    engine.rootContext()->setContextProperty(QStringLiteral("player"), &player);

    engine.loadFromModule(QStringLiteral("CatsMS"), QStringLiteral("Main"));
    if (engine.rootObjects().isEmpty()) return -1;
    return app.exec();
}
