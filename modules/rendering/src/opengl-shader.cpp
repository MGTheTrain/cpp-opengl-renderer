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

#include <opengl-shader.h>

#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>
#include <string>
#include <utility>

namespace Mgtt::Rendering {

namespace {

using Mgtt::Common::Result;

Result<std::string> ReadFile(std::string_view path) {
  std::ifstream file{std::string(path)};
  if (!file.is_open()) {
    return Result<std::string>::Err("Could not open shader file: " +
                                    std::string(path));
  }
  std::ostringstream stream;
  stream << file.rdbuf();
  if (file.bad()) {
    return Result<std::string>::Err("Could not read shader file: " +
                                    std::string(path));
  }
  std::string source = stream.str();
  if (source.empty()) {
    return Result<std::string>::Err("Shader file is empty: " +
                                    std::string(path));
  }
  return Result<std::string>::Ok(std::move(source));
}

// Full info log, however long (a fixed buffer silently truncates).
std::string InfoLog(GLuint object, bool isProgram) {
  GLint length = 0;
  if (isProgram) {
    glGetProgramiv(object, GL_INFO_LOG_LENGTH, &length);
  } else {
    glGetShaderiv(object, GL_INFO_LOG_LENGTH, &length);
  }
  if (length <= 1) {
    return "(no info log)";
  }
  std::string log(static_cast<size_t>(length), '\0');
  if (isProgram) {
    glGetProgramInfoLog(object, length, nullptr, log.data());
  } else {
    glGetShaderInfoLog(object, length, nullptr, log.data());
  }
  log.resize(static_cast<size_t>(length) - 1);  // drop the trailing '\0'
  return log;
}

// On success the caller owns the returned shader object.
Result<GLuint> CompileStage(GLenum stage, std::string_view path,
                            const std::string& source) {
  const char* kStageName = stage == GL_VERTEX_SHADER ? "Vertex" : "Fragment";

  const GLuint kShader = glCreateShader(stage);
  if (kShader == 0) {
    return Result<GLuint>::Err(std::string("glCreateShader failed for ") +
                               kStageName +
                               " shader (is a GL context current?)");
  }

  const char* src = source.c_str();
  glShaderSource(kShader, 1, &src, nullptr);
  glCompileShader(kShader);

  GLint success = GL_FALSE;
  glGetShaderiv(kShader, GL_COMPILE_STATUS, &success);
  if (success == GL_FALSE) {
    std::string message = std::string(kStageName) +
                          " shader compilation failed (" + std::string(path) +
                          "):\n" + InfoLog(kShader, false);
    glDeleteShader(kShader);
    return Result<GLuint>::Err(std::move(message));
  }
  return Result<GLuint>::Ok(kShader);
}

}  // namespace

Result<OpenGlShader> OpenGlShader::Create(const ShaderPaths& shaderPaths) {
  OpenGlShader shader;
  if (auto result = shader.Compile(shaderPaths); result.err()) {
    return Result<OpenGlShader>::Err(result.error());
  }
  return Result<OpenGlShader>::Ok(std::move(shader));
}

OpenGlShader::~OpenGlShader() noexcept { Clear(); }

OpenGlShader::OpenGlShader(OpenGlShader&& other) noexcept
    : id_(std::exchange(other.id_, 0)) {}

OpenGlShader& OpenGlShader::operator=(OpenGlShader&& other) noexcept {
  if (this != &other) {
    Clear();
    id_ = std::exchange(other.id_, 0);
  }
  return *this;
}

uint32_t OpenGlShader::GetProgramId() const noexcept { return id_; }

Result<void> OpenGlShader::Compile(const ShaderPaths& shaderPaths) {
  const auto& [vsPath, fsPath] = shaderPaths;
  if (vsPath.empty()) {
    return Result<void>::Err("Empty vertex shader path");
  }
  if (fsPath.empty()) {
    return Result<void>::Err("Empty fragment shader path");
  }

  auto vsSource = ReadFile(vsPath);
  if (vsSource.err()) {
    return Result<void>::Err(vsSource.error());
  }
  auto fsSource = ReadFile(fsPath);
  if (fsSource.err()) {
    return Result<void>::Err(fsSource.error());
  }

  auto vertex = CompileStage(GL_VERTEX_SHADER, vsPath, vsSource.value());
  if (vertex.err()) {
    return Result<void>::Err(vertex.error());
  }
  auto fragment = CompileStage(GL_FRAGMENT_SHADER, fsPath, fsSource.value());
  if (fragment.err()) {
    glDeleteShader(vertex.value());
    return Result<void>::Err(fragment.error());
  }

  const GLuint kProgram = glCreateProgram();
  if (kProgram == 0) {
    glDeleteShader(vertex.value());
    glDeleteShader(fragment.value());
    return Result<void>::Err("glCreateProgram failed");
  }
  glAttachShader(kProgram, vertex.value());
  glAttachShader(kProgram, fragment.value());
  glLinkProgram(kProgram);
  // Only flagged for deletion here; freed together with the program.
  glDeleteShader(vertex.value());
  glDeleteShader(fragment.value());

  GLint linked = GL_FALSE;
  glGetProgramiv(kProgram, GL_LINK_STATUS, &linked);
  if (linked == GL_FALSE) {
    std::string message = "Program linking failed (" + std::string(vsPath) +
                          ", " + std::string(fsPath) + "):\n" +
                          InfoLog(kProgram, true);
    glDeleteProgram(kProgram);
    return Result<void>::Err(std::move(message));
  }

  // Strong guarantee: replace the old program only once the new one linked.
  Clear();
  id_ = kProgram;

  std::cout << "Shader program compiled from " << vsPath << " and " << fsPath
            << '\n';
  return Result<void>::Ok();
}

void OpenGlShader::Clear() noexcept {
  if (id_ > 0) {
    glDeleteProgram(id_);
    std::cout << "Deleted shader program " << id_ << '\n';
    id_ = 0;
  }
}

Result<void> OpenGlShader::Use() const {
  if (id_ == 0) {
    return Result<void>::Err("Shader program not compiled");
  }
  glUseProgram(id_);
  return Result<void>::Ok();
}

GLint OpenGlShader::UniformLocation(std::string_view name) const {
  assert(id_ != 0 && "uniform set on an uncompiled shader");
  // glGetUniformLocation needs a null-terminated string.
  return glGetUniformLocation(id_, std::string(name).c_str());
}

void OpenGlShader::SetBool(std::string_view name, bool value) const {
  glUniform1i(UniformLocation(name), static_cast<int>(value));
}
void OpenGlShader::SetInt(std::string_view name, int32_t value) const {
  glUniform1i(UniformLocation(name), value);
}
void OpenGlShader::SetFloat(std::string_view name, float value) const {
  glUniform1f(UniformLocation(name), value);
}
void OpenGlShader::SetVec2(std::string_view name, const glm::vec2& vec) const {
  glUniform2fv(UniformLocation(name), 1, &vec[0]);
}
void OpenGlShader::SetVec2(std::string_view name, float xVal,
                           float yVal) const {
  glUniform2f(UniformLocation(name), xVal, yVal);
}
void OpenGlShader::SetVec3(std::string_view name, const glm::vec3& vec) const {
  glUniform3fv(UniformLocation(name), 1, &vec[0]);
}
void OpenGlShader::SetVec3(std::string_view name, float xVal, float yVal,
                           float zVal) const {
  glUniform3f(UniformLocation(name), xVal, yVal, zVal);
}
void OpenGlShader::SetVec4(std::string_view name, const glm::vec4& vec) const {
  glUniform4fv(UniformLocation(name), 1, &vec[0]);
}
void OpenGlShader::SetVec4(std::string_view name, float xVal, float yVal,
                           float zVal, float wVal) const {
  glUniform4f(UniformLocation(name), xVal, yVal, zVal, wVal);
}
void OpenGlShader::SetMat2(std::string_view name, const glm::mat2& mat) const {
  glUniformMatrix2fv(UniformLocation(name), 1, GL_FALSE, &mat[0][0]);
}
void OpenGlShader::SetMat3(std::string_view name, const glm::mat3& mat) const {
  glUniformMatrix3fv(UniformLocation(name), 1, GL_FALSE, &mat[0][0]);
}
void OpenGlShader::SetMat4(std::string_view name, const glm::mat4& mat) const {
  glUniformMatrix4fv(UniformLocation(name), 1, GL_FALSE, &mat[0][0]);
}

}  // namespace Mgtt::Rendering
