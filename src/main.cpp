// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "ui/AppSetup.h"
#include "ui/ImageProviders.h"
#include "ui/Prefs.h"
#include "ui/Session.h"

#ifdef DRAW1_NATIVE_PRINT
#include <QApplication>
#endif
#include <QFileInfo>
#include <QFileOpenEvent>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#ifdef Q_OS_ANDROID
#include <QQuickWindow>
#include <sys/system_properties.h>
#endif
#include <QScreen>
#include <QTimer>
#include <QUrl>

#include <utility>

namespace {

// macOS hands over a double-clicked picture as an event, not as an argument.
class FileOpenFilter : public QObject
{
public:
    explicit FileOpenFilter(Session *session) : QObject(session), m_session(session) {}

protected:
    bool eventFilter(QObject *watched, QEvent *event) override
    {
        if (event->type() == QEvent::FileOpen) {
            const auto *open = static_cast<QFileOpenEvent *>(event);
            const QUrl url = open->url().isValid() ? open->url() : QUrl::fromLocalFile(open->file());
            m_session->openFileFromOutside(url);
            return true;
        }
        return QObject::eventFilter(watched, event);
    }

private:
    Session *m_session;
};

} // namespace

int main(int argc, char *argv[])
{
#ifdef DRAW1_NATIVE_PRINT
    QApplication app(argc, argv);
#else
    QGuiApplication app(argc, argv);
#endif
    QCoreApplication::setOrganizationName(QStringLiteral("SarkCore Systems"));
    QCoreApplication::setOrganizationDomain(QStringLiteral("sarkcore.nz"));
    QCoreApplication::setApplicationName(QStringLiteral("Draw1"));
    QCoreApplication::setApplicationVersion(QStringLiteral(DRAW1_VERSION));
    QGuiApplication::setWindowIcon(QIcon(QPixmap::fromImage(IconProvider::appIcon(256))));
    QQuickStyle::setStyle(QStringLiteral("Basic"));

    #ifdef Q_OS_ANDROID
    // The emulator GLES path corrupts textures and control geometry.
    char emulator[PROP_VALUE_MAX] = {};
    __system_property_get("ro.kernel.qemu", emulator);
    if (emulator[0] == '1')
        QQuickWindow::setGraphicsApi(QSGRendererInterface::Vulkan);
    #endif
    Prefs prefs;
    Session session;
    const QStringList configuredScratchRoots = prefs.value(QStringLiteral("scratch/roots")).toStringList();
    if (!configuredScratchRoots.isEmpty())
        session.configureScratchRoots(configuredScratchRoots);
    app.installEventFilter(new FileOpenFilter(&session));

    // Draw1.exe [--fresh] [picture.draw1 | image.png]
    QStringList args = QCoreApplication::arguments();
    args.removeFirst();
    QString fileToOpen;
    for (const QString &arg : std::as_const(args)) {
        if (!arg.startsWith(QLatin1String("--")) && QFileInfo(arg).isFile()) {
            fileToOpen = QFileInfo(arg).absoluteFilePath();
            break;
        }
    }
    bool restored = false;
    if (args.contains(QStringLiteral("--fresh")))
        session.setAutosaveEnabled(false); // start empty and leave the saved session alone
    else if (prefs.restoreSession())
        restored = session.restoreAutosave();

#ifndef Q_OS_ANDROID
    // A new picture is made at least as large as the screen in real pixels. A picture
    // smaller than the screen would be stretched to fill the window and look soft or blocky.
    if (!restored) {
        if (const QScreen *screen = QGuiApplication::primaryScreen()) {
            const QSize pixels = screen->size() * screen->devicePixelRatio();
            const QSize start = Session::startCanvasFor(pixels);
            if (start != session.document()->size())
                session.newDocument(start.width(), start.height(), Qt::white);
        }
    }
#endif
    // Brush sizes are measured in picture pixels: a larger picture starts with larger brushes.
    session.scaleDefaultBrushes(session.document()->size().width() / 1920.0);

    QQmlApplicationEngine engine;
    if (!setupDraw1(engine, &session, &prefs))
        return 1;

    // A picture given on the command line (double-click in Explorer, "Open with").
    // Done once the window exists so any message about it can be shown.
    if (!fileToOpen.isEmpty()) {
        QTimer::singleShot(0, &session, [&session, fileToOpen] {
            session.openFileFromOutside(QUrl::fromLocalFile(fileToOpen));
        });
    }

    // Keep the work safe: write it out whenever the app is backgrounded or closed.
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &session, [&session](Qt::ApplicationState s) {
        if (s == Qt::ApplicationSuspended || s == Qt::ApplicationHidden)
            session.saveAutosave();
    });
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &session, [&session] { session.saveAutosave(); });

    return app.exec();
}
