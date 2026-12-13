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

#include <iscene-importer.h>
#include <result.h>
#include <scene.h>

#include <string_view>

namespace Mgtt::Rendering {

/**
 * @brief CPU-side importer for USD / USDA / USDC / USDZ scenes.
 *
 * Parses the stage with tinyusdz and converts it via the Tydra RenderScene
 * API. Supports per-vertex float normals and texcoords (slot 0) and 8-bit
 * textures, from files, decoded by Tydra (e.g. inside .usdz) or embedded.
 * Makes no GL calls: call SceneUploader::Upload() afterwards.
 *
 * @note Mesh world transforms are not applied yet (every mesh sits at the
 * origin), because RenderMesh carries no world matrix.
 */
class UsdSceneImporter final : public ISceneImporter {
 public:
  /**
   * @brief Parse a .usd/.usda/.usdc/.usdz file (extension matched
   * case-insensitively).
   *
   * @return Err for unsupported or malformed files, e.g. missing textures,
   *         attribute counts that differ from the point count, or face-varying
   *         attributes that could not be converted to per-vertex data.
   */
  [[nodiscard]] Mgtt::Common::Result<void> Load(Mgtt::Rendering::Scene& scene,
                                                std::string_view path) override;

  void Clear(Mgtt::Rendering::Scene& scene) noexcept override;
};

}  // namespace Mgtt::Rendering
