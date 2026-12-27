#pragma once

#include <QString>
#include <QStringList>

class Settings final
{
public:
    QStringList libraryFolders() const;
    void setLibraryFolders(const QStringList &folders);
    bool addLibraryFolder(const QString &folder);
};
