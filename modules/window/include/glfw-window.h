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

#pragma once

#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <glfw-context.h>
#include <iwindow.h>
#include <result.h>

#include <cstdint>
#include <string_view>
#include <tuple>

namespace Mgtt::Window {

/**
 * @brief GLFW-backed IWindow implementation.
 *
 * Error model: runtime failures (no display, invalid size) are returned as
 * Result. Calling a member function other than GetWindow() on a moved-from
 * window is a programming error and is caught by assert in debug builds.
 */
class GlfwWindow : public IWindow {
 public:
  /**
   * @brief Create a window with an OpenGL 3.3 core context (3.2 on macOS)
   * and make that context current on the calling thread.
   *
   * @param context A live GlfwContext. Taking it as a parameter makes the
   *                init order explicit; it must outlive the window.
   * @return Err if the context is not initialised, the size is 0 or exceeds
   *         INT_MAX, or GLFW fails to create the window.
   */
  [[nodiscard]] static Mgtt::Common::Result<GlfwWindow> Create(
      const GlfwContext& context, std::string_view name, uint32_t width,
      uint32_t height);

  ~GlfwWindow() noexcept override;

  GlfwWindow(const GlfwWindow&) = delete;
  GlfwWindow& operator=(const GlfwWindow&) = delete;
  GlfwWindow(GlfwWindow&& other) noexcept;
  GlfwWindow& operator=(GlfwWindow&& other) noexcept;

  /**
   * @brief Underlying handle; nullptr for a moved-from window.
   */
  [[nodiscard]] GLFWwindow* GetWindow() const noexcept;

  /**
   * @brief Make this window's GL context current. Needed after creating a
   * second window, since Create() switches the current context.
   */
  void MakeContextCurrent() noexcept;

  void SetFramebufferSizeCallback(GLFWframebuffersizefun callbackFunc) noexcept;
  void SetScrollCallback(GLFWscrollfun callbackFunc) noexcept;
  void SetKeyCallback(GLFWkeyfun callbackFunc) noexcept;

  void SwapBuffersAndPollEvents() noexcept;

  /**
   * @brief Window size in screen coordinates. Do not use for glViewport.
   */
  [[nodiscard]] std::tuple<int, int> GetWindowSize() const noexcept;

  /**
   * @brief Framebuffer size in pixels. Use this for glViewport: on HiDPI /
   * Retina displays it is larger than GetWindowSize().
   */
  [[nodiscard]] std::tuple<int, int> GetFramebufferSize() const noexcept;

  /**
   * @brief Request a new window size. The window manager may apply it
   * asynchronously (X11/Wayland) or clamp it to the screen.
   * @return Err if a dimension is 0 or exceeds INT_MAX.
   */
  [[nodiscard]] Mgtt::Common::Result<void> SetWindowSize(uint32_t width,
                                                         uint32_t height);

  [[nodiscard]] bool WindowShouldClose() const noexcept;

 private:
  explicit GlfwWindow(GLFWwindow* window) noexcept : window_(window) {}
  void Destroy() noexcept;

  GLFWwindow* window_{nullptr};
};

}  // namespace Mgtt::Window
