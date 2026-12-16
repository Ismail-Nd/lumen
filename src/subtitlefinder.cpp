#include "subtitlefinder.h"

#include <QCollator>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHash>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>

namespace {

const QStringList kSubtitleSuffixes = {"srt", "ass", "ssa", "vtt", "sub", "idx", "sup", "smi"};
const QSet<QString> kVideoSuffixes = {"mkv", "mp4", "avi", "mov", "webm", "wmv", "flv", "m4v", "ts",
                                      "m2ts", "mpg", "mpeg", "3gp", "ogv"};
// Folder names releases keep subtitles in, compared in lower case.
const QSet<QString> kSubtitleFolders = {"sub", "subs", "subtitle", "subtitles", "subtitulos", "legendas",
                                        "srt", "srts", "untertitel", "sous-titres"};

// Lower case with separators collapsed, so "Show.Name.S01E02" and
// "show name s01e02" compare equal.
QString normalized(const QString &text) {
    static const QRegularExpression separators("[\\s._\\-\\[\\]()]+");
    return text.toLower().replace(separators, " ").trimmed();
}

bool isSubtitle(const QFileInfo &info) { return kSubtitleSuffixes.contains(info.suffix().toLower()); }

// "2_English" → "English", "English.SDH" → "English SDH", "eng" stays.
QString titleFor(const QFileInfo &info) {
    static const QRegularExpression leadingNumber("^\\d+[\\s._\\-]+");
    QString stem = info.completeBaseName();
    stem.remove(leadingNumber);
    stem.replace('_', ' ').replace('.', ' ');
    return stem.trimmed().isEmpty() ? info.completeBaseName() : stem.trimmed();
}

QList<QFileInfo> subtitlesUnder(const QString &folder, int depth) {
    QList<QFileInfo> found;
    const QDir dir(folder);
    for (const QFileInfo &info : dir.entryInfoList(QDir::Files | QDir::Readable)) {
        if (isSubtitle(info))
            found << info;
    }
    if (depth > 0) {
        for (const QFileInfo &child : dir.entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot | QDir::Readable))
            found << subtitlesUnder(child.absoluteFilePath(), depth - 1);
    }
    return found;
}

} // namespace

namespace SubtitleFinder {

QList<Found> find(const QString &videoPath) {
    const QFileInfo video(videoPath);
    if (!video.isFile())
        return {};
    const QDir folder = video.absoluteDir();
    const QString name = normalized(video.completeBaseName());

    int videos = 0;
    QList<QFileInfo> folders;
    for (const QFileInfo &entry : folder.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot)) {
        if (entry.isDir() && kSubtitleFolders.contains(entry.fileName().toLower()))
            folders << entry;
        else if (entry.isFile() && kVideoSuffixes.contains(entry.suffix().toLower()))
            ++videos;
    }

    QList<QFileInfo> picked;
    for (const QFileInfo &subs : folders) {
        // A folder named after the video (Subs/Show.S01E02/…) is all its.
        bool ownFolder = false;
        for (const QFileInfo &child : QDir(subs.absoluteFilePath()).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (normalized(child.fileName()) == name) {
                picked << subtitlesUnder(child.absoluteFilePath(), 1);
                ownFolder = true;
            }
        }
        if (ownFolder)
            continue;
        const QList<QFileInfo> all = subtitlesUnder(subs.absoluteFilePath(), 2);
        QList<QFileInfo> named;
        for (const QFileInfo &sub : all) {
            if (normalized(sub.completeBaseName()).contains(name))
                named << sub;
        }
        // Files that name the video win; a lone movie owns the whole folder.
        if (!named.isEmpty())
            picked << named;
        else if (videos <= 1)
            picked << all;
    }

    // Numbered names first in number order ("2_English" before "10_French").
    QCollator collator;
    collator.setNumericMode(true);
    collator.setCaseSensitivity(Qt::CaseInsensitive);
    std::sort(picked.begin(), picked.end(), [&](const QFileInfo &a, const QFileInfo &b) {
        return collator.compare(a.absoluteFilePath(), b.absoluteFilePath()) < 0;
    });

    QList<Found> found;
    QSet<QString> seen;
    for (const QFileInfo &info : picked) {
        // A .sub beside its .idx is one VobSub track, loaded through the .idx.
        if (info.suffix().compare("sub", Qt::CaseInsensitive) == 0
            && QFileInfo::exists(info.absolutePath() + "/" + info.completeBaseName() + ".idx"))
            continue;
        if (seen.contains(info.absoluteFilePath()))
            continue;
        seen.insert(info.absoluteFilePath());
        found.append({info.absoluteFilePath(), titleFor(info)});
    }
    return found;
}

int preferred(const QList<Found> &found, const QStringList &languages) {
    if (found.isEmpty())
        return -1;
    // The words release groups write languages as, by ISO 639-1 code.
    static const QHash<QString, QStringList> words = {
        {"en", {"english", "eng", "en"}},     {"fr", {"french", "fre", "fra", "fr", "francais"}},
        {"es", {"spanish", "spa", "es", "espanol", "latino"}},
        {"pt", {"portuguese", "por", "pt", "brazilian", "ptbr"}},
        {"de", {"german", "ger", "deu", "de", "deutsch"}}, {"it", {"italian", "ita", "it"}},
        {"ar", {"arabic", "ara", "ar"}},       {"ru", {"russian", "rus", "ru"}},
        {"zh", {"chinese", "chi", "zho", "zh", "chs", "cht"}}, {"ja", {"japanese", "jpn", "ja"}},
        {"ko", {"korean", "kor", "ko"}},       {"nl", {"dutch", "dut", "nld", "nl"}},
        {"da", {"danish", "dan", "da"}},       {"sw", {"swahili", "swa", "sw"}},
        {"tr", {"turkish", "tur", "tr"}},      {"pl", {"polish", "pol", "pl"}},
        {"hi", {"hindi", "hin", "hi"}},        {"rw", {"kinyarwanda", "kin", "rw"}},
    };
    static const QRegularExpression wordBreak("[^a-z]+");
    for (const QString &language : languages) {
        const QStringList wanted = words.value(language.toLower().left(2), {language.toLower()});
        for (int i = 0; i < found.size(); ++i) {
            const QStringList tokens = QFileInfo(found[i].path).completeBaseName().toLower().split(wordBreak, Qt::SkipEmptyParts);
            for (const QString &token : tokens) {
                if (wanted.contains(token))
                    return i;
            }
        }
    }
    return 0;
}

} // namespace SubtitleFinder
