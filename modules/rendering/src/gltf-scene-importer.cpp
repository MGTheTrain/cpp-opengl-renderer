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

#include <gltf-scene-importer.h>
#include <tiny_gltf.h>
#include <utils.h>

#include <cfloat>
#include <cstdint>
#include <cstring>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <string>
#include <utility>
#include <vector>

/**
 * @note Inspired by the Vulkan glTF PBR example:
 * https://github.com/SaschaWillems/Vulkan-glTF-PBR/blob/master/base/VulkanglTFModel.cpp
 */
namespace Mgtt::Rendering {

namespace {

using Mgtt::Common::Result;

template <typename T>
bool InRange(int index, const std::vector<T>& items) {
  return index >= 0 && static_cast<size_t>(index) < items.size();
}

/**
 * @brief Bounds-checked view of an accessor's elements.
 */
struct AccessorView {
  const unsigned char* data{nullptr};  // first element
  size_t stride{0};                    // bytes between elements
  size_t count{0};
  int componentType{0};

  // memcpy instead of reinterpret_cast: glTF data need not be aligned for T.
  template <typename T>
  [[nodiscard]] T Read(size_t index) const {
    T value;
    std::memcpy(&value, data + (index * stride), sizeof(T));
    return value;
  }
};

Result<AccessorView> GetAccessorView(const tinygltf::Model& model,
                                     int accessorIndex, int expectedType,
                                     const std::string& what) {
  const auto kFail = [&what](const std::string& reason) {
    return Result<AccessorView>::Err(what + ": " + reason);
  };
  if (!InRange(accessorIndex, model.accessors)) {
    return kFail("accessor index out of range");
  }
  const tinygltf::Accessor& accessor = model.accessors[accessorIndex];
  if (accessor.sparse.isSparse) {
    return kFail("sparse accessors are not supported");
  }
  if (accessor.type != expectedType) {
    return kFail("unexpected accessor type");
  }
  if (!InRange(accessor.bufferView, model.bufferViews)) {
    return kFail("buffer view out of range");
  }
  const tinygltf::BufferView& view = model.bufferViews[accessor.bufferView];
  if (!InRange(view.buffer, model.buffers)) {
    return kFail("buffer out of range");
  }
  const tinygltf::Buffer& buffer = model.buffers[view.buffer];

  const int kComponentSize = tinygltf::GetComponentSizeInBytes(
      static_cast<uint32_t>(accessor.componentType));
  const int kComponents =
      tinygltf::GetNumComponentsInType(static_cast<uint32_t>(accessor.type));
  if (kComponentSize <= 0 || kComponents <= 0) {
    return kFail("invalid component type");
  }
  const size_t kElementSize =
      static_cast<size_t>(kComponentSize) * static_cast<size_t>(kComponents);
  const int kByteStride = accessor.ByteStride(view);
  if (kByteStride < 0) {
    return kFail("invalid byte stride");
  }
  const size_t kStride =
      kByteStride == 0 ? kElementSize : static_cast<size_t>(kByteStride);
  if (kStride < kElementSize) {
    return kFail("byte stride smaller than element size");
  }

  // The last element must lie inside both the buffer view and the buffer.
  if (view.byteOffset + view.byteLength > buffer.data.size()) {
    return kFail("buffer view exceeds buffer");
  }
  if (accessor.count > 0) {
    if (accessor.count > view.byteLength ||
        accessor.byteOffset + ((accessor.count - 1) * kStride) + kElementSize >
            view.byteLength) {
      return kFail("accessor exceeds buffer view");
    }
  }

  AccessorView result;
  result.data = buffer.data.data() + view.byteOffset + accessor.byteOffset;
  result.stride = kStride;
  result.count = accessor.count;
  result.componentType = accessor.componentType;
  return Result<AccessorView>::Ok(result);
}

// Map key of image `index`: the file path for external images, a unique
// synthetic key for data-URI and glb-embedded images (which have no path).
std::string ImageKey(const std::string& scenePath, const std::string& folder,
                     const tinygltf::Image& image, size_t index) {
  const bool kExternal = !image.uri.empty() && image.uri.rfind("data:", 0) != 0;
  return kExternal ? folder + image.uri
                   : scenePath + "#image" + std::to_string(index);
}

// tinygltf has already decoded every image into image.image. Take the
// pixels (8-bit per channel; 16-bit images are reduced to 8 bit).
Result<std::vector<unsigned char>> TakePixels(tinygltf::Image& image) {
  if (image.image.empty() || image.width <= 0 || image.height <= 0 ||
      image.component < 1 || image.component > 4) {
    return Result<std::vector<unsigned char>>::Err(
        "no decodable image data (missing file or unsupported format)");
  }
  const size_t kTexels = static_cast<size_t>(image.width) *
                         static_cast<size_t>(image.height) *
                         static_cast<size_t>(image.component);
  if (image.bits == 8) {
    if (image.image.size() < kTexels) {
      return Result<std::vector<unsigned char>>::Err("truncated image data");
    }
    return Result<std::vector<unsigned char>>::Ok(std::move(image.image));
  }
  if (image.bits == 16) {
    if (image.image.size() < kTexels * 2) {
      return Result<std::vector<unsigned char>>::Err("truncated image data");
    }
    std::vector<unsigned char> pixels(kTexels);
    for (size_t i = 0; i < kTexels; ++i) {
      uint16_t value = 0;
      std::memcpy(&value, &image.image[i * 2], sizeof(value));
      pixels[i] = static_cast<unsigned char>(value >> 8);
    }
    return Result<std::vector<unsigned char>>::Ok(std::move(pixels));
  }
  return Result<std::vector<unsigned char>>::Err("unsupported bit depth " +
                                                 std::to_string(image.bits));
}

// Fills scene.textureMap; returns the map key of every image, by index.
Result<std::vector<std::string>> LoadTextures(Scene& scene,
                                              tinygltf::Model& model) {
  const std::string kFolder = ParentDirectory(scene.path);
  std::vector<std::string> keys(model.images.size());

  for (size_t index = 0; index < model.images.size(); ++index) {
    tinygltf::Image& image = model.images[index];
    keys[index] = ImageKey(scene.path, kFolder, image, index);

    auto pixels = TakePixels(image);
    if (pixels.err()) {
      return Result<std::vector<std::string>>::Err(
          "Failed to load texture " + keys[index] + ": " + pixels.error());
    }

    Texture texture;
    texture.name = image.name;
    texture.path = keys[index];
    texture.width = image.width;
    texture.height = image.height;
    texture.nrComponents = image.component;
    texture.pixels = std::move(pixels).value();
    scene.textureMap.insert_or_assign(keys[index], std::move(texture));
  }

  std::cout << "All textures loaded to RAM for scene " << scene.path << '\n';
  return Result<std::vector<std::string>>::Ok(std::move(keys));
}

glm::vec4 ToVec4(const std::vector<double>& values, const glm::vec4& fallback) {
  return values.size() == 4
             ? glm::vec4(
                   static_cast<float>(values[0]), static_cast<float>(values[1]),
                   static_cast<float>(values[2]), static_cast<float>(values[3]))
             : fallback;
}

glm::vec3 ToVec3(const std::vector<double>& values, const glm::vec3& fallback) {
  return values.size() == 3 ? glm::vec3(static_cast<float>(values[0]),
                                        static_cast<float>(values[1]),
                                        static_cast<float>(values[2]))
                            : fallback;
}

void LoadMaterials(Scene& scene, const tinygltf::Model& model,
                   const std::vector<std::string>& imageKeys) {
  // Non-owning reference to the texture behind glTF texture `textureIndex`,
  // or an empty texture if there is none (e.g. no decodable source image).
  const auto kLookupTexture = [&](int textureIndex) -> Texture {
    if (!InRange(textureIndex, model.textures)) {
      return Texture{};
    }
    const int kSource = model.textures[textureIndex].source;
    if (!InRange(kSource, imageKeys)) {
      return Texture{};
    }
    const auto kIter = scene.textureMap.find(imageKeys[kSource]);
    return kIter != scene.textureMap.end() ? kIter->second.Reference()
                                           : Texture{};
  };

  for (const tinygltf::Material& material : model.materials) {
    PbrMaterial pbr;
    pbr.name = material.name;
    pbr.alphaCutoff = static_cast<float>(material.alphaCutoff);
    pbr.doubleSided = material.doubleSided;

    if (material.alphaMode == "MASK") {
      pbr.alphaMode = AlphaMode::MASK;
    } else if (material.alphaMode == "BLEND") {
      pbr.alphaMode = AlphaMode::BLEND;
    } else if (material.alphaMode == "OPAQUE") {
      pbr.alphaMode = AlphaMode::OPAQ;
    } else {
      pbr.alphaMode = AlphaMode::NONE;
    }

    const auto& pbrmr = material.pbrMetallicRoughness;
    pbr.baseColorTexture =
        BaseColorTexture(kLookupTexture(pbrmr.baseColorTexture.index),
                         ToVec4(pbrmr.baseColorFactor, glm::vec4(1.0f)));
    pbr.normalTexture =
        NormalTexture(kLookupTexture(material.normalTexture.index),
                      static_cast<float>(material.normalTexture.scale));
    pbr.occlusionTexture = OcclusionTexture(
        kLookupTexture(material.occlusionTexture.index),
        static_cast<float>(material.occlusionTexture.strength));
    pbr.emissiveTexture =
        EmissiveTexture(kLookupTexture(material.emissiveTexture.index),
                        ToVec3(material.emissiveFactor, glm::vec3(0.0f)));
    pbr.metallicRoughnessTexture = MetallicRoughnessTexture(
        kLookupTexture(pbrmr.metallicRoughnessTexture.index),
        static_cast<float>(pbrmr.metallicFactor),
        static_cast<float>(pbrmr.roughnessFactor));

    scene.materials.push_back(std::move(pbr));
  }
  std::cout << "Materials allocated from scene " << scene.path << '\n';
}

// Optional per-vertex float attribute; must match the vertex count if present.
Result<std::optional<AccessorView>> GetOptionalAttribute(
    const tinygltf::Model& model, const tinygltf::Primitive& primitive,
    const std::string& name, int type, size_t vertexCount) {
  const auto kIter = primitive.attributes.find(name);
  if (kIter == primitive.attributes.end()) {
    return Result<std::optional<AccessorView>>::Ok(std::nullopt);
  }
  auto view = GetAccessorView(model, kIter->second, type, name);
  if (view.err()) {
    return Result<std::optional<AccessorView>>::Err(view.error());
  }
  if (view.value().componentType != TINYGLTF_COMPONENT_TYPE_FLOAT) {
    return Result<std::optional<AccessorView>>::Err(
        name + ": only float attributes are supported");
  }
  if (view.value().count != vertexCount) {
    return Result<std::optional<AccessorView>>::Err(
        name + ": count differs from POSITION count");
  }
  return Result<std::optional<AccessorView>>::Ok(view.value());
}

// Appends one triangle primitive to `mesh`. Returns false if the primitive
// was skipped (unsupported mode or empty).
Result<bool> AppendPrimitive(Mesh& mesh, const tinygltf::Primitive& primitive,
                             const tinygltf::Model& model, const Scene& scene,
                             const std::string& nodeName) {
  constexpr int kDefaultMode = -1;  // tinygltf: mode not given => triangles
  if (primitive.mode != kDefaultMode &&
      primitive.mode != TINYGLTF_MODE_TRIANGLES) {
    std::cout << "Skipping non-triangle primitive (mode " << primitive.mode
              << ") in node " << nodeName << '\n';
    return Result<bool>::Ok(false);
  }

  const auto kPosIter = primitive.attributes.find("POSITION");
  if (kPosIter == primitive.attributes.end()) {
    return Result<bool>::Err("Primitive in node " + nodeName +
                             " has no POSITION attribute");
  }
  auto positions =
      GetAccessorView(model, kPosIter->second, TINYGLTF_TYPE_VEC3, "POSITION");
  if (positions.err()) {
    return Result<bool>::Err(positions.error());
  }
  if (positions.value().componentType != TINYGLTF_COMPONENT_TYPE_FLOAT) {
    return Result<bool>::Err(
        "POSITION: only float positions are supported (quantized mesh?)");
  }
  const size_t kVertexCount = positions.value().count;
  if (kVertexCount == 0) {
    return Result<bool>::Ok(false);
  }

  auto normals = GetOptionalAttribute(model, primitive, "NORMAL",
                                      TINYGLTF_TYPE_VEC3, kVertexCount);
  if (normals.err()) {
    return Result<bool>::Err(normals.error());
  }
  auto texcoords = GetOptionalAttribute(model, primitive, "TEXCOORD_0",
                                        TINYGLTF_TYPE_VEC2, kVertexCount);
  if (texcoords.err()) {
    return Result<bool>::Err(texcoords.error());
  }

  const size_t kVertexStart = mesh.vertexPositionAttribs.size();
  if (kVertexStart + kVertexCount > std::numeric_limits<uint32_t>::max()) {
    return Result<bool>::Err("Mesh in node " + nodeName +
                             " exceeds 2^32 vertices");
  }

  MeshPrimitive prim;
  prim.name = nodeName;
  prim.firstIndex = static_cast<uint32_t>(mesh.indices.size());
  prim.vertexCount = static_cast<uint32_t>(kVertexCount);
  prim.aabb.min = glm::vec3(FLT_MAX);
  prim.aabb.max = glm::vec3(-FLT_MAX);

  const AccessorView& kPositions = positions.value();
  const std::optional<AccessorView>& kNormals = normals.value();
  const std::optional<AccessorView>& kTexcoords = texcoords.value();

  for (size_t vtx = 0; vtx < kVertexCount; ++vtx) {
    const auto kPosition = kPositions.Read<glm::vec3>(vtx);
    mesh.vertexPositionAttribs.push_back(kPosition);
    prim.aabb.min = glm::min(prim.aabb.min, kPosition);
    prim.aabb.max = glm::max(prim.aabb.max, kPosition);

    glm::vec3 normal(0.0f);
    if (kNormals.has_value()) {
      normal = kNormals->Read<glm::vec3>(vtx);
      const float kLength = glm::length(normal);
      normal = kLength > 0.0f ? normal / kLength : glm::vec3(0.0f);
    }
    mesh.vertexNormalAttribs.push_back(normal);

    mesh.vertexTextureAttribs.push_back(kTexcoords.has_value()
                                            ? kTexcoords->Read<glm::vec2>(vtx)
                                            : glm::vec2(0.0f));
  }

  const auto kBase = static_cast<uint32_t>(kVertexStart);
  if (primitive.indices >= 0) {
    auto indices = GetAccessorView(model, primitive.indices,
                                   TINYGLTF_TYPE_SCALAR, "indices");
    if (indices.err()) {
      return Result<bool>::Err(indices.error());
    }
    const AccessorView& kIndices = indices.value();
    for (size_t i = 0; i < kIndices.count; ++i) {
      uint32_t index = 0;
      switch (kIndices.componentType) {
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_BYTE:
          index = kIndices.Read<uint8_t>(i);
          break;
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_SHORT:
          index = kIndices.Read<uint16_t>(i);
          break;
        case TINYGLTF_COMPONENT_TYPE_UNSIGNED_INT:
          index = kIndices.Read<uint32_t>(i);
          break;
        default:
          return Result<bool>::Err(
              "Unsupported index component type in primitive");
      }
      if (index >= kVertexCount) {
        return Result<bool>::Err("Index out of range in node " + nodeName);
      }
      mesh.indices.push_back(index + kBase);
    }
  } else {
    // Non-indexed primitive: generate indices so every primitive draws the
    // same way (MeshPrimitive has no first-vertex field for glDrawArrays).
    for (size_t i = 0; i < kVertexCount; ++i) {
      mesh.indices.push_back(kBase + static_cast<uint32_t>(i));
    }
  }
  prim.indexCount =
      static_cast<uint32_t>(mesh.indices.size()) - prim.firstIndex;
  prim.hasIndices = true;

  if (primitive.material >= 0) {
    if (!InRange(primitive.material, scene.materials)) {
      return Result<bool>::Err("Material index out of range in node " +
                               nodeName);
    }
    // Copy: several primitives may share one material.
    prim.pbrMaterial = scene.materials[primitive.material];
  }

  mesh.meshPrimitives.push_back(std::move(prim));
  return Result<bool>::Ok(true);
}

/**
 * @brief Builds the node tree of one glTF scene.
 */
class NodeLoader {
 public:
  NodeLoader(Scene& scene, const tinygltf::Model& model)
      : scene_(scene), model_(model), visited_(model.nodes.size(), false) {}

