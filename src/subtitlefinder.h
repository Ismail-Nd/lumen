#pragma once

#include <QString>
#include <QStringList>

// Finds the subtitles a download ships beside a video but out of mpv's own
// reach: mpv picks up `Movie.en.srt` next to `Movie.mkv` by itself, while
// releases usually put theirs in `Subs/`, `Subs/<episode name>/`,
// `Subtitles/` and the like, often named only `2_English.srt`.
namespace SubtitleFinder {

struct Found {
    QString path;
    // A readable track title from the file name ("English", "English SDH").
    QString title;
};

// Every subtitle in the video's subtitle folders that belongs to it: all of
// a folder named after the video; files whose names contain the video's
// name; or, when the video is the only one in its folder, everything there.
// Reads the disk, so call it off the GUI thread.
QList<Found> find(const QString &videoPath);

// The index in `found` of the subtitle to show first: the earliest one in a
// preferred language (ISO 639-1 codes, in order), else the first. -1 if empty.
int preferred(const QList<Found> &found, const QStringList &languages);

} // namespace SubtitleFinder
