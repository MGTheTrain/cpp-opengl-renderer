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
#include <scene.h>

#include <string_view>
#include <utility>

namespace Mgtt::Rendering {

/**
 * @brief Interface for importing 3D scenes into CPU-side Scene data.
 */
class ISceneImporter {
 public:
  virtual ~ISceneImporter() noexcept = default;

  /**
   * @brief Parse a scene file into CPU-side data. Makes no GL calls; upload
   * the result with SceneUploader afterwards.
   *
   * Strong guarantee: on failure `scene` is left unchanged. On success its
   * previous geometry, materials, textures and bounds are replaced, while
   * its shader and transform (pos, rot, scale, mvp, matrix) are kept.
   *
   * @return Ok on success, Err describing the first problem found.
   */
  [[nodiscard]] virtual Mgtt::Common::Result<void> Load(
      Mgtt::Rendering::Scene& scene, std::string_view path) = 0;

  /**
   * @brief Release all RAM and VRAM resources held by the scene.
   */
  virtual void Clear(Mgtt::Rendering::Scene& scene) noexcept = 0;

 protected:
  // Protected (CG C.67): no slicing through ISceneImporter&, derived types
  // stay movable.
  ISceneImporter() = default;
  ISceneImporter(const ISceneImporter&) = delete;
  ISceneImporter& operator=(const ISceneImporter&) = delete;
  ISceneImporter(ISceneImporter&&) noexcept = default;
  ISceneImporter& operator=(ISceneImporter&&) noexcept = default;

  /**
   * @brief Commit a successfully loaded scene into `target`, keeping the
   * target's shader and transform. Used as the final step of Load().
   */
  static void ReplaceSceneContent(Mgtt::Rendering::Scene& target,
                                  Mgtt::Rendering::Scene&& loaded) noexcept {
    loaded.name = std::move(target.name);
    loaded.pos = target.pos;
    loaded.rot = target.rot;
    loaded.scale = target.scale;
    loaded.mvp = target.mvp;
    loaded.matrix = target.matrix;
    loaded.shader = std::move(target.shader);
    target = std::move(loaded);
  }
};

}  // namespace Mgtt::Rendering
