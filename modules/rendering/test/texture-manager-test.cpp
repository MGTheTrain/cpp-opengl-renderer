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
}

TEST_F(TextureManagerTest, LoadFromEnvMapIsStillAStub) {
  // TODO(step 3): LoadFromEnvMap is not implemented and returns Ok without
  // loading anything; it should return Err until it is.
  RenderTexturesContainer container;
  const std::vector<std::string> kPaths(6, "assets/texture/surgery.jpg");
  EXPECT_TRUE(textureManager.LoadFromEnvMap(container, kPaths).ok());
  EXPECT_EQ(container.cubeMapTextureId, 0u);
}

}  // namespace Mgtt::Rendering::Test
#endif
