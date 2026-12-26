// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

#include "app_widgets/file_dialogs.h"

#ifdef __EMSCRIPTEN__

#include "app_widgets/messages.h"

#include <QComboBox>
#include <QCoreApplication>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QLineEdit>
#include <QMap>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QTimer>
#include <QtCore/private/qzipwriter_p.h>

#include <emscripten/em_js.h>

// clang-format off
EM_JS_DEPS(construe_files, "$UTF8ToString");

EM_JS(void, construe_download, (const char* name, const void* data, size_t size), {
    // The memory is shared with the threads, a Blob does not take it: copied.
    const bytes = new Uint8Array(size);
    bytes.set(HEAPU8.subarray(data, data + size));
    const url = URL.createObjectURL(new Blob([bytes], { type: 'application/octet-stream' }));
    const a = document.createElement('a');
    a.href = url;
    a.download = UTF8ToString(name);
    document.body.appendChild(a);
    a.click();
    a.remove();
    setTimeout(() => URL.revokeObjectURL(url), 60000);
});

EM_JS(void, construe_ask_before_leaving, (int ask), {
    window.onbeforeunload = ask ? (e => { e.preventDefault(); return ""; }) : null;
});
// clang-format on

namespace construe::app {

namespace {

constexpr int LOOK_MS = 300;
constexpr int QUIET_FILE_MS = 600, QUIET_FOLDER_MS = 3000;

QString newFolder(const char* kind) {
    static int n = 0;
    // Recovery copies remember paths of earlier visits: the names must not repeat.
    const QString dir = QString("/files/%1-%2-%3").arg(kind).arg(QDateTime::currentMSecsSinceEpoch(), 0, 36).arg(++n);
    QDir().mkpath(dir);
    return dir;
}

void download(const QString& name, const QByteArray& bytes) {
    construe_download(name.toUtf8().constData(), bytes.constData(), size_t(bytes.size()));
}

// Downloads what the program has written, when the writing has been quiet for a while.
class Downloads : public QObject {
public:
    static Downloads& instance() {
        static auto* d = new Downloads(QCoreApplication::instance());
        return *d;
    }
    void watchFile(const QString& path) { watch(path, {}); }
    bool watches(const QString& path) const { return targets_.contains(path); }
    void watchFolder(const QString& path, const QString& archive) { watch(path, archive); }

private:
    struct Target {
        QString archive;  // empty: one file
        QString done, seen;
        qint64 since = 0;
    };

    explicit Downloads(QObject* parent) : QObject(parent) {
        timer_.setInterval(LOOK_MS);
        connect(&timer_, &QTimer::timeout, this, [this] { look(); });
    }

    void watch(const QString& path, const QString& archive) {
        const QString now = stateOf(path, !archive.isEmpty());
        targets_[path] = {archive, now, now, 0};
        timer_.start();
    }

    static QString stateOf(const QString& path, bool folder) {
        auto one = [](const QFileInfo& i) {
            return i.isFile() ? QString("%1:%2:%3;").arg(i.filePath()).arg(i.size()).arg(i.lastModified().toMSecsSinceEpoch()) : QString();
        };
        if (!folder) return one(QFileInfo(path));
        QString s;
        for (QDirIterator it(path, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) s += one(QFileInfo(it.next()));
        return s;
    }

    void look() {
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        for (auto it = targets_.begin(); it != targets_.end(); ++it) {
            Target& t = it.value();
            const bool folder = !t.archive.isEmpty();
            const QString state = stateOf(it.key(), folder);
            if (state != t.seen) {
                t.seen = state;
                t.since = now;
            } else if (state != t.done && !state.isEmpty() && now - t.since >= (folder ? QUIET_FOLDER_MS : QUIET_FILE_MS)) {
                t.done = state;
                if (folder) sendFolder(it.key(), t.archive);
                else sendFile(it.key());
            }
        }
    }

    static void sendFile(const QString& path) {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly)) download(QFileInfo(path).fileName(), f.readAll());
    }

