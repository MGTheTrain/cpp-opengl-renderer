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

#include <result.h>

#include <string_view>
#include <utility>

namespace Mgtt::Rendering {

/**
 * @brief (vertex shader path, fragment shader path)
 */
using ShaderPaths = std::pair<std::string_view, std::string_view>;

/**
 * @brief Interface for managing shaders in a 3D rendering context.
 */
class IShader {
 public:
  virtual ~IShader() noexcept = default;

  /**
   * @brief (Re)compile the program from vertex and fragment shader files.
   *
   * Strong guarantee: on failure, any previously compiled program is kept,
   * so a failed hot reload does not leave the shader unusable.
   *
   * @return Ok on success, Err naming the failing file and stage.
   */
  [[nodiscard]] virtual Mgtt::Common::Result<void> Compile(
      const ShaderPaths& shaderPaths) = 0;

  /**
   * @brief Delete the shader program and reset state.
   */
  virtual void Clear() noexcept = 0;

 protected:
  // Protected (CG C.67): no slicing through IShader&, derived types movable.
  IShader() = default;
  IShader(const IShader&) = delete;
  IShader& operator=(const IShader&) = delete;
  IShader(IShader&&) noexcept = default;
  IShader& operator=(IShader&&) noexcept = default;
};

}  // namespace Mgtt::Rendering
