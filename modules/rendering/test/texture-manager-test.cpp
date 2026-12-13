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
#include <texture-manager.h>

#include <filesystem>
#include <fstream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace Mgtt::Rendering::Test {

namespace {

const ShaderPaths kEq2CubeMapPaths{"assets/shader/core/eq2CubeMap.vert",
                                   "assets/shader/core/eq2CubeMap.frag"};
const ShaderPaths kBrdfLutPaths{"assets/shader/core/genBrdf.vert",
                                "assets/shader/core/genBrdf.frag"};
const ShaderPaths kEnvMapPaths{"assets/shader/core/envMap.vert",
                               "assets/shader/core/envMap.frag"};
const ShaderPaths kMissingPaths{"assets/shader/core/does-not-exist.vert",
                                "assets/shader/core/does-not-exist.frag"};

std::filesystem::path TestOutputDir() {
  const auto kDir =
      std::filesystem::current_path() / "test-output" / "texture-manager-test";
  std::filesystem::create_directories(kDir);
  return kDir;
}

/**
 * @brief Write a grey binary PPM (P6), which stb_image reads natively.
 */
std::string WritePpm(const std::string& fileName, int width, int height) {
  const auto kPath = TestOutputDir() / fileName;
  std::ofstream out(kPath, std::ios::binary);
  out << "P6\n" << width << ' ' << height << "\n255\n";
  const std::string kPixels(static_cast<size_t>(width) * height * 3, '\x80');
  out.write(kPixels.data(), static_cast<std::streamsize>(kPixels.size()));
  return kPath.string();
}

/**
 * @brief Write a 2x2 Radiance .hdr (flat RGBE, no RLE) with values above 1.0.
 */
std::string WriteRadianceHdr(const std::string& fileName) {
  const auto kPath = TestOutputDir() / fileName;
  std::ofstream out(kPath, std::ios::binary);
  out << "#?RADIANCE\nFORMAT=32-bit_rle_rgbe\n\n-Y 2 +X 2\n";
  // RGBE (128, 128, 128, 130) = 2.0 per channel: outside the 8-bit range.
  const unsigned char kPixel[4] = {128, 128, 128, 130};
  for (int i = 0; i < 4; ++i) {
    out.write(reinterpret_cast<const char*>(kPixel), sizeof(kPixel));
  }
  return kPath.string();
}

std::vector<std::string> WriteCubeFaces(const std::string& prefix, int size) {
  std::vector<std::string> faces;
  for (int i = 0; i < 6; ++i) {
    faces.push_back(
        WritePpm(prefix + "-" + std::to_string(i) + ".ppm", size, size));
  }
  return faces;
}

}  // namespace

class TextureManagerTest : public GlTestFixture {
 protected:
  /**
   * @brief Create a container with all IBL shaders compiled. Fails the
   * calling test (fatally) if creation fails.
   */
  static void CreateContainer(std::optional<RenderTexturesContainer>& out) {
    auto created = RenderTexturesContainer::Create(kEq2CubeMapPaths,
                                                   kBrdfLutPaths, kEnvMapPaths);
    ASSERT_TRUE(created.ok()) << created.error();
    out.emplace(std::move(created).value());
  }

  TextureManager textureManager;
};

// --- RenderTexturesContainer::Create
// -------------------------------------------

TEST_F(TextureManagerTest, CreateContainerCompilesAllShaders) {
  std::optional<RenderTexturesContainer> container;
  ASSERT_NO_FATAL_FAILURE(CreateContainer(container));

  EXPECT_GT(container->eq2CubeMapShader.GetProgramId(), 0u);
  EXPECT_GT(container->brdfLutShader.GetProgramId(), 0u);
  EXPECT_GT(container->envMapShader.GetProgramId(), 0u);
}

TEST_F(TextureManagerTest, CreateContainerNamesFailingShader) {
  auto eq2Failed = RenderTexturesContainer::Create(kMissingPaths, kBrdfLutPaths,
                                                   kEnvMapPaths);
  ASSERT_TRUE(eq2Failed.err());
  EXPECT_EQ(eq2Failed.error().rfind("eq2CubeMap shader:", 0), 0u)
      << eq2Failed.error();

  auto brdfFailed = RenderTexturesContainer::Create(
      kEq2CubeMapPaths, kMissingPaths, kEnvMapPaths);
  ASSERT_TRUE(brdfFailed.err());
  EXPECT_EQ(brdfFailed.error().rfind("brdfLut shader:", 0), 0u)
      << brdfFailed.error();

  auto envFailed = RenderTexturesContainer::Create(
      kEq2CubeMapPaths, kBrdfLutPaths, kMissingPaths);
  ASSERT_TRUE(envFailed.err());
  EXPECT_EQ(envFailed.error().rfind("envMap shader:", 0), 0u)
      << envFailed.error();
}