    static void sendFolder(const QString& path, const QString& archive) {
        const QString zip = path + ".zip";
        {
            QZipWriter w(zip);
            const QDir root(path);
            for (QDirIterator it(path, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
                QFile f(it.next());
                if (f.open(QIODevice::ReadOnly)) w.addFile(root.relativeFilePath(f.fileName()), f.readAll());
            }
            w.close();
        }
        QFile f(zip);
        if (f.open(QIODevice::ReadOnly)) download(archive, f.readAll());
        f.close();
        QFile::remove(zip);
    }

    QMap<QString, Target> targets_;
    QTimer timer_;
};

// "*.step", "*.stp" of "STEP (*.step *.stp)"
QStringList endingsOf(const QString& filter) {
    QStringList out;
    static const QRegularExpression pattern("\\*(\\.[^\\s\\)\\*]+)");
    for (auto it = pattern.globalMatch(filter); it.hasNext();) out << it.next().captured(1);
    return out;
}

}

QString pickOpenFile(QWidget* parent, const QString&, const QString&, const QString& filter, QString*, QFileDialog::Options) {
    QEventLoop wait;
    QString path, why;
    // Called by the browser itself, outside the events of Qt: it must not open windows here.
    QFileDialog::getOpenFileContent(filter, [&](const QString& name, const QByteArray& content) {
        if (!name.isEmpty()) {
            const QString p = QDir(newFolder("open")).filePath(QFileInfo(name).fileName());
            QFile f(p);
            if (f.open(QIODevice::WriteOnly) && f.write(content) == content.size() && f.flush()) path = p;
            else why = f.errorString();
        }
        wait.quit();
    }, parent);
    wait.exec();
    if (!why.isEmpty()) QMessageBox::warning(parent, "construe", why);
    if (!path.isEmpty()) Downloads::instance().watchFile(path);
    return path;
}

QString pickSaveFile(QWidget* parent, const QString& title, const QString& suggested, const QString& filter, QString* selected,
                     QFileDialog::Options) {
    const QStringList filters = filter.split(";;", Qt::SkipEmptyParts);
    QDialog dlg(parent);
    dlg.setObjectName("pageSaveDialog");
    dlg.setWindowTitle(title);
    auto* form = new QFormLayout(&dlg);
    const QString file = QFileInfo(suggested).fileName();
    auto* name = new QLineEdit(file.isEmpty() ? QString("construe") + endingsOf(filters.value(0)).value(0) : file, &dlg);
    name->setObjectName("pageSaveName");
    name->setMinimumWidth(320);
    name->setSelection(0, int(QFileInfo(name->text()).completeBaseName().size()));
    form->addRow(txt("ui.page.fileName"), name);
    auto* kind = new QComboBox(&dlg);
    kind->addItems(filters);
    if (filters.size() > 1) form->addRow(txt("ui.page.fileType"), kind);
    else kind->hide();
    auto* buttons = new QDialogButtonBox(&dlg);
    QPushButton* save = buttons->addButton(txt("ui.common.save"), QDialogButtonBox::AcceptRole);
    buttons->addButton(txt("ui.common.cancel"), QDialogButtonBox::RejectRole);
    save->setDefault(true);
    form->addRow(buttons);
    QObject::connect(name, &QLineEdit::textChanged, save, [save](const QString& t) { save->setEnabled(!t.trimmed().isEmpty()); });
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    if (dlg.exec() != QDialog::Accepted) return {};

    static const QRegularExpression bad("[\\x00-\\x1f/\\\\:*?\"<>|]");
    QString chosen = name->text().trimmed().replace(bad, "_");
    if (chosen.isEmpty()) return {};
    const QString type = filters.value(kind->currentIndex());
    // Callers look at the ending first: with several types the one in the list decides.
    if (filters.size() > 1)
        for (const QString& f : filters)
            for (const QString& e : endingsOf(f))
                if (f != type && chosen.endsWith(e, Qt::CaseInsensitive)) chosen.chop(e.size());
    const QStringList endings = endingsOf(type);
    bool known = endings.isEmpty();
    for (const QString& e : endings) known = known || chosen.endsWith(e, Qt::CaseInsensitive);
    if (!known) chosen += endings.front();
    if (selected) *selected = type;
    const QString path = QDir(newFolder("save")).filePath(chosen);
    Downloads::instance().watchFile(path);
    return path;
}

QString pickOutputFolder(QWidget*, const QString&, const QString&, QFileDialog::Options) {
    const QString path = newFolder("folder");
    Downloads::instance().watchFolder(path, "construe.zip");
    return path;
}

void downloadWhenWritten(const QString& path) {
    if (path.isEmpty() || Downloads::instance().watches(path)) return;
    QDir().mkpath(QFileInfo(path).absolutePath());
    Downloads::instance().watchFile(path);
}

void askBeforeLeaving(bool ask) { construe_ask_before_leaving(ask); }

QString pickFolder(QWidget* parent, const QString& title, const QString&, QFileDialog::Options) {
    QMessageBox::information(parent, title, txt("ui.page.noFolders"));
    return {};
}

}

#endif
