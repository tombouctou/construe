// SPDX-License-Identifier: AGPL-3.0-only
// Part of the WebAssembly port of construe (fork). See LICENSE.

#include "app_view/gl_widget.h"

#ifdef __EMSCRIPTEN__

#include <QOpenGLExtraFunctions>
#include <QSurfaceFormat>

#include <rhi/qrhi.h>
#include <rhi/qrhi_platform.h>

namespace construe::app {

GlWidget::GlWidget(QWidget* parent) : QRhiWidget(parent) {
    setApi(Api::OpenGL);
    setSampleCount(qMax(1, QSurfaceFormat::defaultFormat().samples()));
}

QOpenGLContext* GlWidget::context() const {
    QRhi* r = rhi();
    return r ? static_cast<const QRhiGles2NativeHandles*>(r->nativeHandles())->context : nullptr;
}

void GlWidget::makeCurrent() {
    if (QRhi* r = rhi()) r->makeThreadLocalNativeContextCurrent();
}

void GlWidget::initialize(QRhiCommandBuffer*) {}

void GlWidget::releaseResources() {
    used_ = nullptr;
    sized_ = QSize();
    fbo_ = 0;
}

void GlWidget::render(QRhiCommandBuffer* cb) {
    cb->beginPass(renderTarget(), Qt::white, {1.0f, 0}, nullptr, QRhiCommandBuffer::ExternalContent);
    cb->beginExternal();
    QOpenGLFunctions* f = context()->functions();
    GLint fbo = 0;
    f->glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbo);
    fbo_ = GLuint(fbo);
    if (used_ != rhi()) {
        used_ = rhi();
        initializeGL();
    }
    if (sized_ != size()) {
        sized_ = size();
        resizeGL(width(), height());
    }
    f->glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    f->glDisable(GL_SCISSOR_TEST);
    f->glDisable(GL_STENCIL_TEST);
    f->glDisable(GL_CULL_FACE);
    f->glDepthFunc(GL_LESS);
    f->glDepthMask(GL_TRUE);
    f->glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    f->glUseProgram(0);
    f->glBindBuffer(GL_ARRAY_BUFFER, 0);
    paintGL();
    cb->endExternal();
    cb->endPass();
}

}

#endif
