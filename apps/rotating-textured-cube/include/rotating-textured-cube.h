// The MIT License
//
// Copyright (c) 2024 MGTheTrain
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

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#else
#include <GL/glew.h>
#endif

#include <glfw-context.h>
#include <glfw-window.h>
#include <result.h>
#include <scene.h>

#include <glm/glm.hpp>
#include <memory>

namespace Mgtt::Apps {

/**
 * @brief GLM transformation matrices for a single draw call.
 */
struct ViewMatrices {
  glm::mat4 model{1.0f};
  glm::mat4 view{1.0f};
  glm::mat4 projection{1.0f};
  glm::mat4 mvp{1.0f};
};

/**
 * @brief Renders a rotating textured cube using OpenGL.
 */
class RotatingTexturedCube {
 public:
  /**
   * @brief Create the window, GL context, shader, texture and cube mesh.
   *
   * Returned behind a unique_ptr because the Emscripten main loop keeps a
   * pointer to the object.
   *
   * @return Err if any of these cannot be created.
   */
  [[nodiscard]] static Mgtt::Common::Result<
      std::unique_ptr<RotatingTexturedCube>>
  Create();

  ~RotatingTexturedCube() = default;

  RotatingTexturedCube(const RotatingTexturedCube&) = delete;
  RotatingTexturedCube& operator=(const RotatingTexturedCube&) = delete;
  RotatingTexturedCube(RotatingTexturedCube&&) = delete;
  RotatingTexturedCube& operator=(RotatingTexturedCube&&) = delete;

  /**
   * @brief Desktop: run until the window closes. Web: render one frame.
   */
  void Run();

 private:
  RotatingTexturedCube(Mgtt::Window::GlfwContext&& context,
                       Mgtt::Window::GlfwWindow&& window,
                       Mgtt::Rendering::Scene&& scene);

  void RenderFrame();
  void ProcessInput();
  static void FramebufferSizeCallback(GLFWwindow*, int width, int height);

  // Declaration order matters: scene_ (shader, mesh, texture) is destroyed
  // before the window and its GL context.
  Mgtt::Window::GlfwContext glfwContext_;
  Mgtt::Window::GlfwWindow window_;
  Mgtt::Rendering::Scene scene_;
  ViewMatrices matrices_{};
};

}  // namespace Mgtt::Apps
