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

#include <stb_image.h>
#include <usd-scene-importer.h>
#include <utils.h>

#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstring>
#include <glm/glm.hpp>
#include <iostream>
#include <memory>
#include <string>
#include <tinyusdz.hh>
#include <tydra/render-data.hh>
#include <tydra/scene-access.hh>
#include <utility>
#include <vector>

namespace Mgtt::Rendering {

namespace {

using Mgtt::Common::Result;
namespace tydra = tinyusdz::tydra;

template <typename T>
bool InRange(int64_t index, const std::vector<T>& items) {
  return index >= 0 && static_cast<uint64_t>(index) < items.size();
}

// Decode an encoded image (PNG, JPEG, ...) from a file or memory with stb.
// The stb buffer is copied into the texture and freed right away.
Result<void> DecodeWithStb(Texture& texture, stbi_uc* decoded,
                           const std::string& source) {
  if (decoded == nullptr) {
    return Result<void>::Err("Failed to decode texture " + source + ": " +
                             (stbi_failure_reason() != nullptr
                                  ? stbi_failure_reason()
                                  : "unknown error"));
  }
  const size_t kSize = static_cast<size_t>(texture.width) *
                       static_cast<size_t>(texture.height) *
                       static_cast<size_t>(texture.nrComponents);
  texture.pixels.assign(decoded, decoded + kSize);
  stbi_image_free(decoded);
  return Result<void>::Ok();
}

// Fills scene.textureMap; returns the map key of every image, by index
// ("" for images that were skipped).
Result<std::vector<std::string>> LoadTextures(
    Scene& scene, const tydra::RenderScene& renderScene) {
  const std::string kBaseDir = ParentDirectory(scene.path);
  std::vector<std::string> keys(renderScene.images.size());

  for (size_t index = 0; index < renderScene.images.size(); ++index) {
    const tydra::TextureImage& image = renderScene.images[index];
    Texture texture;
    texture.name = image.asset_identifier;

    std::string resolvedPath;
    if (!image.asset_identifier.empty()) {
      resolvedPath = image.asset_identifier;
      const bool kAbsolute = resolvedPath.front() == '/' ||
                             resolvedPath.find(":/") != std::string::npos ||
                             resolvedPath.find(":\\") != std::string::npos;
      if (!kAbsolute) {
        resolvedPath.insert(0, kBaseDir);
      }
    }
    texture.path = !resolvedPath.empty()
                       ? resolvedPath
                       : scene.path + "#image" + std::to_string(index);

    const bool kHasBuffer = InRange(image.buffer_id, renderScene.buffers);
    if (image.decoded && kHasBuffer) {
      // Tydra already decoded the texels (load_texture_assets = true).
      // Use the buffer's own component type: when Tydra converts texels
      // (e.g. 8-bit to float) it updates the buffer, not
      // image.texelComponentType.
      const tydra::BufferData& buffer = renderScene.buffers[image.buffer_id];
      const size_t kTexels = static_cast<size_t>(std::max(image.width, 0)) *
                             static_cast<size_t>(std::max(image.height, 0)) *
                             static_cast<size_t>(std::max(image.channels, 0));
      if (kTexels == 0 || image.channels > 4) {
        return Result<std::vector<std::string>>::Err(
            "Invalid decoded texture data: " + texture.path);
      }

      if (buffer.componentType == tydra::ComponentType::UInt8) {
        if (buffer.data.size() < kTexels) {
          return Result<std::vector<std::string>>::Err(
              "Truncated texture data: " + texture.path);
        }
        texture.pixels.assign(
            buffer.data.begin(),
            buffer.data.begin() + static_cast<std::ptrdiff_t>(kTexels));
      } else if (buffer.componentType == tydra::ComponentType::Float) {
        if (buffer.data.size() < kTexels * sizeof(float)) {
          return Result<std::vector<std::string>>::Err(
              "Truncated texture data: " + texture.path);
        }
        // Normalised [0, 1] floats to 8-bit texels.
        texture.pixels.resize(kTexels);
        for (size_t i = 0; i < kTexels; ++i) {
          float value = 0.0f;
          std::memcpy(&value, buffer.data.data() + (i * sizeof(float)),
                      sizeof(float));
          texture.pixels[i] = static_cast<unsigned char>(
              std::lround(std::clamp(value, 0.0F, 1.0F) * 255.0F));
        }
      } else {
        std::cout << "Skipping texture with unsupported texel type "
                  << texture.path << '\n';
        continue;
      }
      texture.width = image.width;
      texture.height = image.height;
      texture.nrComponents = image.channels;
    } else if (!resolvedPath.empty()) {
      stbi_uc* decoded = stbi_load(resolvedPath.c_str(), &texture.width,
                                   &texture.height, &texture.nrComponents, 0);
      if (auto result = DecodeWithStb(texture, decoded, resolvedPath);
          result.err()) {
        return Result<std::vector<std::string>>::Err(result.error());
      }
    } else if (kHasBuffer) {
      // Raw encoded bytes (e.g. PNG data embedded in the stage).
      const auto& buffer = renderScene.buffers[image.buffer_id].data;
      stbi_uc* decoded = stbi_load_from_memory(
          buffer.data(), static_cast<int>(buffer.size()), &texture.width,
          &texture.height, &texture.nrComponents, 0);
      if (auto result = DecodeWithStb(texture, decoded, texture.path);
          result.err()) {
        return Result<std::vector<std::string>>::Err(result.error());
      }
    } else {
      continue;
    }

    keys[index] = texture.path;
    scene.textureMap.insert_or_assign(texture.path, std::move(texture));
  }

  std::cout << "All textures loaded to RAM for USD scene " << scene.path
            << '\n';
  return Result<std::vector<std::string>>::Ok(std::move(keys));
}

void LoadMaterials(Scene& scene, const tydra::RenderScene& renderScene,
                   const std::vector<std::string>& imageKeys) {
  // Non-owning reference to the texture behind UVTexture `textureId`, or an
  // empty texture if there is none.
  const auto kLookupTexture = [&](int64_t textureId) -> Texture {
    if (!InRange(textureId, renderScene.textures)) {
      return Texture{};
    }
    const int64_t kImageId = renderScene.textures[textureId].texture_image_id;
    if (!InRange(kImageId, imageKeys) || imageKeys[kImageId].empty()) {
      return Texture{};
    }
    const auto kIter = scene.textureMap.find(imageKeys[kImageId]);
    return kIter != scene.textureMap.end() ? kIter->second.Reference()
                                           : Texture{};
  };

  for (const auto& tydraMaterial : renderScene.materials) {
    PbrMaterial pbr;
    pbr.name = tydraMaterial.name;

    // surfaceShader is a PreviewSurfaceShader. Each ShaderParam<T> has
    // .texture_id (-1 = no texture) and .value (the constant fallback).
    const auto& shader = tydraMaterial.surfaceShader;

    pbr.baseColorTexture = BaseColorTexture(
        kLookupTexture(shader.diffuseColor.texture_id),
        glm::vec4(shader.diffuseColor.value[0], shader.diffuseColor.value[1],
                  shader.diffuseColor.value[2], 1.0f));
    pbr.metallicRoughnessTexture =
        MetallicRoughnessTexture(kLookupTexture(shader.metallic.texture_id),
                                 shader.metallic.value, shader.roughness.value);
    pbr.normalTexture =
        NormalTexture(kLookupTexture(shader.normal.texture_id), 1.0f);
    pbr.occlusionTexture = OcclusionTexture(
        kLookupTexture(shader.occlusion.texture_id), shader.occlusion.value);
    pbr.emissiveTexture = EmissiveTexture(
        kLookupTexture(shader.emissiveColor.texture_id),
        glm::vec3(shader.emissiveColor.value[0], shader.emissiveColor.value[1],
                  shader.emissiveColor.value[2]));

    pbr.alphaCutoff = shader.opacityThreshold.value;
    pbr.doubleSided = false;  // not on RenderMaterial
    pbr.alphaMode = AlphaMode::OPAQ;

    scene.materials.push_back(std::move(pbr));
  }
}

// Copy a per-vertex attribute (e.g. float3 normals) into `out`. Fails on an
// unexpected format, non-per-vertex data or a count other than vertexCount.
template <typename Vec>
Result<void> CopyVertexAttribute(const tydra::VertexAttribute& attribute,
                                 tydra::VertexAttributeFormat expectedFormat,
                                 size_t vertexCount, const std::string& what,
                                 std::vector<Vec>& out) {
  if (attribute.format != expectedFormat || attribute.elementSize != 1) {
    return Result<void>::Err(what + ": unsupported attribute format");
  }
  if (!attribute.is_vertex()) {
    return Result<void>::Err(
        what +
        ": only per-vertex data is supported (face-varying data "
        "could not be converted)");
  }
  const size_t kStride = attribute.stride_bytes();
  if (attribute.vertex_count() != vertexCount || kStride < sizeof(Vec)) {
    return Result<void>::Err(what + ": count differs from point count");
  }
  const auto& data = attribute.get_data();
  out.resize(vertexCount);
  for (size_t i = 0; i < vertexCount; ++i) {
    std::memcpy(&out[i], data.data() + (i * kStride), sizeof(Vec));
  }
  return Result<void>::Ok();
}

Result<void> LoadMeshes(Scene& scene, const tydra::RenderScene& renderScene) {
  for (const auto& tydraMesh : renderScene.meshes) {
    const std::string& kName = tydraMesh.prim_name;
    const size_t kVertexCount = tydraMesh.points.size();
    if (kVertexCount == 0) {
      continue;
    }

    auto mesh = std::make_shared<Mesh>();
    mesh->name = kName;
    mesh->vertexPositionAttribs.reserve(kVertexCount);
    for (const auto& point : tydraMesh.points) {
      mesh->vertexPositionAttribs.emplace_back(point[0], point[1], point[2]);
    }

    if (!tydraMesh.normals.empty()) {
      if (auto result = CopyVertexAttribute(
              tydraMesh.normals, tydra::VertexAttributeFormat::Vec3,
              kVertexCount, kName + " normals", mesh->vertexNormalAttribs);
          result.err()) {
        return result;
      }
    } else {
      mesh->vertexNormalAttribs.assign(kVertexCount, glm::vec3(0.0f));
    }

    const auto kTexcoords = tydraMesh.texcoords.find(0);
    if (kTexcoords != tydraMesh.texcoords.end() &&
        !kTexcoords->second.empty()) {
      if (auto result = CopyVertexAttribute(
              kTexcoords->second, tydra::VertexAttributeFormat::Vec2,
              kVertexCount, kName + " texcoords", mesh->vertexTextureAttribs);
          result.err()) {
        return result;
      }
    } else {
      mesh->vertexTextureAttribs.assign(kVertexCount, glm::vec2(0.0f));
    }

    // Triangulated indices when triangulate = true.
    for (const uint32_t kIndex : tydraMesh.faceVertexIndices()) {
      if (kIndex >= kVertexCount) {
        return Result<void>::Err("Mesh " + kName +
                                 " has an index beyond its point count");
      }
      mesh->indices.push_back(kIndex);
    }

    // RenderMesh has no extent, so compute the bounds from the points.
    for (const auto& position : mesh->vertexPositionAttribs) {
      mesh->aabb.min = glm::min(mesh->aabb.min, position);
      mesh->aabb.max = glm::max(mesh->aabb.max, position);
    }

    MeshPrimitive prim;
    prim.name = kName;
    prim.firstIndex = 0;
    prim.indexCount = static_cast<uint32_t>(mesh->indices.size());
    prim.vertexCount = static_cast<uint32_t>(kVertexCount);
    prim.hasIndices = !mesh->indices.empty();
    prim.aabb = mesh->aabb;
    if (InRange(tydraMesh.material_id, scene.materials)) {
      // Copy: several meshes may share one material.
      prim.pbrMaterial = scene.materials[tydraMesh.material_id];
    }
    mesh->meshPrimitives.push_back(std::move(prim));

    auto node = std::make_shared<Node>();
    node->name = kName;
    node->mesh = std::move(mesh);
    std::cout << "Allocated USD node " << node->name << '\n';
    scene.nodes.push_back(std::move(node));
  }
  return Result<void>::Ok();
}

}  // namespace

Result<void> UsdSceneImporter::Load(Scene& scene, std::string_view path) {
  const std::string kPath(path);
  if (!HasExtension(kPath, {".usd", ".usda", ".usdc", ".usdz"})) {
    return Result<void>::Err("Unsupported file suffix: " + kPath);
  }
  if (!tinyusdz::IsUSD(kPath)) {
    return Result<void>::Err("File not found or not a USD format: " + kPath);
  }

  std::string warn;
  std::string err;
  tinyusdz::Stage stage;
  if (!tinyusdz::LoadUSDFromFile(kPath, &stage, &warn, &err)) {
    return Result<void>::Err("Failed to load USD file: " + kPath +
                             (err.empty() ? "" : " — " + err));
  }
  if (!warn.empty()) {
    std::cout << "USD load warning: " << warn << '\n';
  }

  tydra::RenderScene renderScene;
  tydra::RenderSceneConverter converter;
  tydra::RenderSceneConverterEnv env(stage);
  env.mesh_config.triangulate = true;
  env.mesh_config.build_vertex_indices = true;
  env.scene_config.load_texture_assets = true;
  // Keep 8-bit textures 8-bit instead of letting Tydra convert them to float
  // (4x the memory, and the renderer uploads 8-bit textures anyway).
  env.material_config.preserve_texel_bitdepth = true;
  env.set_search_paths({ParentDirectory(kPath)});

  if (!converter.ConvertToRenderScene(env, &renderScene)) {
    return Result<void>::Err("Failed to convert USD stage to RenderScene: " +
                             converter.GetError());
  }
  if (const std::string kWarn = converter.GetWarning(); !kWarn.empty()) {
    std::cout << "RenderScene converter warning: " << kWarn << '\n';
  }

  // Build into a fresh scene; `scene` is only touched once everything worked.
  Scene loaded;
  loaded.path = kPath;

  auto imageKeys = LoadTextures(loaded, renderScene);
  if (imageKeys.err()) {
    return Result<void>::Err(imageKeys.error());
  }
  LoadMaterials(loaded, renderScene, imageKeys.value());
  if (auto result = LoadMeshes(loaded, renderScene); result.err()) {
    return result;
  }

  for (const auto& node : loaded.nodes) {
    loaded.aabb.min = glm::min(loaded.aabb.min, node->mesh->aabb.min);
    loaded.aabb.max = glm::max(loaded.aabb.max, node->mesh->aabb.max);
  }
  UpdateCenterAndScale(loaded.aabb);

  std::cout << "USD scene loaded: " << kPath << " (scale=" << loaded.aabb.scale
            << ")\n";
  ReplaceSceneContent(scene, std::move(loaded));
  return Result<void>::Ok();
}

void UsdSceneImporter::Clear(Scene& scene) noexcept { scene.Clear(); }

}  // namespace Mgtt::Rendering
