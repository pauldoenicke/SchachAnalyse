// SPDX-License-Identifier: GPL-3.0-or-later
#include <QFile>
#include <QTest>
#include <QVariant>
#include <QXmlStreamReader>

namespace {

// Everything about one <intent-filter>
struct Filter
{
    QStringList actions;
    QStringList types;
    QStringList schemes;
    QStringList hosts;
    QStringList paths;
    bool isDefault = false;
};

// Value of a property list: dictionaries, lists, texts and switches
QVariant readValue(QXmlStreamReader &xml)
{
    if (xml.name() == u"dict") {
        QVariantMap values;
        while (xml.readNextStartElement()) {
            if (xml.name() != u"key")
                xml.raiseError("A value without a key");
            const QString key = xml.readElementText();
            if (values.contains(key))
                xml.raiseError("Twice: " + key);
            if (!xml.readNextStartElement())
                xml.raiseError("No value for " + key);
            values.insert(key, readValue(xml));
        }
        return values;
    }
    if (xml.name() == u"array") {
        QVariantList values;
        while (xml.readNextStartElement())
            values << readValue(xml);
        return values;
    }
    if (xml.name() == u"true" || xml.name() == u"false") {
        const bool value = xml.name() == u"true";
        xml.skipCurrentElement();
        return value;
    }
    if (xml.name() != u"string")
        xml.raiseError("Unknown: " + xml.name().toString());
    return xml.readElementText();
}

const auto kAndroid = QStringLiteral("http://schemas.android.com/apk/res/android");

} // namespace

// The files that describe the app to Android and iOS. Nothing here can build for iOS, so at least a lost entry is noticed.
class TestPhoneManifests : public QObject
{
    Q_OBJECT

private slots:
    void initTestCase();
    void plistKeepsWhatQtNeeds();
    void plistOffersPgnFiles();
    void plistExplainsTheLocalNetwork();
    void activityIsStartedOnce();
    void backGestureReachesTheApp();
    void dataStayOnTheDevice();
    void otherAppsCanHandOverGames();
    void nothingElseIsOffered();
    void javaFitsTheManifest();

private:
    QVariantMap plist_;
    QHash<QString, QXmlStreamAttributes> elements_; // of the manifest, the last one of each name
    QStringList permissions_;
    QList<Filter> filters_;
};

void TestPhoneManifests::initTestCase()
{
    QFile plist(QStringLiteral(INFO_PLIST));
    QVERIFY(plist.open(QIODevice::ReadOnly));
    const QByteArray content = plist.readAll();
    QVERIFY(!content.contains('@') && !content.contains("${MACOSX"));
    QXmlStreamReader xml(content);
    QVERIFY(xml.readNextStartElement() && xml.name() == u"plist");
    QVERIFY(xml.readNextStartElement() && xml.name() == u"dict");
    plist_ = readValue(xml).toMap();
    QVERIFY2(!xml.hasError(), qPrintable(xml.errorString()));

    QFile manifest(QStringLiteral(ANDROID_FOLDER "/AndroidManifest.xml"));
    QVERIFY(manifest.open(QIODevice::ReadOnly));
    QXmlStreamReader android(&manifest);
    while (!android.atEnd()) {
        if (android.readNext() != QXmlStreamReader::StartElement)
            continue;
        const QString name = android.name().toString();
        const auto value = [&android](const char *key) { return android.attributes().value(kAndroid, QLatin1String(key)).toString(); };
        elements_.insert(name, android.attributes());
        if (name == u"uses-permission")
            permissions_ << value("name");
        if (name == u"intent-filter")
            filters_.append(Filter());
        if (filters_.isEmpty())
            continue;
        Filter &filter = filters_.last();
        const auto note = [&value](QStringList &list, const char *key) {
            if (!value(key).isEmpty())
                list << value(key);
        };
        if (name == u"action")
            note(filter.actions, "name");
        if (name == u"category")
            filter.isDefault = filter.isDefault || value("name") == u"android.intent.category.DEFAULT";
        if (name == u"data") {
            note(filter.types, "mimeType");
            note(filter.schemes, "scheme");
            note(filter.hosts, "host");
            note(filter.paths, "pathSuffix");
            note(filter.paths, "pathPattern");
        }
    }
    QVERIFY2(!android.hasError(), qPrintable(android.errorString()));
    QCOMPARE(filters_.size(), 4);
}

void TestPhoneManifests::plistKeepsWhatQtNeeds()
{
    // Without the launch screen, iOS shows the app in a small area with black bars.
    QCOMPARE(plist_["UILaunchStoryboardName"].toString(), "LaunchScreen");
    QCOMPARE(plist_["UISupportedInterfaceOrientations"].toList().size(), 4);
    QCOMPARE(plist_["LSRequiresIPhoneOS"].toBool(), true);
    QCOMPARE(plist_["CFBundleIdentifier"].toString(), QStringLiteral(APP_ID));
    QCOMPARE(plist_["CFBundleExecutable"].toString(), "OwlMate");
    QCOMPARE(plist_["CFBundleDisplayName"].toString(), "${PRODUCT_NAME}"); // for Xcode
    QCOMPARE(plist_["CFBundleShortVersionString"].toString(), "1.2.3");
    for (const char *key : {"CFBundleInfoDictionaryVersion", "CFBundlePackageType", "CFBundleName", "CFBundleVersion",
                            "CFBundleIconFile", "CFBundleDevelopmentRegion", "CFBundleAllowMixedLocalizations"})
        QVERIFY2(plist_.contains(key), key);
}

