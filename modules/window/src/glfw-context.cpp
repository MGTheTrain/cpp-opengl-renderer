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

#include <glfw-context.h>

#include <string>
#include <utility>

namespace Mgtt::Window {

namespace {

int refCount = 0;
std::string lastError;

// Installed before glfwInit() so init failures are described too.
// Note: this replaces any error callback set elsewhere.
void ErrorCallback(int code, const char* description) {
  lastError = "GLFW error " + std::to_string(code) + ": " +
              (description != nullptr ? description : "unknown");
}

}  // namespace

Mgtt::Common::Result<GlfwContext> GlfwContext::Create() {
  if (refCount == 0) {
    glfwSetErrorCallback(ErrorCallback);
    if (glfwInit() == GLFW_FALSE) {
      return Mgtt::Common::Result<GlfwContext>::Err(
          "Failed to initialize GLFW: " + TakeLastError());
    }
  }
  ++refCount;

  GlfwContext context;
  context.owns_ = true;
  return Mgtt::Common::Result<GlfwContext>::Ok(std::move(context));
}

GlfwContext::~GlfwContext() noexcept { Release(); }

GlfwContext::GlfwContext(GlfwContext&& other) noexcept
    : owns_(std::exchange(other.owns_, false)) {}

GlfwContext& GlfwContext::operator=(GlfwContext&& other) noexcept {
  if (this != &other) {
    Release();
    owns_ = std::exchange(other.owns_, false);
  }
  return *this;
}

void GlfwContext::Release() noexcept {
  if (!owns_) {
    return;
  }
  owns_ = false;
  if (--refCount == 0) {
    glfwTerminate();
  }
}

std::string GlfwContext::TakeLastError() {
  std::string error = std::exchange(lastError, std::string{});
  return error.empty() ? "no details reported by GLFW" : error;
}

}  // namespace Mgtt::Window