  Result<void> Load(const std::shared_ptr<Node>& parent, int nodeIndex) {
    if (!InRange(nodeIndex, model_.nodes)) {
      return Result<void>::Err("Node index out of range: " +
                               std::to_string(nodeIndex));
    }
    // glTF requires a strict tree; this also stops cycles.
    if (visited_[nodeIndex]) {
      return Result<void>::Err("Node graph is not a tree (node " +
                               std::to_string(nodeIndex) +
                               " has several parents or is in a cycle)");
    }
    visited_[nodeIndex] = true;

    const tinygltf::Node& node = model_.nodes[nodeIndex];
    auto newNode = std::make_shared<Node>();
    newNode->index = static_cast<uint32_t>(nodeIndex);
    newNode->parent = parent;
    newNode->name = node.name;
    if (node.translation.size() == 3) {
      newNode->pos = glm::vec3(glm::make_vec3(node.translation.data()));
    }
    if (node.rotation.size() == 4) {
      newNode->rot = glm::quat(glm::make_quat(node.rotation.data()));
    }
    if (node.scale.size() == 3) {
      newNode->scale = glm::vec3(glm::make_vec3(node.scale.data()));
    }
    if (node.matrix.size() == 16) {
      newNode->matrix = glm::make_mat4x4(node.matrix.data());
    }

    for (const int kChild : node.children) {
      if (auto result = Load(newNode, kChild); result.err()) {
        return result;
      }
    }

    if (node.mesh >= 0) {
      if (!InRange(node.mesh, model_.meshes)) {
        return Result<void>::Err("Mesh index out of range in node " +
                                 node.name);
      }
      auto mesh = std::make_shared<Mesh>();
      mesh->name = model_.meshes[node.mesh].name;
      for (const auto& primitive : model_.meshes[node.mesh].primitives) {
        auto appended =
            AppendPrimitive(*mesh, primitive, model_, scene_, node.name);
        if (appended.err()) {
          return Result<void>::Err(appended.error());
        }
      }
      // Only attach meshes that have drawable primitives (no empty bounds).
      if (!mesh->meshPrimitives.empty()) {
        for (const auto& prim : mesh->meshPrimitives) {
          mesh->aabb.min = glm::min(mesh->aabb.min, prim.aabb.min);
          mesh->aabb.max = glm::max(mesh->aabb.max, prim.aabb.max);
        }
        newNode->mesh = std::move(mesh);
      }
    }

    if (parent != nullptr) {
      parent->children.push_back(std::move(newNode));
    } else {
      std::cout << "Allocated node " << newNode->name << " with index "
                << nodeIndex << '\n';
      scene_.nodes.push_back(std::move(newNode));
    }
    return Result<void>::Ok();
  }