void TestPhoneManifests::plistOffersPgnFiles()
{
    const QVariantMap type = plist_["UTImportedTypeDeclarations"].toList().value(0).toMap();
    const QString identifier = type["UTTypeIdentifier"].toString();
    QVERIFY(!identifier.isEmpty());
    QCOMPARE(type["UTTypeConformsTo"].toStringList(), QStringList{"public.plain-text"});
    const QVariantMap tags = type["UTTypeTagSpecification"].toMap();
    QCOMPARE(tags["public.filename-extension"].toStringList(), QStringList{"pgn"});
    QVERIFY(tags["public.mime-type"].toStringList().contains("application/vnd.chess-pgn"));

    const QVariantMap document = plist_["CFBundleDocumentTypes"].toList().value(0).toMap();
    QCOMPARE(document["LSItemContentTypes"].toStringList(), QStringList{identifier});
    QCOMPARE(document["LSHandlerRank"].toString(), "Alternate");
    // A copy in the inbox, see FileOpenListener
    QVERIFY(plist_.contains("LSSupportsOpeningDocumentsInPlace"));
    QCOMPARE(plist_["LSSupportsOpeningDocumentsInPlace"].toBool(), false);
    QVERIFY(!plist_.contains("CFBundleURLTypes"));
}

void TestPhoneManifests::plistExplainsTheLocalNetwork()
{
    QVERIFY(plist_["NSLocalNetworkUsageDescription"].toString().contains("Freund"));
}

// Qt restarts the app if its activity is created a second time in the same process.
void TestPhoneManifests::activityIsStartedOnce()
{
    const QXmlStreamAttributes activity = elements_["activity"];
    QCOMPARE(activity.value(kAndroid, "launchMode"), u"singleTask");
    const QStringList changes = activity.value(kAndroid, "configChanges").toString().split('|');
    for (const char *change : {"orientation", "screenSize", "smallestScreenSize", "screenLayout", "density", "uiMode", "locale",
                               "fontScale", "keyboard", "keyboardHidden", "layoutDirection", "navigation", "colorMode",
                               "touchscreen", "fontWeightAdjustment", "grammaticalGender"})
        QVERIFY2(changes.contains(change), change);
}

void TestPhoneManifests::backGestureReachesTheApp()
{
    QCOMPARE(elements_["application"].value(kAndroid, "enableOnBackInvokedCallback"), u"true");
}

void TestPhoneManifests::dataStayOnTheDevice()
{
    QCOMPARE(elements_["application"].value(kAndroid, "allowBackup"), u"false");
    QCOMPARE(elements_["provider"].value(kAndroid, "exported"), u"false");
    QCOMPARE(permissions_, QStringList{"android.permission.ACCESS_LOCAL_NETWORK"});
}

void TestPhoneManifests::otherAppsCanHandOverGames()
{
    int opens = 0;
    int shares = 0;
    for (const Filter &filter : std::as_const(filters_)) {
        if (filter.actions.contains("android.intent.action.MAIN"))
            continue;
        QVERIFY(filter.isDefault); // Otherwise no app finds it.
        if (filter.actions == QStringList{"android.intent.action.VIEW"}) {
            ++opens;
            QCOMPARE(filter.schemes, QStringList{"content"}); // never file://
        } else {
            QCOMPARE(filter.actions, QStringList{"android.intent.action.SEND"});
            ++shares;
            QVERIFY(filter.types.contains("text/plain"));
        }
        if (filter.paths.isEmpty()) {
            for (const char *type : {"application/vnd.chess-pgn", "application/x-chess-pgn"})
                QVERIFY2(filter.types.contains(type), type);
        }
    }
    QCOMPARE(opens, 2);
    QCOMPARE(shares, 1);
}

// General types only together with the end of the name
void TestPhoneManifests::nothingElseIsOffered()
{
    for (const Filter &filter : std::as_const(filters_)) {
        if (!filter.actions.contains("android.intent.action.VIEW"))
            continue;
        const bool isGeneral = std::ranges::any_of(filter.types, [](const QString &type) { return !type.contains("chess"); });
        QCOMPARE(isGeneral, !filter.paths.isEmpty());
        QCOMPARE(isGeneral, filter.hosts == QStringList{"*"}); // Android ignores the path without a host.
        for (const QString &path : filter.paths)
            QVERIFY(path.endsWith(".pgn", Qt::CaseInsensitive));
    }
}

void TestPhoneManifests::javaFitsTheManifest()
{
    QCOMPARE(elements_["activity"].value(kAndroid, "name"), u".OwlMateActivity");
    const QString folder = QStringLiteral(ANDROID_FOLDER "/src/") + QStringLiteral(APP_ID).replace('.', '/');
    for (const char *name : {"/OwlMateActivity.java", "/IncomingIntents.java"}) {
        QFile source(folder + name);
        QVERIFY(source.open(QIODevice::ReadOnly));
        QVERIFY(source.readAll().contains("package " APP_ID ";"));
    }
}

QTEST_GUILESS_MAIN(TestPhoneManifests)
#include "tst_phone_manifests.moc"
