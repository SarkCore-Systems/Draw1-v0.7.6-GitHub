// Draw1 - Copyright (c) 2025-2026 SarkCore Systems and Karl J. Fox.
// SPDX-License-Identifier: LicenseRef-Draw1-Free-Community-No-Resale
//
 
#include "AppSetup.h"

#include "CanvasItem.h"
#include "PaperCanvas.h"
#include "ColorWheelItem.h"
#include "ColourWorkspace.h"
#include "Gallery.h"
#include "GuideOverlay.h"
#include "ImageProviders.h"
#include "LayerModel.h"
#include "PointerTracker.h"
#include "ReferenceImageItem.h"
#include "ScreenPicker.h"
#include "Prefs.h"
#include "Session.h"

#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QTimer>
#include <QUrl>

bool setupDraw1(QQmlApplicationEngine &engine, Session *session, Prefs *prefs)
{
    qmlRegisterType<PaperCanvas>("Draw1", 1, 0, "PaperCanvas");
    qmlRegisterType<CanvasItem>("Draw1", 1, 0, "CanvasView");
    qmlRegisterType<ColorWheelItem>("Draw1", 1, 0, "ColorWheel");
    qmlRegisterType<ReferenceImageItem>("Draw1", 1, 0, "ReferenceImage");
    qmlRegisterType<GuideOverlay>("Draw1", 1, 0, "GuideOverlay");
    qmlRegisterType<GuideOverlayPainted>("Draw1", 1, 0, "GuideOverlayPainted");
    qmlRegisterUncreatableType<GalleryModel>("Draw1", 1, 0, "GalleryModel", QStringLiteral("Provided by the application"));
    qmlRegisterUncreatableType<Session>("Draw1", 1, 0, "Session", QStringLiteral("Provided by the application"));
    qmlRegisterUncreatableType<LayerModel>("Draw1", 1, 0, "LayerModel", QStringLiteral("Provided by the application"));

    engine.addImageProvider(QStringLiteral("icons"), new IconProvider);
    engine.addImageProvider(QStringLiteral("shadow"), new ShadowProvider);
    engine.addImageProvider(QStringLiteral("brushprev"), new BrushPreviewProvider(session));
    engine.addImageProvider(QStringLiteral("layerthumb"), new LayerThumbProvider(session));
    engine.addImageProvider(QStringLiteral("gallery"), new GalleryThumbProvider);
    auto *gallery = new GalleryModel(session);
    QDir().mkpath(session->galleryFolder());
    gallery->setFolder(session->galleryFolder());
    engine.rootContext()->setContextProperty(QStringLiteral("gallery"), gallery);
    engine.rootContext()->setContextProperty(QStringLiteral("pointer"), new PointerTracker(session));
    auto *picker = new ScreenPicker(session);
    engine.addImageProvider(QStringLiteral("screengrab"), new ScreenGrabProvider(picker));
    engine.rootContext()->setContextProperty(QStringLiteral("screenPicker"), picker);
    engine.rootContext()->setContextProperty(QStringLiteral("colourWorkspace"), new ColourWorkspace(prefs, &engine));
    engine.rootContext()->setContextProperty(QStringLiteral("app"), session);
    engine.rootContext()->setContextProperty(QStringLiteral("prefs"), prefs);

    // Brushes: the user's presets first, then their adjustments to any brush, then the
    // panel's brushes and everything else they had set up last time.
    session->loadPresetsJson(prefs->value(QStringLiteral("brushes/presets"), QString()).toString());
    session->loadBrushSettingsJson(prefs->value(QStringLiteral("brushes/custom"), QString()).toString());
    session->restoreState(prefs);
    // ... and saved again shortly after any change, so a crash loses nothing
    auto *saveBrushes = new QTimer(session);
    saveBrushes->setSingleShot(true);
    saveBrushes->setInterval(400);
    for (auto signal : { &Session::brushChanged, &Session::libraryChanged, &Session::kitChanged })
        QObject::connect(session, signal, saveBrushes, qOverload<>(&QTimer::start));
    QObject::connect(saveBrushes, &QTimer::timeout, prefs, [session, prefs] {
        prefs->setValue(QStringLiteral("brushes/presets"), session->presetsJson());
        prefs->setValue(QStringLiteral("brushes/custom"), session->brushSettingsJson());
        prefs->setValue(QStringLiteral("state/kit"), session->kitText());
    });
    // Everything is written out before the program closes (and when a phone sends it away).
    auto saveAll = [session, prefs] {
        session->saveState(prefs);
        prefs->setValue(QStringLiteral("brushes/presets"), session->presetsJson());
        prefs->setValue(QStringLiteral("brushes/custom"), session->brushSettingsJson());
        prefs->sync();
    };
    QObject::connect(qApp, &QCoreApplication::aboutToQuit, prefs, saveAll);
    if (auto *gui = qobject_cast<QGuiApplication *>(QCoreApplication::instance())) {
        QObject::connect(gui, &QGuiApplication::applicationStateChanged, prefs, [saveAll](Qt::ApplicationState s) {
            if (s == Qt::ApplicationSuspended || s == Qt::ApplicationHidden)
                saveAll();
        });
    }

    engine.load(QUrl(QStringLiteral("qrc:/qml/Main.qml")));
    return !engine.rootObjects().isEmpty();
}
