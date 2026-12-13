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
#include <result.h>
#include <stb_image.h>
#include <texture.h>
#include <utils.h>

#include <string>
#include <string_view>
#include <vector>

namespace Mgtt::Rendering {

/**
 * @brief Manages GPU texture resources for IBL and environment mapping.
 *
 * Every Load* call either succeeds completely or leaves the container's
 * texture ids as they were (a failed load never wipes a working cube map or
 * the caller's shaders).
 *
 * @note Reference: https://learnopengl.com/PBR/IBL/Diffuse-irradiance
 */
class TextureManager {
 public:
  TextureManager() noexcept = default;
  ~TextureManager() noexcept = default;
  TextureManager(const TextureManager&) = delete;
  TextureManager& operator=(const TextureManager&) = delete;
  TextureManager(TextureManager&&) = delete;
  TextureManager& operator=(TextureManager&&) = delete;

  /**
   * @brief Build the cube map from six face images.
   *
   * Faces must be square and of equal size. Replaces an existing cube map.
   *
   * @param container Target container; receives cubeMapTextureId.
   * @param texturePaths Exactly six paths in GL order: +X, -X, +Y, -Y, +Z, -Z.
   * @return Ok on success, Err on a wrong face count or the first face that
   *         fails to load or has the wrong size.
   */
  [[nodiscard]] Mgtt::Common::Result<void> LoadFromEnvMap(
      Mgtt::Rendering::RenderTexturesContainer& container,
      const std::vector<std::string>& texturePaths);

  /**
   * @brief Load an equirectangular image and convert it to a cube map.
   *
   * Radiance .hdr files keep their dynamic range (16-bit float cube map);
   * other formats (PNG, JPEG, ...) are converted as 8-bit. Replaces an
   * existing cube map.
   *
   * @param container Target container; eq2CubeMapShader must already be
   *                  compiled before calling this.
   * @param texturePath Path to the equirectangular image.
   * @return Ok on success, Err with a descriptive message on failure.
   */
  [[nodiscard]] Mgtt::Common::Result<void> LoadFromHdr(
      Mgtt::Rendering::RenderTexturesContainer& container,
      std::string_view texturePath);

  /**
   * @brief Render the BRDF look-up texture.
   *
   * Creates the capture framebuffer if no previous load did.
   *
   * @param container Target container; brdfLutShader must already be compiled.
   * @return Ok on success (also if the LUT already exists), Err if the shader
   *         program is missing or the framebuffer is incomplete.
   */
  [[nodiscard]] Mgtt::Common::Result<void> LoadBrdfLut(
      Mgtt::Rendering::RenderTexturesContainer& container);

  /**
   * @brief Release all GL resources held by the container.
   *
   * @param container Container to clear.
   */
  void Clear(Mgtt::Rendering::RenderTexturesContainer& container) noexcept;
};

}  // namespace Mgtt::Rendering
