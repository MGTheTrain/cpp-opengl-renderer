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

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#else
#include <GL/glew.h>
#endif

#ifndef GLFW_INCLUDE_NONE
#define GLFW_INCLUDE_NONE
#endif
#include <GLFW/glfw3.h>
#include <gtest/gtest.h>

#include <string>

namespace Mgtt::Rendering::Test {

/**
 * @brief Base fixture providing one hidden GL context per test suite.
 *
 * Uses GLFW directly so the rendering tests do not depend on the window
 * module. The context is created once in SetUpTestSuite and destroyed in
 * TearDownTestSuite, so GL objects owned by a test (locals or fixture
 * members) are always destroyed while their context is still alive.
 * Without a display or GL driver every test is skipped with the reason.
 */
class GlTestFixture : public ::testing::Test {
 protected:
  static void SetUpTestSuite() {
    if (glfwInit() == GLFW_FALSE) {
      initError = "glfwInit failed: " + LastGlfwError();
      return;
    }

    glfwDefaultWindowHints();
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
#ifdef __APPLE__
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 2);
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#else
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
#endif
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
    glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);

    window = glfwCreateWindow(64, 64, "rendering-test", nullptr, nullptr);
    if (window == nullptr) {
      initError = "glfwCreateWindow failed: " + LastGlfwError();
      glfwTerminate();
      return;
    }
    glfwMakeContextCurrent(window);

#ifndef __EMSCRIPTEN__
    glewExperimental = GL_TRUE;  // needed for core profiles
    if (const GLenum kStatus = glewInit(); kStatus != GLEW_OK) {
      initError =
          "glewInit failed: " + std::string(reinterpret_cast<const char*>(
                                    glewGetErrorString(kStatus)));
      TearDownTestSuite();
      return;
    }
    // glewInit can leave GL_INVALID_ENUM behind on core profiles.
    while (glGetError() != GL_NO_ERROR) {
    }
#endif
  }

  static void TearDownTestSuite() {
    if (window != nullptr) {
      glfwDestroyWindow(window);
      window = nullptr;
      glfwTerminate();
    }
  }

  void SetUp() override {
    if (window == nullptr) {
      GTEST_SKIP() << "No GL context: " << initError;
    }
    while (glGetError() != GL_NO_ERROR) {
    }  // drop errors left by earlier tests
  }

  /**
   * @brief Pop and return all pending GL errors (GL_NO_ERROR if none).
   */
  static GLenum TakeGlError() {
    GLenum first = GL_NO_ERROR;
    for (GLenum err = glGetError(); err != GL_NO_ERROR; err = glGetError()) {
      if (first == GL_NO_ERROR) {
        first = err;
      }
    }
    return first;
  }

  inline static GLFWwindow* window = nullptr;
  inline static std::string initError;

 private:
  static std::string LastGlfwError() {
    const char* description = nullptr;
    glfwGetError(&description);
    return description != nullptr ? description : "no details";
  }
};

}  // namespace Mgtt::Rendering::Test
