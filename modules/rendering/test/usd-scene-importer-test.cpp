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
#include <usd-scene-importer.h>

#include <string>

namespace Mgtt::Rendering::Test {

namespace {

const ShaderPaths kPbrShaderPaths{"assets/shader/core/pbr.vert",
                                  "assets/shader/core/pbr.frag"};
constexpr const char* kCatPlane =
    "assets/scenes/texture-cat/texture-cat-plane.usda";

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
