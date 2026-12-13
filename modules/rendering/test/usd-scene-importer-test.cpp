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
#ifndef __EMSCRIPTEN__
#include <gl-test-fixture.h>
#include <gtest/gtest.h>
#include <scene-uploader.h>
#include <stb_image.h>
#include <usd-scene-importer.h>

#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <glm/glm.hpp>
#include <string>

namespace Mgtt::Rendering::Test {

namespace {

const ShaderPaths kPbrShaderPaths{"assets/shader/core/pbr.vert",
                                  "assets/shader/core/pbr.frag"};
constexpr const char* kCatPlane =
    "assets/scenes/texture-cat/texture-cat-plane.usda";
constexpr const char* kCatTexture =
    "assets/scenes/texture-cat/textures/texture-cat.jpg";

constexpr const char* kTriangleUsda = R"usda(#usda 1.0

def Mesh "Triangle"
{
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
    point3f[] points = [(0, 0, 0), (2, 0, 0), (0, 2, 0)]
}
)usda";

constexpr const char* kTriangleWithNormalsUsda = R"usda(#usda 1.0

def Mesh "Triangle"
{
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 2]
    point3f[] points = [(0, 0, 0), (2, 0, 0), (0, 2, 0)]
    normal3f[] normals = [(0, 0, 1), (0, 0, 1), (0, 0, 1)] (
        interpolation = "vertex"
    )
}
)usda";

/**
 * @brief Write a .usda file to the test output directory (below the working
 * directory, not the world-writable system temp dir) and return its path.
 */
std::string WriteUsda(const std::string& fileName, const std::string& content) {
  const auto kDir = std::filesystem::current_path() / "test-output" /
                    "usd-scene-importer-test";
  std::filesystem::create_directories(kDir);
  const auto kPath = kDir / fileName;
  std::ofstream(kPath) << content;
  return kPath.string();
}

}  // namespace

class UsdSceneImporterTest : public GlTestFixture {
 protected:
  void CompileShader() {
    const auto kResult = scene.shader.Compile(kPbrShaderPaths);
    ASSERT_TRUE(kResult.ok()) << kResult.error();
  }

  Scene scene;
  UsdSceneImporter importer;
  SceneUploader uploader;
};

TEST_F(UsdSceneImporterTest, LoadThenUploadTexturedPlane) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());

  // CPU parse: no GL ids allocated yet
  const auto kLoad = importer.Load(scene, kCatPlane);
  ASSERT_TRUE(kLoad.ok()) << kLoad.error();
  EXPECT_EQ(scene.path, kCatPlane);
  ASSERT_FALSE(scene.nodes.empty());
  EXPECT_FALSE(scene.textureMap.empty());

  const auto& mesh = scene.nodes[0]->mesh;
  ASSERT_NE(mesh, nullptr);
  EXPECT_FALSE(mesh->vertexPositionAttribs.empty());
  EXPECT_EQ(mesh->vertexNormalAttribs.size(),
            mesh->vertexPositionAttribs.size());
  EXPECT_EQ(mesh->vertexTextureAttribs.size(),
            mesh->vertexPositionAttribs.size());
  ASSERT_FALSE(mesh->meshPrimitives.empty());
  EXPECT_EQ(mesh->vao, 0u);

  // GPU upload
  const auto kUpload = uploader.Upload(scene);
  ASSERT_TRUE(kUpload.ok()) << kUpload.error();
  EXPECT_GT(mesh->vao, 0u);
  EXPECT_GT(mesh->pos, 0u);
  EXPECT_GT(mesh->normal, 0u);
  EXPECT_GT(mesh->tex, 0u);
  for (const auto& [key, texture] : scene.textureMap) {
    EXPECT_GT(texture.id, 0u) << key;
  }
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(UsdSceneImporterTest, TexturePixelsMatchSourceImage) {
  // Regression: Tydra converts 8-bit textures to float and only records
  // that on the buffer; reading them as bytes produced a garbage texture.
  ASSERT_TRUE(importer.Load(scene, kCatPlane).ok());
  ASSERT_EQ(scene.textureMap.size(), 1u);
  const Texture& texture = scene.textureMap.begin()->second;

  int width = 0;
  int height = 0;
  int channels = 0;
  stbi_uc* reference = stbi_load(kCatTexture, &width, &height, &channels, 0);
  ASSERT_NE(reference, nullptr) << kCatTexture;
  ASSERT_EQ(texture.width, width);
  ASSERT_EQ(texture.height, height);
  ASSERT_GE(texture.nrComponents, 3);

  // Compare RGB; the channel counts may differ (e.g. RGB vs RGBA).
  size_t mismatches = 0;
  const size_t kPixels = static_cast<size_t>(width) * height;
  const auto kStride = static_cast<size_t>(texture.nrComponents);
  for (size_t pixel = 0; pixel < kPixels; ++pixel) {
    for (size_t channel = 0; channel < 3; ++channel) {
      const int kExpected = reference[(pixel * channels) + channel];
      const int kActual = texture.pixels[(pixel * kStride) + channel];
      mismatches += std::abs(kExpected - kActual) > 2 ? 1 : 0;
    }
  }
  stbi_image_free(reference);
  EXPECT_EQ(mismatches, 0u);
}

