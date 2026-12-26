// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

#pragma once

#include "app_widgets/app_widgets_export.h"

#include <QFileDialog>
#include <QString>

namespace construe::app {

// The dialogs of QFileDialog with the same arguments. A page has no access to the disk, so there:
// - a file to open is copied into the memory of the page, the path is of the copy;
// - a file to save gets a name and a path in the memory of the page; every time the program writes it, the browser
//   downloads it. A file that was opened is watched too: saving it downloads it.
// - the files written into the folder of pickOutputFolder() are downloaded as one zip archive.
#ifndef __EMSCRIPTEN__
inline QString pickOpenFile(QWidget* parent, const QString& title, const QString& dir, const QString& filter,
                            QString* selected = nullptr, QFileDialog::Options opt = {}) {
    return QFileDialog::getOpenFileName(parent, title, dir, filter, selected, opt);
}
inline QString pickSaveFile(QWidget* parent, const QString& title, const QString& suggested, const QString& filter,
                            QString* selected = nullptr, QFileDialog::Options opt = {}) {
    return QFileDialog::getSaveFileName(parent, title, suggested, filter, selected, opt);
}
inline QString pickOutputFolder(QWidget* parent, const QString& title, const QString& dir = {},
                                QFileDialog::Options opt = QFileDialog::ShowDirsOnly) {
    return QFileDialog::getExistingDirectory(parent, title, dir, opt);
}
inline QString pickFolder(QWidget* parent, const QString& title, const QString& dir = {},
                          QFileDialog::Options opt = QFileDialog::ShowDirsOnly) {
    return QFileDialog::getExistingDirectory(parent, title, dir, opt);
}
#else
CONSTRUE_APP_WIDGETS_API QString pickOpenFile(QWidget* parent, const QString& title, const QString& dir, const QString& filter,
                                              QString* selected = nullptr, QFileDialog::Options opt = {});
CONSTRUE_APP_WIDGETS_API QString pickSaveFile(QWidget* parent, const QString& title, const QString& suggested, const QString& filter,
                                              QString* selected = nullptr, QFileDialog::Options opt = {});
CONSTRUE_APP_WIDGETS_API QString pickOutputFolder(QWidget* parent, const QString& title, const QString& dir = {},
                                                  QFileDialog::Options opt = {});
// A folder to read from: a page cannot have it, a message says so.
CONSTRUE_APP_WIDGETS_API QString pickFolder(QWidget* parent, const QString& title, const QString& dir = {},
                                            QFileDialog::Options opt = {});
// Before writing a file whose path was not chosen here, such as the document of a recovery copy: makes the folder and
// downloads the file as above.
CONSTRUE_APP_WIDGETS_API void downloadWhenWritten(const QString& path);
// Whether the browser asks before the page is closed or loaded again.
CONSTRUE_APP_WIDGETS_API void askBeforeLeaving(bool ask);
#endif

}
