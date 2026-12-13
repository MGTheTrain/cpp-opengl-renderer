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
 * @brief GLTF accessor component types.
 */
enum class GLTFParameterType {
  BYTE = 5120,
  UNSIGNED_BYTE = 5121,
  SHORT = 5122,
  UNSIGNED_SHORT = 5123,
  INT = 5124,
  UNSIGNED_INT = 5125,
  FLOAT = 5126
};

/**
 * @brief CPU-side parser for glTF / glb scenes.
 *
 * Supports external, data-URI and glb-embedded images (8- or 16-bit),
 * triangle primitives with float positions, normals and texcoords, and
 * 8/16/32-bit indices. Non-triangle primitives are skipped; non-indexed
 * primitives get generated indices. Makes no GL calls: call
 * SceneUploader::Upload() afterwards.
 */
class GltfSceneImporter final : public ISceneImporter {
 public:
  /**
   * @brief Parse a .gltf or .glb file (extension matched case-insensitively).
   *
   * @return Err for unsupported or malformed files, e.g. missing images,
   *         out-of-range indices or accessors, sparse or quantized
   *         attributes, or a node graph that is not a tree.
   */
  [[nodiscard]] Mgtt::Common::Result<void> Load(Mgtt::Rendering::Scene& scene,
                                                std::string_view path) override;

  void Clear(Mgtt::Rendering::Scene& scene) noexcept override;
};

}  // namespace Mgtt::Rendering
