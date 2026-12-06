#pragma once
#include <EGL/egl.h>
#include <cstdint>

namespace ubc::OverlayHUD {

void Init();
void RenderFrame(EGLDisplay dpy, EGLSurface surface);
bool OnTouchEvent(int32_t action, float x, float y);

} // namespace ubc::OverlayHUD
