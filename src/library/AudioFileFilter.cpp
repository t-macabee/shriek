#include "library/AudioFileFilter.h"

#include <QFileInfo>

namespace AudioFileFilter {

const QStringList &supportedExtensions()
{
    static const QStringList extensions = {
        QStringLiteral("mp3"), QStringLiteral("flac"), QStringLiteral("fla"),
        QStringLiteral("ogg"), QStringLiteral("oga"), QStringLiteral("opus"),
        QStringLiteral("m4a"), QStringLiteral("m4b"), QStringLiteral("m4r"),
        QStringLiteral("aac"), QStringLiteral("mp4"), QStringLiteral("wav"),
        QStringLiteral("aif"), QStringLiteral("aiff"), QStringLiteral("wv"),
        QStringLiteral("ape"), QStringLiteral("mpc"), QStringLiteral("tta"),
        QStringLiteral("wma"), QStringLiteral("asf"), QStringLiteral("spx")
    };
    return extensions;
}

const QSet<QString> &supportedExtensionSet()
{
    static const QSet<QString> extensions = []() {
        QSet<QString> result;
        const QStringList &list = supportedExtensions();
        result.reserve(list.size());
        for (const QString &extension : list)
            result.insert(extension);
        return result;
    }();
    return extensions;
}

bool isSupportedAudioFile(const QString &filePath)
{
    return supportedExtensionSet().contains(QFileInfo(filePath).suffix().toLower());
}

QString openFileDialogFilter()
{
    QStringList patterns;
    const QStringList &extensions = supportedExtensions();
    patterns.reserve(extensions.size());
    for (const QString &extension : extensions)
        patterns.append(QStringLiteral("*.%1").arg(extension));
    return QStringLiteral("Audio Files (%1);;All Files (*)").arg(patterns.join(QLatin1Char(' ')));
}

}
