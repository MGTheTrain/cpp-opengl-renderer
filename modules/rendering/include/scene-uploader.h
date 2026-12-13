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

namespace Mgtt::Rendering {

/**
 * @brief Uploads a CPU-side scene (filled by an ISceneImporter) to the GPU.
 */
class SceneUploader {
 public:
  /**
   * @brief Upload all textures and meshes of the scene.
   *
   * Requires a current GL context and a compiled scene.shader, whose
   * attribute locations are used for the vertex layout. Texture pixels are
   * released from RAM once uploaded. Mesh data is validated first (attribute
   * counts, index ranges), so malformed imports fail here instead of
   * reading out of bounds on the GPU.
   *
   * Basic guarantee: on failure, GL objects created so far belong to the
   * scene and are released by Scene::Clear().
   *
   * @return Ok on success, Err describing the first problem found.
   */
  [[nodiscard]] Mgtt::Common::Result<void> Upload(
      Mgtt::Rendering::Scene& scene);
};

}  // namespace Mgtt::Rendering
