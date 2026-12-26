// SPDX-License-Identifier: AGPL-3.0-only
// Part of construe (fork). See LICENSE.

#pragma once

#include "base_error/error.h"

#include <QByteArray>
#include <QString>
#include <QTemporaryDir>

#include <memory>
#include <vector>

namespace construe::app {

// The STEP files of a zip archive, unpacked with their folders: a STEP assembly looks for the files it refers to beside
// itself. The folder lives as long as the object.
struct StepArchive {
    struct File {
        QString name;           // the path inside the archive
        QString path;           // the unpacked file
        bool referenced = false;  // another file of the archive names it, so it is a part of that one
    };
    std::unique_ptr<QTemporaryDir> dir;
    std::vector<File> files;  // assemblies first, then the files they refer to
};

bool isZipPath(const QString& path);
Result<std::shared_ptr<StepArchive>> openStepArchive(const QByteArray& zip, const QString& archiveName);

}
