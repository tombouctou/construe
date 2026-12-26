// SPDX-License-Identifier: AGPL-3.0-only
// Copyright (C) 2026 Arsenii Kurin — https://github.com/vlesu/construe
// Part of construe. Use, copying and modification only under the GNU AGPL v3; see LICENSE.

#include "app_agent/access.h"
#include "app_agent/modes.h"
#include "app_service/problem_report.h"
#include "app_service/startup.h"
#include "app_view/foreground.h"
#include "app_view/gl_setup.h"
#include "app_widgets/icons.h"
#include "app/app_data.h"
#include "app/build_stamp.h"
#include "app/launch.h"
#include "app/main_window.h"
#include "app_widgets/portable.h"
#include "app_widgets/session_log_api.h"
#include "app/startup_guard.h"
#include "base_util/session_temp.h"

#include <QApplication>
#include <QFileInfo>
#include <QLocale>
#include <QMenu>
#include <QMouseEvent>
#include <QScreen>
#include <QStyleOptionToolButton>
#include <QTimer>
#include <QToolButton>

#include <cstdio>
#include <memory>
#include <string>

namespace construe::app {

namespace {

#ifdef __EMSCRIPTEN__
// What Qt does differently in a page:
// - QToolButton opens its menu with exec(), which a page cannot do: the menu is shown without waiting for it;
// - a window that is not a dialog opens with its corner in the middle of the page: it is moved to where all of it is seen.
class PageEvents : public QObject {
public:
    using QObject::QObject;
    static void keepInside(QWidget* w) {
        const QScreen* s = w->screen();
        if (!s || !w->isVisible() || w->isMaximized() || w->isFullScreen()) return;
        const QRect page = s->availableGeometry(), frame = w->frameGeometry();
        if (page.contains(frame)) return;
        w->move(page.left() + qMax(0, (page.width() - frame.width()) / 2), page.top() + qMax(0, (page.height() - frame.height()) / 2));
    }
    bool eventFilter(QObject* o, QEvent* e) override {
        if (e->type() == QEvent::Show && o->isWidgetType()) {
            auto* w = static_cast<QWidget*>(o);
            if (w->isWindow() && (w->windowType() == Qt::Window || w->windowType() == Qt::Dialog || w->windowType() == Qt::Tool))
                QTimer::singleShot(0, w, [w] { keepInside(w); });
            return false;
        }
        if (e->type() != QEvent::MouseButtonPress && e->type() != QEvent::MouseButtonDblClick) return false;
        auto* b = qobject_cast<QToolButton*>(o);
        if (!b || !b->isEnabled() || static_cast<QMouseEvent*>(e)->button() != Qt::LeftButton) return false;
        QMenu* menu = b->menu() ? b->menu() : b->defaultAction() ? b->defaultAction()->menu() : nullptr;
        if (!menu || b->popupMode() == QToolButton::DelayedPopup) return false;
        if (b->popupMode() == QToolButton::MenuButtonPopup) {
            QStyleOptionToolButton opt;
            opt.initFrom(b);
            opt.toolButtonStyle = b->toolButtonStyle();
            opt.features = QStyleOptionToolButton::MenuButtonPopup | QStyleOptionToolButton::HasMenu;
            opt.subControls = QStyle::SC_ToolButton | QStyle::SC_ToolButtonMenu;
            const QRect arrow = b->style()->subControlRect(QStyle::CC_ToolButton, &opt, QStyle::SC_ToolButtonMenu, b);
            if (!arrow.contains(static_cast<QMouseEvent*>(e)->position().toPoint())) return false;
        }
        const QSize size = menu->sizeHint();
        QPoint at = b->mapToGlobal(QPoint(0, b->height()));
        if (const QScreen* s = b->screen()) at.setX(qMax(s->geometry().left(), qMin(at.x(), s->geometry().right() - size.width())));
        menu->popup(at);
        return true;
    }
};
#endif

int run(int argc, char** argv) {
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]) == "--mcp-bridge") return app_agent::runMcpBridge(argc, argv);
        if (std::string(argv[i]) == "--mcp-replay") return app_agent::runMcpReplay(argc, argv);
    }
    bool testModeKey = false;
    for (int i = 1; i < argc; ++i) testModeKey = testModeKey || std::string(argv[i]) == "--test-mode";
    QCoreApplication::setApplicationName("construe");
    installStartupGuard(startDataDir(argc, argv, !testModeKey), startArgs(argc, argv));
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "--headless")
            return app_agent::runHeadlessWith(argc, argv, {[](const std::string& text) { reportStartupFailure(QString::fromStdString(text)); },
                                                           [] { endStartupGuard(); }});
    bool testMode = false, apiServer = false;
    QString apiDataDir;
    QStringList agentAllow;
    QStringList agentGrant;
    QString reportTrust;
    for (int i = 1; i < argc; ++i)
        if (std::string(argv[i]) == "--test-mode") testMode = true;
        else if (std::string(argv[i]) == "--api-server") apiServer = true;
        else if (std::string(argv[i]) == "--data-dir" && i + 1 < argc) apiDataDir = QString::fromLocal8Bit(argv[++i]);
        else if (std::string(argv[i]) == "--agent-allow" && i + 1 < argc) agentAllow << QString::fromLocal8Bit(argv[++i]);
        else if (std::string(argv[i]) == "--agent-grant" && i + 1 < argc) agentGrant << QString::fromLocal8Bit(argv[++i]);
        else if (std::string(argv[i]) == "--report-trust" && i + 1 < argc) reportTrust = QString::fromLocal8Bit(argv[++i]);
    configureBeforeApplication(testMode);
