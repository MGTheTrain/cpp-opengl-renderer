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

#include <scene-uploader.h>

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#else
#include <GL/glew.h>
#endif

#include <utils.h>

#include <algorithm>
#include <iostream>
#include <map>
#include <string>
#include <vector>

namespace Mgtt::Rendering {

namespace {

using Mgtt::Common::Result;
using TextureMap = std::map<std::string, Mgtt::Rendering::Texture>;

Result<void> UploadTexture(Texture& texture) {
  if (texture.pixels.empty()) {
    return Result<void>::Ok();  // nothing to upload, or already uploaded
  }

  // Sized internal formats: valid on desktop GL 3.3 and on GLES3/WebGL2,
  // which rejects the unsized GL_RED / GL_RG.
  GLint internalFormat = 0;
  GLenum format = 0;
  switch (texture.nrComponents) {
    case 1:
      internalFormat = GL_R8;
      format = GL_RED;
      break;
    case 2:
      internalFormat = GL_RG8;
      format = GL_RG;
      break;
    case 3:
      internalFormat = GL_RGB8;
      format = GL_RGB;
      break;
    case 4:
      internalFormat = GL_RGBA8;
      format = GL_RGBA;
      break;
    default:
      return Result<void>::Err("Texture " + texture.path +
                               " has unsupported channel count " +
                               std::to_string(texture.nrComponents));
  }

  const size_t kExpectedSize = static_cast<size_t>(texture.width) *
                               static_cast<size_t>(texture.height) *
                               static_cast<size_t>(texture.nrComponents);
  if (texture.width <= 0 || texture.height <= 0 ||
      texture.pixels.size() < kExpectedSize) {
    return Result<void>::Err("Texture " + texture.path +
                             " has invalid dimensions or too little data");
  }

  if (texture.id == 0) {
    glGenTextures(1, &texture.id);
  }
  glBindTexture(GL_TEXTURE_2D, texture.id);
  // Rows of 1- and 3-channel images are not 4-byte aligned in general.
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, internalFormat, texture.width, texture.height,
               0, format, GL_UNSIGNED_BYTE, texture.pixels.data());
  glPixelStorei(GL_UNPACK_ALIGNMENT, 4);  // restore the GL default
  glGenerateMipmap(GL_TEXTURE_2D);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                  GL_LINEAR_MIPMAP_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glBindTexture(GL_TEXTURE_2D, 0);

