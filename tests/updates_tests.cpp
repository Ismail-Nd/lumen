#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

#include "settings.h"
#include "updates.h"

class UpdatesTests : public QObject {
    Q_OBJECT
private slots:
    void comparesVersions() {
        QVERIFY(Updates::isNewer("0.1.0", "v0.2.0"));
        QVERIFY(Updates::isNewer("0.1.0", "0.1.1"));
        QVERIFY(Updates::isNewer("0.9.0", "v0.10.0"));
        QVERIFY(!Updates::isNewer("0.2.0", "v0.2.0"));
        QVERIFY(!Updates::isNewer("0.2.0", "v0.1.9"));
        QVERIFY(!Updates::isNewer("0.2.0", "nightly"));
    }

    void readsARelease() {
        QTemporaryDir dir;
        Settings settings(dir.path());
        Updates updates("0.1.0", &settings);
        QVERIFY(updates.takeReply("{\"tag_name\":\"v0.2.0\",\"html_url\":\"https://example.com/r\",\"draft\":false,\"prerelease\":false}"));
        QVERIFY(updates.available());
        QCOMPARE(updates.latest(), QString("0.2.0"));
        QCOMPARE(updates.url(), QString("https://example.com/r"));
        // Skipped, the notice stays away for that version, and comes back for the next.
        updates.skip();
        QVERIFY(!updates.available());
        QVERIFY(updates.takeReply("{\"tag_name\":\"v0.2.0\",\"html_url\":\"x\"}"));
        QVERIFY(!updates.available());
        QVERIFY(updates.takeReply("{\"tag_name\":\"v0.3.0\",\"html_url\":\"x\"}"));
        QVERIFY(updates.available());
    }

    void ignoresPrereleasesAndJunk() {
        Updates updates("0.1.0");
        QVERIFY(!updates.takeReply("{\"tag_name\":\"v0.2.0\",\"prerelease\":true}"));
        QVERIFY(!updates.takeReply("not json"));
        QVERIFY(!updates.takeReply("{\"message\":\"Not Found\"}"));
        QVERIFY(!updates.available());
    }
};

QTEST_GUILESS_MAIN(UpdatesTests)
#include "updates_tests.moc"
