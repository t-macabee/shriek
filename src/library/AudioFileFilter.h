#pragma once

#include <QSet>
#include <QString>
#include <QStringList>

namespace AudioFileFilter {

const QStringList &supportedExtensions();
const QSet<QString> &supportedExtensionSet();
bool isSupportedAudioFile(const QString &filePath);
QString openFileDialogFilter();

}