TEST_F(TextureManagerTest, DefaultContainerHasNoShaders) {
  const RenderTexturesContainer kContainer;
  EXPECT_EQ(kContainer.eq2CubeMapShader.GetProgramId(), 0u);
  EXPECT_EQ(kContainer.brdfLutShader.GetProgramId(), 0u);
  EXPECT_EQ(kContainer.envMapShader.GetProgramId(), 0u);
}

// --- Container ownership
// --------------------------------------------------------

TEST_F(TextureManagerTest, ClearContainerResetsIdsAndShaders) {
  std::optional<RenderTexturesContainer> container;
  ASSERT_NO_FATAL_FAILURE(CreateContainer(container));
  glGenFramebuffers(1, &container->fboId);

  textureManager.Clear(*container);

  EXPECT_EQ(container->cubeMapTextureId, 0u);
  EXPECT_EQ(container->brdfLutTextureId, 0u);
  EXPECT_EQ(container->hdrTextureId, 0u);
  EXPECT_EQ(container->fboId, 0u);
  EXPECT_EQ(container->rboId, 0u);
  EXPECT_EQ(container->eq2CubeMapShader.GetProgramId(), 0u);
  EXPECT_EQ(container->brdfLutShader.GetProgramId(), 0u);
  EXPECT_EQ(container->envMapShader.GetProgramId(), 0u);
}

TEST_F(TextureManagerTest, MoveConstructTransfersGlIds) {
  std::optional<RenderTexturesContainer> container;
  ASSERT_NO_FATAL_FAILURE(CreateContainer(container));
  glGenFramebuffers(1, &container->fboId);
  const uint32_t kFbo = container->fboId;
  const uint32_t kShader = container->brdfLutShader.GetProgramId();

  RenderTexturesContainer moved(std::move(*container));

  EXPECT_EQ(moved.fboId, kFbo);
  EXPECT_EQ(moved.brdfLutShader.GetProgramId(), kShader);
  EXPECT_EQ(container->fboId, 0u);  // NOLINT(bugprone-use-after-move)
  EXPECT_EQ(container->brdfLutShader.GetProgramId(), 0u);
}

TEST_F(TextureManagerTest, MoveAssignTransfersGlIds) {
  std::optional<RenderTexturesContainer> container;
  ASSERT_NO_FATAL_FAILURE(CreateContainer(container));
  glGenFramebuffers(1, &container->fboId);
  const uint32_t kFbo = container->fboId;

  RenderTexturesContainer other;
  other = std::move(*container);

  EXPECT_EQ(other.fboId, kFbo);
  EXPECT_EQ(container->fboId, 0u);  // NOLINT(bugprone-use-after-move)
}

// --- TextureManager
// -------------------------------------------------------------- NOTE: the
// tests below pin down current behaviour; they change with the TextureManager
// refactor (step 3).

TEST_F(TextureManagerTest, LoadFromHdrInvalidPathReturnsErr) {
  RenderTexturesContainer container;
  EXPECT_TRUE(
      textureManager.LoadFromHdr(container, "assets/texture/does-not-exist.hdr")
          .err());
}

TEST_F(TextureManagerTest, LoadFromHdrValidPathCreatesCubeMap) {
  std::optional<RenderTexturesContainer> container;
  ASSERT_NO_FATAL_FAILURE(CreateContainer(container));

  const auto kResult =
      textureManager.LoadFromHdr(*container, "assets/texture/surgery.jpg");
  ASSERT_TRUE(kResult.ok()) << kResult.error();
  EXPECT_GT(container->cubeMapTextureId, 0u);
}

TEST_F(TextureManagerTest, LoadingIblKeepsTheCallersViewport) {
  // Regression: the 128x128 render-to-texture viewport leaked to the caller.
  std::optional<RenderTexturesContainer> container;
  ASSERT_NO_FATAL_FAILURE(CreateContainer(container));
  glViewport(3, 5, 37, 21);

  ASSERT_TRUE(
      textureManager.LoadFromHdr(*container, "assets/texture/surgery.jpg")
          .ok());
  ASSERT_TRUE(textureManager.LoadBrdfLut(*container).ok());

  GLint viewport[4] = {};
  glGetIntegerv(GL_VIEWPORT, viewport);
  EXPECT_EQ(viewport[0], 3);
  EXPECT_EQ(viewport[1], 5);
  EXPECT_EQ(viewport[2], 37);
  EXPECT_EQ(viewport[3], 21);
}

TEST_F(TextureManagerTest, LoadBrdfLutWithoutShaderReturnsErr) {
  RenderTexturesContainer container;
  EXPECT_TRUE(textureManager.LoadBrdfLut(container).err());
}

