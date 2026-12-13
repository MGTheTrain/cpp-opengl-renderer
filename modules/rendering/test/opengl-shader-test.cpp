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
#include <opengl-shader.h>

#include <filesystem>
#include <fstream>
#include <glm/glm.hpp>
#include <string>
#include <utility>

namespace Mgtt::Rendering::Test {

namespace {

const ShaderPaths kValidPaths{"assets/shader/core/coordinate.vert",
                              "assets/shader/core/coordinate.frag"};
const ShaderPaths kMissingPaths{"assets/shader/core/does-not-exist.vert",
                                "assets/shader/core/does-not-exist.frag"};

/**
 * @brief Write shader source to a file in the test output directory (below the
 * working directory, not the world-writable system temp dir) and return its
 * path.
 */
std::string WriteTempShader(const std::string& fileName,
                            const std::string& source) {
  const auto kDir =
      std::filesystem::current_path() / "test-output" / "opengl-shader-test";
  std::filesystem::create_directories(kDir);
  const auto kPath = kDir / fileName;
  std::ofstream(kPath) << source;
  return kPath.string();
}

bool HasSubstr(const std::string& text, const std::string& part) {
  return text.find(part) != std::string::npos;
}

}  // namespace

class OpenGlShaderTest : public GlTestFixture {};

// --- Create -----------------------------------------------------------------

TEST_F(OpenGlShaderTest, DefaultConstructedIsEmpty) {
  const OpenGlShader kShader;
  EXPECT_EQ(kShader.GetProgramId(), 0u);
}

TEST_F(OpenGlShaderTest, CreateWithValidPathsCompiles) {
  auto created = OpenGlShader::Create(kValidPaths);
  ASSERT_TRUE(created.ok()) << created.error();
  EXPECT_GT(created.value().GetProgramId(), 0u);
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(OpenGlShaderTest, CreateWithMissingFileNamesTheFile) {
  auto created = OpenGlShader::Create(kMissingPaths);
  ASSERT_TRUE(created.err());
  EXPECT_TRUE(HasSubstr(created.error(), "does-not-exist.vert"))
      << created.error();
}

TEST_F(OpenGlShaderTest, CreateWithEmptyPathsReturnsErr) {
  EXPECT_TRUE(OpenGlShader::Create({"", kValidPaths.second}).err());
  EXPECT_TRUE(OpenGlShader::Create({kValidPaths.first, ""}).err());
}

TEST_F(OpenGlShaderTest, CreateWithEmptyFileReturnsErr) {
  const std::string kEmpty = WriteTempShader("empty.vert", "");
  auto created = OpenGlShader::Create({kEmpty, kValidPaths.second});
  ASSERT_TRUE(created.err());
  EXPECT_TRUE(HasSubstr(created.error(), "empty")) << created.error();
}

TEST_F(OpenGlShaderTest, CreateWithSyntaxErrorReportsStageAndFile) {
  const std::string kBroken = WriteTempShader(
      "broken.vert", "#version 330 core\nvoid main() { not valid glsl }\n");
  auto created = OpenGlShader::Create({kBroken, kValidPaths.second});
  ASSERT_TRUE(created.err());
  EXPECT_TRUE(HasSubstr(created.error(), "Vertex shader compilation failed"))
      << created.error();
  EXPECT_TRUE(HasSubstr(created.error(), kBroken)) << created.error();
}

TEST_F(OpenGlShaderTest, CreateWithLinkErrorReturnsErr) {
  // Compiles, but a stage without main() can never link.
  const std::string kNoMain = WriteTempShader(
      "no-main.frag",
      "#version 330 core\nout vec4 color;\nvoid notMain() { color = "
      "vec4(1.0); }\n");
  auto created = OpenGlShader::Create({kValidPaths.first, kNoMain});
  ASSERT_TRUE(created.err());
  EXPECT_TRUE(HasSubstr(created.error(), kNoMain)) << created.error();
}

// --- Compile (recompile / hot reload)
// -----------------------------------------

TEST_F(OpenGlShaderTest, FailedRecompileKeepsPreviousProgram) {
  auto created = OpenGlShader::Create(kValidPaths);
  ASSERT_TRUE(created.ok()) << created.error();
  OpenGlShader shader = std::move(created).value();
  const uint32_t kId = shader.GetProgramId();

  EXPECT_TRUE(shader.Compile(kMissingPaths).err());
  EXPECT_EQ(shader.GetProgramId(), kId);
  EXPECT_EQ(glIsProgram(kId), GL_TRUE);
}

TEST_F(OpenGlShaderTest, SuccessfulRecompileReplacesProgram) {
  auto created = OpenGlShader::Create(kValidPaths);
  ASSERT_TRUE(created.ok()) << created.error();
  OpenGlShader shader = std::move(created).value();
  const uint32_t kOldId = shader.GetProgramId();

  ASSERT_TRUE(shader.Compile(kValidPaths).ok());
  EXPECT_GT(shader.GetProgramId(), 0u);
  EXPECT_EQ(glIsProgram(kOldId), GL_FALSE);  // old program was deleted
}

// --- Use & uniforms
// -----------------------------------------------------------

TEST_F(OpenGlShaderTest, UseOnEmptyShaderReturnsErr) {
  const OpenGlShader kShader;
  EXPECT_TRUE(kShader.Use().err());
}

TEST_F(OpenGlShaderTest, UseBindsProgram) {
  auto created = OpenGlShader::Create(kValidPaths);
  ASSERT_TRUE(created.ok()) << created.error();

  ASSERT_TRUE(created.value().Use().ok());
  GLint current = 0;
  glGetIntegerv(GL_CURRENT_PROGRAM, &current);
  EXPECT_EQ(static_cast<uint32_t>(current), created.value().GetProgramId());
  glUseProgram(0);
}

TEST_F(OpenGlShaderTest, SetUniformsRaiseNoGlError) {
  auto created = OpenGlShader::Create(kValidPaths);
  ASSERT_TRUE(created.ok()) << created.error();
  const OpenGlShader& shader = created.value();
  ASSERT_TRUE(shader.Use().ok());

  // Unknown names resolve to location -1, which GL silently ignores.
  shader.SetBool("unused", true);
  shader.SetInt("textureMap", 0);
  shader.SetFloat("unused", 1.0f);
  shader.SetVec2("unused", glm::vec2(1.0f));
  shader.SetVec2("unused", 1.0f, 2.0f);
  shader.SetVec3("unused", glm::vec3(1.0f));
  shader.SetVec3("unused", 1.0f, 2.0f, 3.0f);
  shader.SetVec4("unused", glm::vec4(1.0f));
  shader.SetVec4("unused", 1.0f, 2.0f, 3.0f, 4.0f);
  shader.SetMat2("unused", glm::mat2(1.0f));
  shader.SetMat3("unused", glm::mat3(1.0f));
  shader.SetMat4("mvp", glm::mat4(1.0f));

  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
  glUseProgram(0);
}

// --- Clear & ownership
// --------------------------------------------------------

TEST_F(OpenGlShaderTest, ClearDeletesProgramAndIsIdempotent) {
  auto created = OpenGlShader::Create(kValidPaths);
  ASSERT_TRUE(created.ok()) << created.error();
  OpenGlShader shader = std::move(created).value();
  const uint32_t kId = shader.GetProgramId();

  shader.Clear();
  EXPECT_EQ(shader.GetProgramId(), 0u);
  EXPECT_EQ(glIsProgram(kId), GL_FALSE);

  shader.Clear();  // second Clear is a no-op
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(OpenGlShaderTest, MoveConstructTransfersProgram) {
  auto created = OpenGlShader::Create(kValidPaths);
  ASSERT_TRUE(created.ok()) << created.error();
  OpenGlShader source = std::move(created).value();
  const uint32_t kId = source.GetProgramId();

  OpenGlShader moved(std::move(source));
  EXPECT_EQ(moved.GetProgramId(), kId);
  EXPECT_EQ(source.GetProgramId(), 0u);  // NOLINT(bugprone-use-after-move)
}

TEST_F(OpenGlShaderTest, MoveAssignReleasesPreviousProgram) {
  auto first = OpenGlShader::Create(kValidPaths);
  auto second = OpenGlShader::Create(kValidPaths);
  ASSERT_TRUE(first.ok()) << first.error();
  ASSERT_TRUE(second.ok()) << second.error();
  OpenGlShader target = std::move(first).value();
  OpenGlShader source = std::move(second).value();
  const uint32_t kTargetOldId = target.GetProgramId();
  const uint32_t kSourceId = source.GetProgramId();

  target = std::move(source);
  EXPECT_EQ(target.GetProgramId(), kSourceId);
  EXPECT_EQ(source.GetProgramId(), 0u);  // NOLINT(bugprone-use-after-move)
  EXPECT_EQ(glIsProgram(kTargetOldId), GL_FALSE);
}

TEST_F(OpenGlShaderTest, SelfMoveAssignKeepsProgram) {
  auto created = OpenGlShader::Create(kValidPaths);
  ASSERT_TRUE(created.ok()) << created.error();
  OpenGlShader shader = std::move(created).value();
  const uint32_t kId = shader.GetProgramId();

  OpenGlShader& alias = shader;
  shader = std::move(alias);
  EXPECT_EQ(shader.GetProgramId(), kId);
  EXPECT_EQ(glIsProgram(kId), GL_TRUE);
}

}  // namespace Mgtt::Rendering::Test
#endif