 private:
  Scene& scene_;
  const tinygltf::Model& model_;
  std::vector<bool> visited_;
};

// Transform each mesh's bounds to world space and grow the scene bounds.
void AccumulateBounds(AABB& sceneBounds, const Node& node) {
  if (node.mesh != nullptr) {
    node.mesh->aabb.CalculateBoundingBox(node.GetGlobalMatrix());
    sceneBounds.min = glm::min(sceneBounds.min, node.mesh->aabb.min);
    sceneBounds.max = glm::max(sceneBounds.max, node.mesh->aabb.max);
  }
  for (const auto& child : node.children) {
    AccumulateBounds(sceneBounds, *child);
  }
}

}  // namespace

Result<void> GltfSceneImporter::Load(Scene& scene, std::string_view path) {
  const std::string kPath(path);
  if (!HasExtension(kPath, {".gltf", ".glb"})) {
    return Result<void>::Err("Unsupported file suffix: " + kPath);
  }

  std::string err;
  std::string warn;
  tinygltf::Model model;
  tinygltf::TinyGLTF gltfContext;
  const bool kLoaded =
      HasExtension(kPath, {".glb"})
          ? gltfContext.LoadBinaryFromFile(&model, &err, &warn, kPath)
          : gltfContext.LoadASCIIFromFile(&model, &err, &warn, kPath);
  if (!warn.empty()) {
    std::cout << "glTF load warning: " << warn << '\n';
  }
  if (!kLoaded) {
    return Result<void>::Err("Failed to load glTF file: " + kPath +
                             (err.empty() ? "" : " — " + err));
  }
  if (model.scenes.empty()) {
    return Result<void>::Err("glTF file contains no scene: " + kPath);
  }

  // Build into a fresh scene; `scene` is only touched once everything worked.
  Scene loaded;
  loaded.path = kPath;

  auto imageKeys = LoadTextures(loaded, model);
  if (imageKeys.err()) {
    return Result<void>::Err(imageKeys.error());
  }
  LoadMaterials(loaded, model, imageKeys.value());

  const int kSceneIndex =
      InRange(model.defaultScene, model.scenes) ? model.defaultScene : 0;
  NodeLoader nodeLoader(loaded, model);
  for (const int kRoot : model.scenes[kSceneIndex].nodes) {
    if (auto result = nodeLoader.Load(nullptr, kRoot); result.err()) {
      return result;
    }
  }

  for (const auto& root : loaded.nodes) {
    root->InitialTransform();  // recurses into children
  }
  for (const auto& root : loaded.nodes) {
    AccumulateBounds(loaded.aabb, *root);
  }
  UpdateCenterAndScale(loaded.aabb);

  std::cout << "Scale equals " << loaded.aabb.scale << '\n';
  ReplaceSceneContent(scene, std::move(loaded));
  return Result<void>::Ok();
}

void GltfSceneImporter::Clear(Scene& scene) noexcept { scene.Clear(); }

}  // namespace Mgtt::Rendering