TEST_F(TextureManagerTest, LoadBrdfLutCreatesTexture) {
  std::optional<RenderTexturesContainer> container;
  ASSERT_NO_FATAL_FAILURE(CreateContainer(container));
  glGenFramebuffers(1, &container->fboId);
  glGenRenderbuffers(1, &container->rboId);

  const auto kResult = textureManager.LoadBrdfLut(*container);
  ASSERT_TRUE(kResult.ok()) << kResult.error();
  EXPECT_GT(container->brdfLutTextureId, 0u);
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
}

// --- LoadFromEnvMap ---------------------------------------------------------

TEST_F(TextureManagerTest, LoadFromEnvMapCreatesCubeMap) {
  RenderTexturesContainer container;
  TextureManager manager;

  const auto kResult =
      manager.LoadFromEnvMap(container, WriteCubeFaces("face", 4));
  ASSERT_TRUE(kResult.ok()) << kResult.error();
  EXPECT_EQ(glIsTexture(container.cubeMapTextureId), GL_TRUE);
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
  manager.Clear(container);
}

TEST_F(TextureManagerTest, LoadFromEnvMapRequiresSixFaces) {
  RenderTexturesContainer container;
  TextureManager manager;

  auto faces = WriteCubeFaces("five", 4);
  faces.pop_back();
  EXPECT_TRUE(manager.LoadFromEnvMap(container, faces).err());
  EXPECT_EQ(container.cubeMapTextureId, 0u);
}

TEST_F(TextureManagerTest, LoadFromEnvMapRejectsNonSquareFace) {
  RenderTexturesContainer container;
  TextureManager manager;

  auto faces = WriteCubeFaces("square", 4);
  faces[3] = WritePpm("not-square.ppm", 4, 2);
  EXPECT_TRUE(manager.LoadFromEnvMap(container, faces).err());
  EXPECT_EQ(container.cubeMapTextureId, 0u);
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(TextureManagerTest, LoadFromEnvMapReportsMissingFace) {
  RenderTexturesContainer container;
  TextureManager manager;

  auto faces = WriteCubeFaces("missing", 4);
  faces[5] = "does-not-exist.ppm";
  const auto kResult = manager.LoadFromEnvMap(container, faces);
  ASSERT_TRUE(kResult.err());
  EXPECT_NE(kResult.error().find("does-not-exist.ppm"), std::string::npos)
      << kResult.error();
}

TEST_F(TextureManagerTest, FailedLoadKeepsPreviousCubeMap) {
  RenderTexturesContainer container;
  TextureManager manager;
  ASSERT_TRUE(
      manager.LoadFromEnvMap(container, WriteCubeFaces("keep", 4)).ok());
  const auto kCubeMap = container.cubeMapTextureId;

  EXPECT_TRUE(manager.LoadFromEnvMap(container, {"a", "b"}).err());
  EXPECT_EQ(container.cubeMapTextureId, kCubeMap);
  EXPECT_EQ(glIsTexture(kCubeMap), GL_TRUE);
  manager.Clear(container);
}

// --- LoadFromHdr
// --------------------------------------------------------------

TEST_F(TextureManagerTest, LoadFromHdrAcceptsRadianceHdr) {
  RenderTexturesContainer container;
  TextureManager manager;
  const auto kCompiled = container.eq2CubeMapShader.Compile(
      {"assets/shader/core/eq2CubeMap.vert",
       "assets/shader/core/eq2CubeMap.frag"});
  ASSERT_TRUE(kCompiled.ok()) << kCompiled.error();

  const auto kResult =
      manager.LoadFromHdr(container, WriteRadianceHdr("sky.hdr"));
  ASSERT_TRUE(kResult.ok()) << kResult.error();
  EXPECT_EQ(glIsTexture(container.cubeMapTextureId), GL_TRUE);
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
  manager.Clear(container);
}

TEST_F(TextureManagerTest, LoadFromHdrReplacesPreviousCubeMap) {
  RenderTexturesContainer container;
  TextureManager manager;
  ASSERT_TRUE(container.eq2CubeMapShader
                  .Compile({"assets/shader/core/eq2CubeMap.vert",
                            "assets/shader/core/eq2CubeMap.frag"})
                  .ok());
  ASSERT_TRUE(
      manager.LoadFromHdr(container, WriteRadianceHdr("first.hdr")).ok());
  const auto kFirst = container.cubeMapTextureId;

  ASSERT_TRUE(
      manager.LoadFromHdr(container, WriteRadianceHdr("second.hdr")).ok());
  EXPECT_NE(container.cubeMapTextureId, kFirst);
  EXPECT_EQ(glIsTexture(kFirst), GL_FALSE);  // old cube map released
  manager.Clear(container);
}

}  // namespace Mgtt::Rendering::Test
#endif