  texture.pixels = std::vector<unsigned char>();  // release RAM
  return Result<void>::Ok();
}

// Materials hold non-owning texture references created before upload; give
// them the GL ids now owned by the texture map.
void PatchTextureId(Texture& texture, const TextureMap& textureMap) {
  if (texture.path.empty()) {
    return;
  }
  if (const auto kIter = textureMap.find(texture.path);
      kIter != textureMap.end()) {
    texture.id = kIter->second.id;
  }
}

void PatchMaterialIds(Node& node, const TextureMap& textureMap) {
  if (node.mesh != nullptr) {
    for (auto& primitive : node.mesh->meshPrimitives) {
      auto& material = primitive.pbrMaterial;
      PatchTextureId(material.baseColorTexture, textureMap);
      PatchTextureId(material.metallicRoughnessTexture, textureMap);
      PatchTextureId(material.normalTexture, textureMap);
      PatchTextureId(material.emissiveTexture, textureMap);
      PatchTextureId(material.occlusionTexture, textureMap);
    }
  }
  for (const auto& child : node.children) {
    PatchMaterialIds(*child, textureMap);
  }
}

Result<void> ValidateMesh(const Mesh& mesh) {
  const size_t kVertexCount = mesh.vertexPositionAttribs.size();
  if (kVertexCount == 0) {
    return Result<void>::Err("Mesh " + mesh.name +
                             " has no vertex position attributes");
  }
  const auto kMatches = [kVertexCount](size_t count) {
    return count == 0 || count == kVertexCount;
  };
  if (!kMatches(mesh.vertexNormalAttribs.size()) ||
      !kMatches(mesh.vertexTextureAttribs.size())) {
    return Result<void>::Err("Mesh " + mesh.name +
                             ": normal/texcoord count differs from position "
                             "count");
  }
  const bool kIndexOutOfRange = std::any_of(
      mesh.indices.begin(), mesh.indices.end(), [kVertexCount](uint32_t index) {
        return static_cast<size_t>(index) >= kVertexCount;
      });
  if (kIndexOutOfRange) {
    return Result<void>::Err("Mesh " + mesh.name +
                             " has an index beyond its vertex count");
  }
  return Result<void>::Ok();
}

// Upload one attribute array into its own buffer. Attributes the mesh does
// not have, or the shader does not use (location -1), are skipped.
template <typename T>
void UploadAttribute(uint32_t& buffer, const std::vector<T>& attributes,
                     GLuint shaderId, const char* name, GLint components) {
  if (attributes.empty()) {
    return;
  }
  glGenBuffers(1, &buffer);
  glBindBuffer(GL_ARRAY_BUFFER, buffer);
  glBufferData(GL_ARRAY_BUFFER,
               static_cast<GLsizeiptr>(attributes.size() * sizeof(T)),
               attributes.data(), GL_STATIC_DRAW);

  const GLint kLocation = glGetAttribLocation(shaderId, name);
  if (kLocation < 0) {
    return;
  }
  const auto kIndex = static_cast<GLuint>(kLocation);
  glEnableVertexAttribArray(kIndex);
  glVertexAttribPointer(kIndex, components, GL_FLOAT, GL_FALSE,
                        static_cast<GLsizei>(sizeof(T)), nullptr);
}

Result<void> UploadMesh(Mesh& mesh, GLuint shaderId) {
  if (HasValuesGreaterThanZero(
          {mesh.vao, mesh.ebo, mesh.pos, mesh.normal, mesh.tex})) {
    return Result<void>::Err("Mesh " + mesh.name + " is already uploaded");
  }
  if (auto result = ValidateMesh(mesh); result.err()) {
    return result;
  }

  glGenVertexArrays(1, &mesh.vao);
  glBindVertexArray(mesh.vao);

  if (!mesh.indices.empty()) {
    glGenBuffers(1, &mesh.ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, mesh.ebo);
    glBufferData(
        GL_ELEMENT_ARRAY_BUFFER,
        static_cast<GLsizeiptr>(mesh.indices.size() * sizeof(uint32_t)),
        mesh.indices.data(), GL_STATIC_DRAW);
  }

  UploadAttribute(mesh.pos, mesh.vertexPositionAttribs, shaderId,
                  "inVertexPosition", 3);
  UploadAttribute(mesh.normal, mesh.vertexNormalAttribs, shaderId,
                  "inVertexNormal", 3);
  UploadAttribute(mesh.tex, mesh.vertexTextureAttribs, shaderId,
                  "inVertexTextureCoordinates", 2);

  glBindVertexArray(0);  // the VAO keeps its element buffer binding
  glBindBuffer(GL_ARRAY_BUFFER, 0);
  return Result<void>::Ok();
}

Result<void> UploadNode(Node& node, GLuint shaderId) {
  if (node.mesh != nullptr) {
    if (auto result = UploadMesh(*node.mesh, shaderId); result.err()) {
      return result;
    }
  }
  for (const auto& child : node.children) {
    if (auto result = UploadNode(*child, shaderId); result.err()) {
      return result;
    }
  }
  return Result<void>::Ok();
}

}  // namespace

Result<void> SceneUploader::Upload(Mgtt::Rendering::Scene& scene) {
  const GLuint kShaderId = scene.shader.GetProgramId();
  if (kShaderId == 0) {
    return Result<void>::Err(
        "Scene shader is not compiled; compile it before uploading");
  }

  for (auto& [key, texture] : scene.textureMap) {
    if (auto result = UploadTexture(texture); result.err()) {
      return result;
    }
  }
  for (const auto& node : scene.nodes) {
    PatchMaterialIds(*node, scene.textureMap);
  }
  for (const auto& node : scene.nodes) {
    if (auto result = UploadNode(*node, kShaderId); result.err()) {
      return result;
    }
  }

  std::cout << "Scene uploaded to GPU: " << scene.path << '\n';
  return Result<void>::Ok();
}

}  // namespace Mgtt::Rendering
