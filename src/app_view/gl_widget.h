// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

#pragma once

// The base of the 3D view. In a browser two WebGL contexts cannot share a texture, and QOpenGLWidget needs just that to
// show its picture in the window. There the view draws with the context of the window itself, through QRhiWidget; the
// class has the part of the interface of QOpenGLWidget that the view uses.

#ifndef __EMSCRIPTEN__

#include <QOpenGLWidget>

namespace construe::app {
using GlWidget = QOpenGLWidget;
}

#else

#include "app_view/app_view_export.h"

#include <QOpenGLContext>
#include <QRhiWidget>
#include <QSize>

namespace construe::app {

class CONSTRUE_APP_VIEW_API GlWidget : public QRhiWidget {
public:
    explicit GlWidget(QWidget* parent);
    bool isValid() const { return fbo_ != 0; }
    GLuint defaultFramebufferObject() const { return fbo_; }
    QOpenGLContext* context() const;
    void makeCurrent();
    void doneCurrent() {}

protected:
    virtual void initializeGL() = 0;
    virtual void resizeGL(int w, int h) = 0;
    virtual void paintGL() = 0;
    void initialize(QRhiCommandBuffer* cb) override;
    void render(QRhiCommandBuffer* cb) override;
    void releaseResources() override;

private:
    QRhi* used_ = nullptr;
    QSize sized_;
    GLuint fbo_ = 0;
};

}

#endif
