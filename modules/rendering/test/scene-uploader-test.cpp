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

#ifdef MGTT_RENDERING_TEST
#include <gl-test-fixture.h>
#include <gtest/gtest.h>
#include <scene-uploader.h>

#include <cstddef>
#include <glm/glm.hpp>
#include <memory>
#include <string>
#include <utility>

namespace Mgtt::Rendering::Test {

namespace {

const ShaderPaths kPbrShaderPaths{"assets/shader/core/pbr.vert",
                                  "assets/shader/core/pbr.frag"};

/**
 * @brief Triangle with positions and indices only; tests add the rest.
 */
std::shared_ptr<Mesh> MakeTriangleMesh() {
  auto mesh = std::make_shared<Mesh>();
  mesh->name = "triangle";
  mesh->vertexPositionAttribs = {glm::vec3(0.0f), glm::vec3(1.0f, 0.0f, 0.0f),
                                 glm::vec3(0.0f, 1.0f, 0.0f)};
  mesh->indices = {0, 1, 2};
  return mesh;
}

std::shared_ptr<Node> MakeNode(std::shared_ptr<Mesh> mesh) {
  auto node = std::make_shared<Node>();
  node->mesh = std::move(mesh);
  return node;
}

}  // namespace

class SceneUploaderTest : public GlTestFixture {
 protected:
  void CompileShader() {
    const auto kResult = scene.shader.Compile(kPbrShaderPaths);
    ASSERT_TRUE(kResult.ok()) << kResult.error();
  }

  void AddTexture(const std::string& key, int components, size_t pixelBytes,
                  int width = 2, int height = 2) {
    Texture texture;
    texture.path = key;
    texture.width = width;
    texture.height = height;
    texture.nrComponents = components;
    texture.pixels.assign(pixelBytes, 255);
    scene.textureMap.insert_or_assign(key, std::move(texture));
  }

  Scene scene;
  SceneUploader uploader;
};

// --- Textures ---------------------------------------------------------------

TEST_F(SceneUploaderTest, UploadsTexturesOfEveryChannelCount) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  for (int components = 1; components <= 4; ++components) {
    AddTexture("texture-" + std::to_string(components), components,
               static_cast<size_t>(4 * components));
  }

  const auto kResult = uploader.Upload(scene);
  ASSERT_TRUE(kResult.ok()) << kResult.error();
  for (const auto& [key, texture] : scene.textureMap) {
    EXPECT_GT(texture.id, 0u) << key;
    EXPECT_TRUE(texture.pixels.empty()) << key;  // CPU copy released
  }
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(SceneUploaderTest, RejectsUnsupportedChannelCount) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  AddTexture("five-channels", 5, 20);
  EXPECT_TRUE(uploader.Upload(scene).err());
}

TEST_F(SceneUploaderTest, RejectsTextureWithTooLittleData) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  AddTexture("truncated", 4, 3);  // 2x2 RGBA needs 16 bytes
  EXPECT_TRUE(uploader.Upload(scene).err());
}

TEST_F(SceneUploaderTest, RejectsTextureWithZeroWidth) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  AddTexture("zero-width", 4, 16, 0, 2);
  EXPECT_TRUE(uploader.Upload(scene).err());
}

// --- Meshes -----------------------------------------------------------------

TEST_F(SceneUploaderTest, MeshWithPositionsOnlyUploads) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  auto mesh = MakeTriangleMesh();
  mesh->indices.clear();
  scene.nodes.push_back(MakeNode(mesh));

  const auto kResult = uploader.Upload(scene);
  ASSERT_TRUE(kResult.ok()) << kResult.error();
  EXPECT_GT(mesh->vao, 0u);
  EXPECT_GT(mesh->pos, 0u);
  EXPECT_EQ(mesh->ebo, 0u);     // no indices
  EXPECT_EQ(mesh->normal, 0u);  // no normals
  EXPECT_EQ(mesh->tex, 0u);     // no texture coordinates
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(SceneUploaderTest, RejectsMeshWithoutPositions) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  scene.nodes.push_back(MakeNode(std::make_shared<Mesh>()));
  EXPECT_TRUE(uploader.Upload(scene).err());
}

TEST_F(SceneUploaderTest, RejectsMeshWithMismatchedNormalCount) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  auto mesh = MakeTriangleMesh();
  mesh->vertexNormalAttribs = {glm::vec3(0.0f, 0.0f, 1.0f)};  // 1 instead of 3
  scene.nodes.push_back(MakeNode(mesh));
  EXPECT_TRUE(uploader.Upload(scene).err());
}

TEST_F(SceneUploaderTest, RejectsSecondUploadOfSameMesh) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  AddTexture("albedo", 4, 16);
  scene.nodes.push_back(MakeNode(MakeTriangleMesh()));
  ASSERT_TRUE(uploader.Upload(scene).ok());

  // Textures are skipped (pixels already released), the mesh is rejected.
  EXPECT_TRUE(uploader.Upload(scene).err());
}

// --- Node tree & materials --------------------------------------------------

TEST_F(SceneUploaderTest, UploadsChildNodesAndPatchesMaterialTextureIds) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  AddTexture("albedo", 4, 16);

  auto mesh = MakeTriangleMesh();
  MeshPrimitive primitive;
  primitive.pbrMaterial.baseColorTexture = BaseColorTexture(
      scene.textureMap.at("albedo").Reference(), glm::vec4(1.0f));
  Texture missing;
  missing.path = "not-in-texture-map";
  primitive.pbrMaterial.normalTexture = NormalTexture(std::move(missing), 1.0f);
  mesh->meshPrimitives.push_back(std::move(primitive));

  auto root = std::make_shared<Node>();  // no mesh of its own
  root->children.push_back(MakeNode(mesh));
  scene.nodes.push_back(root);

  const auto kResult = uploader.Upload(scene);
  ASSERT_TRUE(kResult.ok()) << kResult.error();
  EXPECT_GT(mesh->vao, 0u);
  const auto& material = mesh->meshPrimitives[0].pbrMaterial;
  EXPECT_EQ(material.baseColorTexture.id, scene.textureMap.at("albedo").id);
  EXPECT_EQ(material.normalTexture.id, 0u);    // path not in the map
  EXPECT_EQ(material.emissiveTexture.id, 0u);  // no path at all
}

TEST_F(SceneUploaderTest, ErrorInChildMeshIsReported) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  auto root = std::make_shared<Node>();
  root->children.push_back(MakeNode(std::make_shared<Mesh>()));
  scene.nodes.push_back(root);
  EXPECT_TRUE(uploader.Upload(scene).err());
}

}  // namespace Mgtt::Rendering::Test
#endif