#ifdef __EMSCRIPTEN__
    // The browser runs the events after main() has returned: these live as long as the page.
    static int appArgc = argc;
    QApplication& app = *new QApplication(appArgc, argv);
    app.installEventFilter(new PageEvents(&app));
#else
    QApplication app(argc, argv);
#endif
    app.setApplicationName("construe");
    app.setWindowIcon(appIcon());
    if (!testMode) {
        const StorageLayout layout = storageLayout();
        if (layout.portable) {
            QCoreApplication::setAttribute(Qt::AA_DisableShaderDiskCache);
            app_service::setPortableMode(true);
        }
        app_service::installLogFile(layout.dataDir.toStdString());
        app_service::installCrashHandler(layout.dataDir.toStdString());
        QObject::connect(&app, &QCoreApplication::aboutToQuit, [] {
            logSession(LogLevel::Info, "session end");
            closeSessionLog();
        });
    }
    if (testMode) installTestWindowCloak();
#ifdef __EMSCRIPTEN__
    MainWindow& w = *new MainWindow(testMode);
#else
    MainWindow w(testMode);
#endif
    if (!reportTrust.isEmpty() && !app_service::setReportTrustToken(app_widgets::AppSettings::shared(testMode),
                                                                  reportTrust.toStdString())) {
        std::fprintf(stderr, "--report-trust: not a trust token of the report server\n");
        logSession(LogLevel::Error, "--report-trust: not a trust token of the report server");
    }
    endStartupGuard();
    std::unique_ptr<app_service::HangWatchdog> watchdog;
#ifndef __EMSCRIPTEN__
    if (!testMode)
        watchdog = app_service::startHangWatchdog(storageLayout().dataDir.toStdString(), app_service::hangLimitMs(),
                                                  [&w] { w.checkCrashReport(); });
#endif
    if (!testMode)
        logSessionStart(storageLayout().dataDir, reportVersion(), reportOs());
    if (testMode) {
        w.show();
    } else {
        bringToFront(&w);
        QTimer::singleShot(0, &w, [&w] { bringToFront(&w); });
    }
    for (const QString& f : agentAllow) app_agent::allowFolderForAll(QFileInfo(f).absoluteFilePath().toStdString());
    for (const QString& f : agentGrant)
        if (!app_agent::grantFolder(f.toStdString())) logSession(LogLevel::Error, "--agent-grant: not a folder: " + f);
    if (apiServer) w.startApiServer(apiDataDir.isEmpty() ? storageLayout().dataDir : apiDataDir);
    w.openFromCommandLine(QCoreApplication::arguments());
    if (!testMode) QTimer::singleShot(0, &w, [&w] { w.startInitialSetup(QLocale::system().territory()); });
#ifdef __EMSCRIPTEN__
    return 0;
#else
    return app.exec();
#endif
}

}

int launch(int argc, char** argv) {
#ifndef __EMSCRIPTEN__
    // In a page flock() always succeeds, so the sweep takes the folder of this session for an abandoned one and removes
    // it. The files of a page are its own and go away with it: /tmp is enough.
    beginProcessTemp("construe-session", "construe-session", true);
#endif
    const BuildStamp& b = buildStamp();
    app_service::setBuildInfo({b.number, b.commit, b.updateOs, b.packageFormat});
    app_agent::setBuildInfo({b.number, b.commit});
    app_agent::setRecoveryLookup([](const std::string& dataDir, long long pid) -> std::optional<app_agent::RecoveryCopy> {
        const QString copy = newestRecoveryCopy(QString::fromStdString(dataDir), qint64(pid));
        if (copy.isEmpty()) return std::nullopt;
        const auto original = recoveryOriginal(copy);
        return app_agent::RecoveryCopy{copy.toStdString(), original ? original->toStdString() : std::string()};
    });
    const int code = run(argc, argv);
#ifndef __EMSCRIPTEN__
    endProcessTemp();
#endif
    return code;
}

}