TEST_F(UsdSceneImporterTest, LoadDoesNotNeedAShaderButUploadDoes) {
  const auto kLoad = importer.Load(scene, kCatPlane);
  ASSERT_TRUE(kLoad.ok()) << kLoad.error();
  EXPECT_TRUE(uploader.Upload(scene).err());
}

TEST_F(UsdSceneImporterTest, LoadMissingFileReturnsErr) {
  EXPECT_TRUE(importer.Load(scene, "assets/scenes/non-existent.usda").err());
}

TEST_F(UsdSceneImporterTest, LoadUnsupportedSuffixReturnsErr) {
  EXPECT_TRUE(importer.Load(scene, "scene.obj").err());
}

TEST_F(UsdSceneImporterTest, UntexturedMeshGetsDefaultAttributes) {
  const auto kResult =
      importer.Load(scene, WriteUsda("triangle.usda", kTriangleUsda));
  ASSERT_TRUE(kResult.ok()) << kResult.error();
  ASSERT_EQ(scene.nodes.size(), 1u);
  EXPECT_TRUE(scene.textureMap.empty());

  const auto& mesh = *scene.nodes[0]->mesh;
  EXPECT_EQ(mesh.vertexPositionAttribs.size(), 3u);
  EXPECT_EQ(mesh.vertexNormalAttribs.size(), 3u);
  EXPECT_EQ(mesh.vertexTextureAttribs.size(), 3u);
  EXPECT_EQ(mesh.indices.size(), 3u);
  EXPECT_FLOAT_EQ(scene.aabb.scale, 2.0f);
}

TEST_F(UsdSceneImporterTest, PerVertexNormalsAreCopied) {
  const auto kResult = importer.Load(
      scene, WriteUsda("triangle-normals.usda", kTriangleWithNormalsUsda));
  ASSERT_TRUE(kResult.ok()) << kResult.error();
  const auto& normals = scene.nodes[0]->mesh->vertexNormalAttribs;
  ASSERT_EQ(normals.size(), 3u);
  for (const auto& normal : normals) {
    EXPECT_EQ(normal, glm::vec3(0.0f, 0.0f, 1.0f));
  }
}

TEST_F(UsdSceneImporterTest, FaceIndexBeyondPointsReturnsErr) {
  constexpr const char* kBadIndexUsda = R"usda(#usda 1.0

def Mesh "Triangle"
{
    int[] faceVertexCounts = [3]
    int[] faceVertexIndices = [0, 1, 7]
    point3f[] points = [(0, 0, 0), (2, 0, 0), (0, 2, 0)]
}
)usda";
  const auto kResult =
      importer.Load(scene, WriteUsda("bad-index.usda", kBadIndexUsda));
  EXPECT_TRUE(kResult.err());
}

TEST_F(UsdSceneImporterTest, FailedLoadLeavesSceneUntouched) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  ASSERT_TRUE(importer.Load(scene, kCatPlane).ok());
  const uint32_t kShaderId = scene.shader.GetProgramId();
  const size_t kNodes = scene.nodes.size();

  EXPECT_TRUE(importer.Load(scene, "assets/scenes/non-existent.usda").err());

  EXPECT_EQ(scene.path, kCatPlane);
  EXPECT_EQ(scene.nodes.size(), kNodes);
  EXPECT_EQ(scene.shader.GetProgramId(), kShaderId);
}

TEST_F(UsdSceneImporterTest, ClearReleasesEverything) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  ASSERT_TRUE(importer.Load(scene, kCatPlane).ok());
  ASSERT_TRUE(uploader.Upload(scene).ok());

  importer.Clear(scene);

  EXPECT_TRUE(scene.path.empty());
  EXPECT_TRUE(scene.textureMap.empty());
  EXPECT_TRUE(scene.nodes.empty());
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
}

}  // namespace Mgtt::Rendering::Test

#endif  // __EMSCRIPTEN__
#endif  // MGTT_RENDERING_TEST
