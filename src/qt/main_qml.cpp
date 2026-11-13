#include "PeerController.h"

#include <QColor>
#include <QGuiApplication>
#include <QPalette>
#include <QStyleHints>
#include <QVariantMap>

#if defined(Q_OS_ANDROID)
#include <QJniObject>
#include <QtCore/qnativeinterface.h>
#endif
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QUrl>


namespace {
    QVariantMap platformThemeColors(const QPalette &palette) {
        QVariantMap colors;
        auto set = [&colors](const char *key, const QColor &color) {
            if (color.isValid())
                colors.insert(QString::fromLatin1(key), QVariant::fromValue(color));
        };

        // Usable fallback for Android 11 and older (and UI previews).
        set("accent", palette.color(QPalette::Highlight));
        set("surface", palette.color(QPalette::Window));
        set("surfaceContainer", palette.color(QPalette::Base));
        set("onSurface", palette.color(QPalette::WindowText));
        set("onSurfaceVariant", palette.color(QPalette::Text));
        set("selected", palette.color(QPalette::AlternateBase));
        set("selectedForeground", palette.color(QPalette::Text));

        // Android 12+ wallpaper-derived Material You colors (Monet). Qt's
        // Material.System by itself selects light/dark, not the wallpaper palette.
        if (QNativeInterface::QAndroidApplication::sdkVersion() >= 31) {
            const QJniObject context = QNativeInterface::QAndroidApplication::context();
            const QJniObject resources = context.callObjectMethod(
                "getResources", "()Landroid/content/res/Resources;");
            if (resources.isValid()) {
                const QJniObject type = QJniObject::fromString("color");
                const QJniObject package = QJniObject::fromString("android");
                auto systemColor = [&](const char *name) -> QColor {
                    const QJniObject entry = QJniObject::fromString(QString::fromLatin1(name));
                    const jint id = resources.callMethod<jint>(
                        "getIdentifier", "(Ljava/lang/String;Ljava/lang/String;Ljava/lang/String;)I",
                                                               entry.object<jstring>(), type.object<jstring>(), package.object<jstring>());
                    if (!id)
                        return {};
                    const jint argb = resources.callMethod<jint>("getColor", "(I)I", id);
                    return QColor::fromRgba(static_cast<QRgb>(argb));
                };
                const Qt::ColorScheme scheme = QGuiApplication::styleHints()->colorScheme();
                const bool dark = scheme == Qt::ColorScheme::Dark ||
                (scheme == Qt::ColorScheme::Unknown &&
                palette.color(QPalette::Window).lightness() < 128);
                set("accent", systemColor(dark ? "system_accent1_200" : "system_accent1_600"));
                set("surface", systemColor(dark ? "system_neutral1_900" : "system_neutral1_10"));
                set("surfaceContainer", systemColor(dark ? "system_neutral1_800" : "system_neutral1_50"));
                set("onSurface", systemColor(dark ? "system_neutral1_50" : "system_neutral1_900"));
                set("onSurfaceVariant", systemColor(dark ? "system_neutral2_200" : "system_neutral2_700"));
                set("selected", systemColor(dark ? "system_accent1_700" : "system_accent1_100"));
                set("selectedForeground", systemColor(dark ? "system_accent1_100" : "system_accent1_900"));
            }
        }
        return colors;
    }
} // namespace

int main(int argc, char* argv[]) {

    QGuiApplication app(argc, argv);
    QQuickStyle::setStyle("Material");

    PeerController peerController;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("peerController", &peerController);
    engine.rootContext()->setContextProperty("themeColors", platformThemeColors(app.palette()));


    engine.load(QUrl(QStringLiteral(
        "qrc:/qt/qml/net/cardinalsystem/p2pfiletransfer/Main.qml")));
    if (engine.rootObjects().isEmpty())
        return 1;

    return app.exec();


}
