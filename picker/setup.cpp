#include "setup.h"

#include <QGuiApplication>
#include <QIcon>
#include <QPixmap>
#include <QQmlEngine>
#include <QQuickImageProvider>
#include <QSettings>
#include <QStandardPaths>
#include <QSurfaceFormat>

#include "appinfo.h"

using namespace Qt::StringLiterals;

// image://icon/<name>: an icon of the theme, or the file a desktop entry names.
class IconProvider : public QQuickImageProvider {
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString& id, QSize* size, const QSize& requested) override {
        const QSize want = requested.isValid() ? requested : QSize(64, 64);
        const QString name = QString::fromUtf8(QByteArray::fromHex(id.toLatin1()));
        QPixmap out;
        // Only what is certain to be a theme name or a whole path reaches the disk.
        if (name.startsWith(u'/')) out = QIcon(name).pixmap(want, 1.0);
        else if (!name.contains(u'/') && QIcon::hasThemeIcon(name)) out = QIcon::fromTheme(name).pixmap(want, 1.0);
        if (size) *size = out.size();
        return out;  // null: the window draws its own instead
    }
};

void setupSurface() {
    // Left to itself, EGL may pick a 16-bit RGB565 surface, which tints dark greys green.
    QSurfaceFormat f = QSurfaceFormat::defaultFormat();
    f.setRedBufferSize(8);
    f.setGreenBufferSize(8);
    f.setBlueBufferSize(8);
    QSurfaceFormat::setDefaultFormat(f);
}

void setupApplication() {
    QGuiApplication::setApplicationName(QStringLiteral(APP_NAME));
    QGuiApplication::setApplicationVersion(QStringLiteral(APP_VERSION));
    QGuiApplication::setDesktopFileName(QStringLiteral(PICKER_APP_ID));

    // Not every platform plugin fills these in.
    QStringList paths = QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, u"icons"_s, QStandardPaths::LocateDirectory);
    for (const QString& p : QIcon::themeSearchPaths())
        if (!paths.contains(p)) paths.append(p);
    QIcon::setThemeSearchPaths(paths);
    // Without a desktop platform theme Qt does not know the icon theme; GTK's setting is the shared one here.
    const QSettings gtk(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/gtk-3.0/settings.ini"_s, QSettings::IniFormat);
    if (const QString theme = gtk.value(u"Settings/gtk-icon-theme-name"_s).toString(); !theme.isEmpty()) QIcon::setThemeName(theme);
}

void setupEngine(QQmlEngine& engine) { engine.addImageProvider(u"icon"_s, new IconProvider); }
