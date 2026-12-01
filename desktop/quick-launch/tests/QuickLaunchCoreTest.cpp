#include "LauncherStore.h"
#include "QuickLaunchModel.h"

#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTextStream>
#include <QtTest>

using namespace zethropol::quicklaunch;

namespace {

void writeDesktopFile(const QString &path, const QString &content)
{
    QFile f(path);
    QVERIFY(f.open(QIODevice::WriteOnly | QIODevice::Text));
    QTextStream out(&f);
    out << content;
}

} // namespace

class QuickLaunchCoreTest : public QObject {
    Q_OBJECT

private slots:
    void parseExecStripsFieldCodesSafely()
    {
        const ParsedCommand cmd = parseExecCommand(QStringLiteral("firefox --new-window %U %i"));
        QVERIFY(cmd.valid);
        QCOMPARE(cmd.program, QStringLiteral("firefox"));
        QCOMPARE(cmd.arguments, QStringList({QStringLiteral("--new-window")}));

        const ParsedCommand empty = parseExecCommand(QStringLiteral("   "));
        QVERIFY(!empty.valid);
    }

    void scansDesktopFilesPersistsFavoritesPinsAndLaunches()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString appsDir = tempDir.filePath(QStringLiteral("applications"));
        QVERIFY(QDir().mkpath(appsDir));
        const QString jsonPath = tempDir.filePath(QStringLiteral("nested/favorites.json"));

        writeDesktopFile(appsDir + QStringLiteral("/istanbul-editor.desktop"),
                         QStringLiteral("[Desktop Entry]\n"
                                        "Type=Application\n"
                                        "Name=Istanbul Editor\n"
                                        "Name[tr]=İstanbul Metin Düzenleyici\n"
                                        "Comment[tr]=Hızlı kod ve metin düzenleyici\n"
                                        "Exec=kate %U\n"
                                        "Icon=kate\n"
                                        "Categories=Utility;TextEditor;\n"));

        writeDesktopFile(appsDir + QStringLiteral("/terminal.desktop"),
                         QStringLiteral("[Desktop Entry]\n"
                                        "Type=Application\n"
                                        "Name=Konsole\n"
                                        "Comment[tr]=Uçbirim öykünücüsü\n"
                                        "Exec=konsole --workdir /tmp %f\n"
                                        "Icon=utilities-terminal\n"
                                        "Categories=System;TerminalEmulator;\n"));

        writeDesktopFile(appsDir + QStringLiteral("/hidden-helper.desktop"),
                         QStringLiteral("[Desktop Entry]\n"
                                        "Type=Application\n"
                                        "Name=Hidden Helper\n"
                                        "Exec=true\n"
                                        "NoDisplay=true\n"));

        QString customId;
        {
            QuickLaunchModel model(jsonPath, {appsDir}, true);
            QCOMPARE(model.installedCount(), 2);
            QCOMPARE(model.favoritesCount(), 0);

            // Switch to all apps and test Turkish case-insensitive search
            model.setViewMode(QStringLiteral("all"));
            QCOMPARE(model.filteredCount(), 2);
            model.setSearchQuery(QStringLiteral("istanbul"));
            QCOMPARE(model.filteredCount(), 1);
            QCOMPARE(model.data(model.index(0), QuickLaunchModel::IdRole).toString(),
                     QStringLiteral("istanbul-editor.desktop"));
            model.setSearchQuery(QString());

            // Add installed apps to favorites
            QVERIFY(model.addFavoriteFromApp(QStringLiteral("istanbul-editor.desktop")));
            QVERIFY(model.addFavoriteFromApp(QStringLiteral("terminal.desktop")));
            QCOMPARE(model.favoritesCount(), 2);

            // Add custom launcher (pinned) -> must appear first
            customId = model.addCustomLauncher(QStringLiteral("Sistem Güncelle"),
                                               QStringLiteral("konsole -e pacman -Syu"),
                                               QStringLiteral("Paket güncelleme komutu"),
                                               QStringLiteral("system-software-update"),
                                               true);
            QVERIFY(!customId.isEmpty());
            QCOMPARE(model.favoritesCount(), 3);

            model.setViewMode(QStringLiteral("favorites"));
            QCOMPARE(model.data(model.index(0), QuickLaunchModel::IdRole).toString(), customId);
            QCOMPARE(model.data(model.index(0), QuickLaunchModel::PinnedRole).toBool(), true);

            // Reorder unpinned items: move terminal.desktop up before istanbul-editor.desktop
            QVERIFY(model.moveFavoriteUp(QStringLiteral("terminal.desktop")));
            QCOMPARE(model.data(model.index(1), QuickLaunchModel::IdRole).toString(),
                     QStringLiteral("terminal.desktop"));

            // Dry-run launch verifies parsed command and emitted signal
            QSignalSpy launchSpy(&model, &QuickLaunchModel::launched);
            QVERIFY(model.launchItem(QStringLiteral("terminal.desktop")));
            QCOMPARE(launchSpy.count(), 1);
            QCOMPARE(model.lastLaunchedName(), QStringLiteral("Konsole"));
            QCOMPARE(model.lastLaunchedCommand(), QStringLiteral("konsole --workdir /tmp"));
        }

        // Verify valid JSON file on disk
        QFile f(jsonPath);
        QVERIFY(f.exists());
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
        QVERIFY(doc.isObject());
        QCOMPARE(doc.object().value(QStringLiteral("version")).toInt(), 1);

        // Reload in fresh model instance
        QuickLaunchModel reloaded(jsonPath, {appsDir}, true);
        QCOMPARE(reloaded.favoritesCount(), 3);
        QCOMPARE(reloaded.data(reloaded.index(0), QuickLaunchModel::IdRole).toString(), customId);
        QCOMPARE(reloaded.data(reloaded.index(1), QuickLaunchModel::IdRole).toString(),
                 QStringLiteral("terminal.desktop"));

        // Remove favorite
        QVERIFY(reloaded.removeFavorite(customId));
        QCOMPARE(reloaded.favoritesCount(), 2);
    }

    void handlesCorruptFavoritesJsonGracefully()
    {
        QTemporaryDir tempDir;
        QVERIFY(tempDir.isValid());
        const QString jsonPath = tempDir.filePath(QStringLiteral("corrupt.json"));

        QFile f(jsonPath);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write("{invalid");
        f.close();

        QuickLaunchModel model(jsonPath, {}, true);
        QCOMPARE(model.favoritesCount(), 0);
        QVERIFY(!model.lastError().isEmpty());
    }
};

QTEST_GUILESS_MAIN(QuickLaunchCoreTest)
#include "QuickLaunchCoreTest.moc"
