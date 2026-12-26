// SPDX-License-Identifier: AGPL-3.0-only
// Part of construe (fork). See LICENSE.

#include "app/step_archive.h"

#include "io_mesh/zip.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

#include <algorithm>
#include <string>

namespace construe::app {

namespace {

QString entryName(const std::string& raw) {
    QString n = QString::fromUtf8(raw.data(), qsizetype(raw.size()));
    if (n.contains(QChar::ReplacementCharacter)) n = QString::fromLatin1(raw.data(), qsizetype(raw.size()));
    return n.replace('\\', '/');
}

// macOS puts a service file "._name" into __MACOSX for every file it packs.
bool isStepEntry(const QString& name) {
    const QString file = name.section('/', -1);
    return !file.startsWith("._") && (file.endsWith(".step", Qt::CaseInsensitive) || file.endsWith(".stp", Qt::CaseInsensitive));
}

// A name must not lead out of the folder the archive is unpacked into.
bool isSafeName(const QString& name) {
    const QString clean = QDir::cleanPath(name);
    return !clean.isEmpty() && !clean.startsWith('/') && clean != ".." && !clean.startsWith("../") && !clean.contains(':');
}

// STEP names another file in quotes, with or without a folder: 'pin.stp', 'parts/pin.stp'.
bool namesFile(const std::string& step, const std::string& file) {
    const std::string quoted = file + "'";
    for (size_t at = step.find(quoted); at != std::string::npos; at = step.find(quoted, at + 1))
        if (at > 0 && (step[at - 1] == '\'' || step[at - 1] == '/' || step[at - 1] == '\\')) return true;
    return false;
}

}

bool isZipPath(const QString& path) { return path.endsWith(".zip", Qt::CaseInsensitive); }

Result<std::shared_ptr<StepArchive>> openStepArchive(const QByteArray& zip, const QString& archiveName) {
    const std::string file = archiveName.toStdString();
    auto parts = exchange::unzip(zip.toStdString(), [](const std::string& raw) {
        const QString n = entryName(raw);
        return isStepEntry(n) && isSafeName(n);
    });
    if (!parts) return Error("IMPORT_ARCHIVE_FORMAT").with("file", file);
    if (parts->empty()) return Error("IMPORT_ARCHIVE_NO_STEP").with("file", file);

    auto out = std::make_shared<StepArchive>();
    out->dir = std::make_unique<QTemporaryDir>();
    auto writeError = [&](const QString& why) { return Error("IO_WRITE").with("detail", why.toStdString()).with("file", file); };
    if (!out->dir->isValid()) return writeError(out->dir->errorString());
    for (size_t i = 0; i < parts->size(); ++i) {
        const auto& [raw, content] = (*parts)[i];
        StepArchive::File f;
        f.name = QDir::cleanPath(entryName(raw));
        f.path = out->dir->filePath(f.name);
        if (!QDir().mkpath(QFileInfo(f.path).path())) return writeError(QFileInfo(f.path).path());
        QFile disk(f.path);
        if (!disk.open(QIODevice::WriteOnly) || disk.write(content.data(), qint64(content.size())) != qint64(content.size())) return writeError(disk.errorString());
        const std::string base = f.name.section('/', -1).toStdString();
        for (size_t k = 0; k < parts->size() && !f.referenced; ++k)
            f.referenced = k != i && namesFile((*parts)[k].second, base);
        out->files.push_back(std::move(f));
    }
    std::stable_sort(out->files.begin(), out->files.end(), [](const auto& a, const auto& b) { return a.referenced < b.referenced; });
    return out;
}

}
