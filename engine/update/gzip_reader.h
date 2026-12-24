// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once

#include <QByteArray>

#include <miniz.h>

class QIODevice;

// Decompresses a gzip file piece by piece, so that the size of the memory does not depend on the file.
class GzipReader
{
public:
    explicit GzipReader(QIODevice &source);
    ~GzipReader();
    Q_DISABLE_COPY_MOVE(GzipReader)

    // Fills the buffer completely. false at the end and if the file is damaged. The checksum of gzip is not looked at,
    // because the archive has been verified before.
    bool read(char *data, qsizetype size);

private:
    bool refill();
    int nextByte(); // -1 at the end
    bool readHeader();

    QIODevice &source_;
    QByteArray input_;
    mz_stream stream_{};
    bool ready_ = false; // More can be read.
};
