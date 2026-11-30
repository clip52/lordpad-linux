#include "MainWindow.h"
#include "Settings.h"
#include "Theme.h"
#include "I18n.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QStringList>

#include "MainWindow.h"
#include "Settings.h"
#include "Theme.h"
#include "I18n.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QCoreApplication>
#include <QGuiApplication>
#include <QIcon>
#include <QStringList>
#include <QLocalServer>
#include <QLocalSocket>
#include <QDir>
#include <QFileInfo>

namespace {

QString socketServerName() {
    return QStringLiteral("lordpad-single-instance-") + qgetenv("USER");
}

} // namespace

int main(int argc, char* argv[]) {
    QApplication app(argc, argv);
    QCoreApplication::setOrganizationName("clip52");
    QCoreApplication::setOrganizationDomain("github.com/clip52");
    QCoreApplication::setApplicationName("LordPad");
    QCoreApplication::setApplicationVersion("0.9.3");

    QCommandLineParser parser;
    parser.setApplicationDescription("LordPad — editor de código nativo Linux Qt6");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addPositionalArgument("files", "Files to open", "[files...]");
    parser.process(app);

    // Converte caminhos relativos passados via CLI em absolutos antes de enviar
    QStringList absoluteFiles;
    for (const QString& f : parser.positionalArguments()) {
        absoluteFiles.append(QFileInfo(f).absoluteFilePath());
    }

    // Single-instance check: tenta conectar a uma instância já rodando
    const QString serverName = socketServerName();
    {
        QLocalSocket socket;
        socket.connectToServer(serverName);
        if (socket.waitForConnected(500)) {
            // Outra instância está ativa! Envia a lista de arquivos para abrir e foca nela
            QByteArray data;
            for (const QString& f : absoluteFiles) {
                data.append(f.toUtf8());
                data.append('\n');
            }
            socket.write(data);
            socket.flush();
            socket.waitForBytesWritten(1000);
            return 0; // Encerra o processo secundário
        }
    }

    // Se chegou aqui, esta é a instância primária. Limpa qualquer socket anterior órfão.
    QLocalServer::removeServer(serverName);
    auto* localServer = new QLocalServer(&app);
    localServer->listen(serverName);

    // Window icon: prefer the icon theme (when installed via .desktop + hicolor),
    // fall back to the Qt resource so the running binary always has an icon
    // (taskbar / Alt-Tab / window decoration / about dialog).
    {
        QIcon themed = QIcon::fromTheme(QStringLiteral("lordpad"));
        if (themed.isNull()) themed = QIcon(QStringLiteral(":/icons/lordpad.svg"));
        app.setWindowIcon(themed);
    }

    // Link the running app to its .desktop entry so the window manager groups
    // the taskbar icon correctly under the launcher and inherits its metadata.
    QGuiApplication::setDesktopFileName(QStringLiteral("lordpad"));

    // Default UI language: pt-BR (loadDefaultTranslations falls back to pt-BR per project policy).
    I18n::loadDefaultTranslations(&app);

    const auto initialTheme = ThemeManager::resolveTheme(Settings::instance().themeMode());
    ThemeManager::apply(&app, initialTheme);

    // Heap-allocated: MainWindow sets WA_DeleteOnClose, so Qt deletes it when
    // the user closes the window. A stack object here would be freed by
    // `delete` on close and abort with "free(): invalid size".
    auto* w = new MainWindow;

    QObject::connect(localServer, &QLocalServer::newConnection, [localServer, w]() {
        while (localServer->hasPendingConnections()) {
            QLocalSocket* client = localServer->nextPendingConnection();
            QObject::connect(client, &QLocalSocket::readyRead, [client, w]() {
                const QByteArray bytes = client->readAll();
                const QStringList files = QString::fromUtf8(bytes).split('\n', Qt::SkipEmptyParts);
                for (const QString& f : files) {
                    w->openFile(f.trimmed());
                }
                w->show();
                w->raise();
                w->activateWindow();
            });
        }
    });

    w->show();

    for (const QString& f : absoluteFiles) w->openFile(f);

    return app.exec();
}
