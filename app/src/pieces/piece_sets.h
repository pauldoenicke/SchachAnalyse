// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>
#include <QHash>
#include <QObject>
#include <QQmlEngine>
#include <QString>
#include <QUrl>

struct PieceImport;

// The two built-in sets of pieces and one set imported by the user.
// A set consists of twelve images named wK, wQ, wR, wB, wN, wP and the same with b for black.
class PieceSets : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool hasImported READ hasImported NOTIFY importedChanged FINAL)
    // Part of the image addresses, so that new images are not taken for the old ones.
    Q_PROPERTY(int revision READ revision NOTIFY importedChanged FINAL)

public:
    explicit PieceSets(QObject *parent = nullptr);

    bool hasImported() const { return !imported_.isEmpty(); }
    int revision() const { return revision_; }

    // Contents of an SVG or PNG file. An unknown set falls back to the first one.
    QByteArray image(const QString &set, const QString &piece) const;

    // Both return a message if something is missing or damaged. The previous set then stays.
    Q_INVOKABLE QString importFolder(const QUrl &folder);
    Q_INVOKABLE QString importFiles(const QList<QUrl> &files);

signals:
    void importedChanged();

private:
    QString use(const PieceImport &import);

    QHash<QString, QByteArray> imported_;
    int revision_ = 0;
};
