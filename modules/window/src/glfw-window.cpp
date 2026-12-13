// The MIT License
//
// Copyright (c) 2026 MGTheTrain
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
// SOFTWARE.

#include <glfw-window.h>

#include <cassert>
#include <limits>
#include <string>
#include <utility>

namespace Mgtt::Window {

namespace {

constexpr auto kMaxDimension =
    static_cast<uint32_t>(std::numeric_limits<int>::max());

// GLFW takes int; reject values that would be invalid or wrap negative.
Mgtt::Common::Result<void> ValidateSize(uint32_t width, uint32_t height) {
  if (width == 0 || height == 0) {
    return Mgtt::Common::Result<void>::Err(
        "Window dimensions must be greater than zero");
  }
  if (width > kMaxDimension || height > kMaxDimension) {
    return Mgtt::Common::Result<void>::Err(
        "Window dimensions must not exceed INT_MAX");
  }
  return Mgtt::Common::Result<void>::Ok();
}

}  // namespace

Mgtt::Common::Result<GlfwWindow> GlfwWindow::Create(const GlfwContext& context,
                                                    std::string_view name,
                                                    uint32_t width,
                                                    uint32_t height) {
  if (!context.IsInitialized()) {
    return Mgtt::Common::Result<GlfwWindow>::Err(
        "GlfwContext is not initialized (moved-from?)");
  }
  if (auto result = ValidateSize(width, height); result.err()) {
    return Mgtt::Common::Result<GlfwWindow>::Err(result.error());
  }

  // Hints are global GLFW state; reset so earlier callers cannot leak theirs.
  glfwDefaultWindowHints();
  glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
#ifdef __APPLE__
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
  glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#else
  glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
#endif
  glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
  glfwWindowHint(GLFW_SAMPLES, 4);

  // Drop any stale message so a failure below reports its own cause.
  (void)GlfwContext::TakeLastError();

  const std::string kTitle(name);  // GLFW needs a null-terminated string
  GLFWwindow* handle =
      glfwCreateWindow(static_cast<int>(width), static_cast<int>(height),
                       kTitle.c_str(), nullptr, nullptr);
  if (handle == nullptr) {
    return Mgtt::Common::Result<GlfwWindow>::Err(
        "Failed to create GLFW window: " + GlfwContext::TakeLastError());
  }

  glfwMakeContextCurrent(handle);
  return Mgtt::Common::Result<GlfwWindow>::Ok(GlfwWindow(handle));
}

GlfwWindow::~GlfwWindow() noexcept { Destroy(); }

GlfwWindow::GlfwWindow(GlfwWindow&& other) noexcept
    : window_(std::exchange(other.window_, nullptr)) {}

GlfwWindow& GlfwWindow::operator=(GlfwWindow&& other) noexcept {
  if (this != &other) {
    Destroy();
    window_ = std::exchange(other.window_, nullptr);
  }
  return *this;
}

void GlfwWindow::Destroy() noexcept {
  if (window_ != nullptr) {
    // GLFW detaches the context first if it is current on this thread.
    glfwDestroyWindow(window_);
    window_ = nullptr;
  }
}

GLFWwindow* GlfwWindow::GetWindow() const noexcept { return window_; }

void GlfwWindow::MakeContextCurrent() noexcept {
  assert(window_ != nullptr && "use of moved-from GlfwWindow");
  glfwMakeContextCurrent(window_);
}

void GlfwWindow::SetFramebufferSizeCallback(
    GLFWframebuffersizefun callbackFunc) noexcept {
  assert(window_ != nullptr && "use of moved-from GlfwWindow");
  glfwSetFramebufferSizeCallback(window_, callbackFunc);
}

void GlfwWindow::SetScrollCallback(GLFWscrollfun callbackFunc) noexcept {
  assert(window_ != nullptr && "use of moved-from GlfwWindow");
  glfwSetScrollCallback(window_, callbackFunc);
}

void GlfwWindow::SetKeyCallback(GLFWkeyfun callbackFunc) noexcept {
  assert(window_ != nullptr && "use of moved-from GlfwWindow");
  glfwSetKeyCallback(window_, callbackFunc);
}

void GlfwWindow::SwapBuffersAndPollEvents() noexcept {
  assert(window_ != nullptr && "use of moved-from GlfwWindow");
  glfwSwapBuffers(window_);
  glfwPollEvents();
}

std::tuple<int, int> GlfwWindow::GetWindowSize() const noexcept {
  assert(window_ != nullptr && "use of moved-from GlfwWindow");
  int width = 0;
  int height = 0;
  glfwGetWindowSize(window_, &width, &height);
  return {width, height};
}

std::tuple<int, int> GlfwWindow::GetFramebufferSize() const noexcept {
  assert(window_ != nullptr && "use of moved-from GlfwWindow");
  int width = 0;
  int height = 0;
  glfwGetFramebufferSize(window_, &width, &height);
  return {width, height};
}

Mgtt::Common::Result<void> GlfwWindow::SetWindowSize(uint32_t width,
                                                     uint32_t height) {
  assert(window_ != nullptr && "use of moved-from GlfwWindow");
  if (auto result = ValidateSize(width, height); result.err()) {
    return result;
  }
  glfwSetWindowSize(window_, static_cast<int>(width), static_cast<int>(height));
  return Mgtt::Common::Result<void>::Ok();
}

bool GlfwWindow::WindowShouldClose() const noexcept {
  assert(window_ != nullptr && "use of moved-from GlfwWindow");
  return glfwWindowShouldClose(window_) != 0;
}

}  // namespace Mgtt::Window
