// SPDX-License-Identifier: GPL-3.0-or-later
#include "engine/update/gzip_reader.h"

#include <QIODevice>

namespace {

constexpr qint64 kInputBytes = 64 * 1024;

enum Flag { HeaderChecksum = 2, ExtraField = 4, FileName = 8, Comment = 16, Reserved = 0xe0 };

} // namespace

GzipReader::GzipReader(QIODevice &source) : source_(source)
{
    // Raw data, because miniz only knows the header of zlib.
    ready_ = readHeader() && mz_inflateInit2(&stream_, -MZ_DEFAULT_WINDOW_BITS) == MZ_OK;
}

GzipReader::~GzipReader()
{
    mz_inflateEnd(&stream_);
}

bool GzipReader::read(char *data, qsizetype size)
{
    stream_.next_out = reinterpret_cast<unsigned char *>(data);
    stream_.avail_out = static_cast<unsigned int>(size);
    // Behind the data there is a trailer, so there is always input until the end.
    while (ready_ && stream_.avail_out > 0)
        ready_ = (stream_.avail_in > 0 || refill()) && mz_inflate(&stream_, MZ_SYNC_FLUSH) == MZ_OK;
    return stream_.avail_out == 0;
}

bool GzipReader::refill()
{
    input_ = source_.read(kInputBytes);
    stream_.next_in = reinterpret_cast<const unsigned char *>(input_.constData());
    stream_.avail_in = static_cast<unsigned int>(input_.size());
    return !input_.isEmpty();
}

int GzipReader::nextByte()
{
    if (stream_.avail_in == 0 && !refill())
        return -1;
    --stream_.avail_in;
    return *stream_.next_in++;
}

bool GzipReader::readHeader()
{
    int header[10];
    for (int &byte : header)
        byte = nextByte();
    const int flags = header[3];
    if (header[0] != 0x1f || header[1] != 0x8b || header[2] != 8 || flags < 0 || (flags & Reserved) || header[9] < 0)
        return false;
    if (flags & ExtraField) {
        const int low = nextByte();
        const int high = nextByte();
        for (int left = low < 0 || high < 0 ? 0 : low + 256 * high; left > 0; --left)
            nextByte();
    }
    for (const Flag text : {FileName, Comment}) {
        while ((flags & text) && nextByte() > 0) {
        }
    }
    if (flags & HeaderChecksum) {
        nextByte();
        nextByte();
    }
    return true;
}
