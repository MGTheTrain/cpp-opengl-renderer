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

// Keep GLFW from pulling in the system gl.h, which would break any later
// #include <GL/glew.h> ("gl.h included before glew.h"). The rendering
// module includes its own GL loader.
#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <result.h>

#include <string>

namespace Mgtt::Window {

/**
 * @brief RAII owner of the GLFW library lifetime.
 *
 * Reference-counted: glfwInit() runs when the first context is created and
 * glfwTerminate() when the last live one is destroyed, so several instances
 * (e.g. a test fixture plus application code) cannot terminate GLFW under
 * each other. GLFW requires init/terminate on the main thread, so the count
 * is deliberately not atomic.
 */
class GlfwContext {
 public:
  /**
   * @brief Initialise GLFW (or join an existing initialisation).
   * @return Err with GLFW's description if glfwInit() fails, e.g. no display.
   */
  [[nodiscard]] static Mgtt::Common::Result<GlfwContext> Create();

  ~GlfwContext() noexcept;

  GlfwContext(const GlfwContext&) = delete;
  GlfwContext& operator=(const GlfwContext&) = delete;
  GlfwContext(GlfwContext&& other) noexcept;
  GlfwContext& operator=(GlfwContext&& other) noexcept;

  /**
   * @brief False for a moved-from context.
   */
  [[nodiscard]] bool IsInitialized() const noexcept { return owns_; }

  /**
   * @brief Return and clear the last error reported through GLFW's error
   * callback. Never empty: returns a placeholder if GLFW reported nothing.
   */
  [[nodiscard]] static std::string TakeLastError();

 private:
  GlfwContext() noexcept = default;
  void Release() noexcept;

  bool owns_{false};
};

}  // namespace Mgtt::Window
