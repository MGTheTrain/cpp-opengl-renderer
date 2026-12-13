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

#include <texture-manager.h>

#include <array>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

namespace Mgtt::Rendering {

namespace {

using Mgtt::Common::Result;

constexpr GLsizei kCaptureSize = 128;
constexpr size_t kCubeFaces = 6;

/**
 * @brief Restores the caller's viewport on scope exit. The render-to-texture
 * passes below set a 128x128 viewport, which must not leak to the caller.
 */
class ScopedViewport {
 public:
  ScopedViewport() noexcept { glGetIntegerv(GL_VIEWPORT, saved_); }
  ~ScopedViewport() { glViewport(saved_[0], saved_[1], saved_[2], saved_[3]); }

  ScopedViewport(const ScopedViewport&) = delete;
  ScopedViewport& operator=(const ScopedViewport&) = delete;
  ScopedViewport(ScopedViewport&&) = delete;
  ScopedViewport& operator=(ScopedViewport&&) = delete;

 private:
  GLint saved_[4]{};
};

/**
 * @brief Rows of RGB images are not 4-byte aligned in general; upload them
 * with alignment 1 and restore the GL default on scope exit.
 */
class ScopedUnpackAlignment {
 public:
  ScopedUnpackAlignment() noexcept { glPixelStorei(GL_UNPACK_ALIGNMENT, 1); }
  ~ScopedUnpackAlignment() { glPixelStorei(GL_UNPACK_ALIGNMENT, 4); }

  ScopedUnpackAlignment(const ScopedUnpackAlignment&) = delete;
  ScopedUnpackAlignment& operator=(const ScopedUnpackAlignment&) = delete;
  ScopedUnpackAlignment(ScopedUnpackAlignment&&) = delete;
  ScopedUnpackAlignment& operator=(ScopedUnpackAlignment&&) = delete;
};

std::string StbError() {
  const char* reason = stbi_failure_reason();
  return reason != nullptr ? reason : "unknown error";
}

void SetCubeMapParameters() {
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_WRAP_R, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_CUBE_MAP, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
}

// Install `cubeMap` as the container's cube map, releasing the previous one.
void ReplaceCubeMap(RenderTexturesContainer& container, GLuint cubeMap) {
  if (container.cubeMapTextureId != 0) {
    glDeleteTextures(1, &container.cubeMapTextureId);
  }
  container.cubeMapTextureId = cubeMap;
}

// Create the shared capture FBO + depth RBO if needed and bind the FBO. The
// renderbuffer is always bound and sized: ids may come from the caller via
// glGen* only, which does not create the object until its first bind.
void BindCaptureFramebuffer(RenderTexturesContainer& container) {
  if (container.fboId == 0) {
    glGenFramebuffers(1, &container.fboId);
  }
  if (container.rboId == 0) {
    glGenRenderbuffers(1, &container.rboId);
  }
  glBindRenderbuffer(GL_RENDERBUFFER, container.rboId);
  glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, kCaptureSize,
                        kCaptureSize);
  glBindFramebuffer(GL_FRAMEBUFFER, container.fboId);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                            GL_RENDERBUFFER, container.rboId);
}

// Draw a unit cube with `program`'s inVertexPosition attribute. The VAO/VBO
// are created once; the attribute is (re)bound for the given program.
Result<void> DrawCube(RenderTexturesContainer& container, GLuint program) {
  const GLint kPosLoc = glGetAttribLocation(program, "inVertexPosition");
  if (kPosLoc < 0) {
    return Result<void>::Err("Cube shader has no inVertexPosition attribute");
  }

  if (container.cubeVao == 0) {
    static constexpr float kVertices[] = {
        -1.f, 1.f,  -1.f, -1.f, -1.f, -1.f, 1.f,  -1.f, -1.f,
        1.f,  -1.f, -1.f, 1.f,  1.f,  -1.f, -1.f, 1.f,  -1.f,

        -1.f, -1.f, 1.f,  -1.f, -1.f, -1.f, -1.f, 1.f,  -1.f,
        -1.f, 1.f,  -1.f, -1.f, 1.f,  1.f,  -1.f, -1.f, 1.f,

        1.f,  -1.f, -1.f, 1.f,  -1.f, 1.f,  1.f,  1.f,  1.f,
        1.f,  1.f,  1.f,  1.f,  1.f,  -1.f, 1.f,  -1.f, -1.f,

        -1.f, -1.f, 1.f,  -1.f, 1.f,  1.f,  1.f,  1.f,  1.f,
        1.f,  1.f,  1.f,  1.f,  -1.f, 1.f,  -1.f, -1.f, 1.f,

        -1.f, 1.f,  -1.f, 1.f,  1.f,  -1.f, 1.f,  1.f,  1.f,
        1.f,  1.f,  1.f,  -1.f, 1.f,  1.f,  -1.f, 1.f,  -1.f,

        -1.f, -1.f, -1.f, -1.f, -1.f, 1.f,  1.f,  -1.f, -1.f,
        1.f,  -1.f, -1.f, -1.f, -1.f, 1.f,  1.f,  -1.f, 1.f,
    };
    glGenVertexArrays(1, &container.cubeVao);
    glGenBuffers(1, &container.cubeVbo);
    glBindVertexArray(container.cubeVao);
    glBindBuffer(GL_ARRAY_BUFFER, container.cubeVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kVertices), kVertices, GL_STATIC_DRAW);
  }

  glBindVertexArray(container.cubeVao);
  glBindBuffer(GL_ARRAY_BUFFER, container.cubeVbo);
  const auto kIndex = static_cast<GLuint>(kPosLoc);
  glEnableVertexAttribArray(kIndex);
  glVertexAttribPointer(kIndex, 3, GL_FLOAT, GL_FALSE, 3 * sizeof(float),
                        nullptr);
  glDrawArrays(GL_TRIANGLES, 0, 36);
  glBindVertexArray(0);
  return Result<void>::Ok();
}

// Draw a full-screen quad with `program`'s position (required) and texture
// coordinate (optional) attributes. The VAO/VBO are created once.
Result<void> DrawQuad(RenderTexturesContainer& container, GLuint program) {
  const GLint kPosLoc = glGetAttribLocation(program, "inVertexPosition");
  const GLint kTexLoc =
      glGetAttribLocation(program, "inVertexTextureCoordinates");
  if (kPosLoc < 0) {
    return Result<void>::Err("Quad shader has no inVertexPosition attribute");
  }

  if (container.quadVao == 0) {
    static constexpr float kVertices[] = {
        -1.f, 1.f, 0.f, 0.f, 1.f, -1.f, -1.f, 0.f, 0.f, 0.f,
        1.f,  1.f, 0.f, 1.f, 1.f, 1.f,  -1.f, 0.f, 1.f, 0.f,
    };
    glGenVertexArrays(1, &container.quadVao);
    glGenBuffers(1, &container.quadVbo);
    glBindVertexArray(container.quadVao);
    glBindBuffer(GL_ARRAY_BUFFER, container.quadVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(kVertices), kVertices, GL_STATIC_DRAW);
  }

  glBindVertexArray(container.quadVao);
  glBindBuffer(GL_ARRAY_BUFFER, container.quadVbo);
  const auto kPosIndex = static_cast<GLuint>(kPosLoc);
  glEnableVertexAttribArray(kPosIndex);
  glVertexAttribPointer(kPosIndex, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
                        nullptr);
  if (kTexLoc >= 0) {
    const auto kTexIndex = static_cast<GLuint>(kTexLoc);
    glEnableVertexAttribArray(kTexIndex);
    glVertexAttribPointer(kTexIndex, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float),
                          // NOLINTNEXTLINE(performance-no-int-to-ptr)
                          reinterpret_cast<void*>(3 * sizeof(float)));
  }
  glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
  glBindVertexArray(0);
  return Result<void>::Ok();
}

std::array<glm::mat4, kCubeFaces> CaptureViews() {
  const glm::vec3 kEye(0.f);
  return {
      glm::lookAt(kEye, glm::vec3(1.f, 0.f, 0.f), glm::vec3(0.f, -1.f, 0.f)),
      glm::lookAt(kEye, glm::vec3(-1.f, 0.f, 0.f), glm::vec3(0.f, -1.f, 0.f)),
      glm::lookAt(kEye, glm::vec3(0.f, 1.f, 0.f), glm::vec3(0.f, 0.f, 1.f)),
      glm::lookAt(kEye, glm::vec3(0.f, -1.f, 0.f), glm::vec3(0.f, 0.f, -1.f)),
      glm::lookAt(kEye, glm::vec3(0.f, 0.f, 1.f), glm::vec3(0.f, -1.f, 0.f)),
      glm::lookAt(kEye, glm::vec3(0.f, 0.f, -1.f), glm::vec3(0.f, -1.f, 0.f)),
  };
}

}  // namespace

Result<void> TextureManager::LoadFromEnvMap(
    RenderTexturesContainer& container,
    const std::vector<std::string>& texturePaths) {
  if (texturePaths.size() != kCubeFaces) {
    return Result<void>::Err(
        "Cube map needs 6 faces (+X, -X, +Y, -Y, +Z, -Z), got " +
        std::to_string(texturePaths.size()));
  }

  GLuint cubeMap = 0;
  glGenTextures(1, &cubeMap);
  glBindTexture(GL_TEXTURE_CUBE_MAP, cubeMap);

  std::string error;
  int faceSize = 0;
  {
    const ScopedUnpackAlignment kUnpack;
    for (size_t face = 0; face < kCubeFaces && error.empty(); ++face) {
      const std::string& kPath = texturePaths[face];
      int width = 0;
      int height = 0;
      int components = 0;
      // Force RGB so the upload format is always known.
      stbi_uc* pixels =
          stbi_load(kPath.c_str(), &width, &height, &components, 3);
      if (pixels == nullptr) {
        error = "Failed to load cube map face " + kPath + ": " + StbError();
        break;
      }
      if (width != height || (face > 0 && width != faceSize)) {
        error = "Cube map faces must be square and equally sized: " + kPath;
      } else {
        faceSize = width;
        glTexImage2D(static_cast<GLenum>(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face),
                     0, GL_RGB8, width, height, 0, GL_RGB, GL_UNSIGNED_BYTE,
                     pixels);
      }
      stbi_image_free(pixels);
    }
  }

  if (!error.empty()) {
    glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
    glDeleteTextures(1, &cubeMap);
    return Result<void>::Err(error);
  }
  SetCubeMapParameters();
  glBindTexture(GL_TEXTURE_CUBE_MAP, 0);
  ReplaceCubeMap(container, cubeMap);

  for (const auto& path : texturePaths) {
    Texture texture;
    texture.path = path;
    texture.width = faceSize;
    texture.height = faceSize;
    texture.nrComponents = 3;
    container.textures.push_back(std::move(texture));
  }
  std::cout << "Allocated cube map from " << kCubeFaces << " faces\n";
  return Result<void>::Ok();
}

Result<void> TextureManager::LoadFromHdr(RenderTexturesContainer& container,
                                         std::string_view texturePath) {
  const GLuint kProgram = container.eq2CubeMapShader.GetProgramId();
  if (kProgram == 0) {
    return Result<void>::Err(
        "eq2CubeMapShader program missing — compile it before LoadFromHdr");
  }

  const std::string kPath(texturePath);
  // Radiance .hdr keeps its dynamic range as float; LDR images stay 8-bit,
  // as before (stbi_loadf would also re-linearize them with gamma 2.2).
  const bool kIsHdr = stbi_is_hdr(kPath.c_str()) != 0;
  const GLint kSourceInternalFormat = kIsHdr ? GL_RGB16F : GL_RGB8;
  // RGBA16F rather than RGB16F: renderable on desktop GL and on WebGL2 with
  // EXT_color_buffer_float.
  const GLint kCubeInternalFormat = kIsHdr ? GL_RGBA16F : GL_RGB8;
  const GLenum kCubePixelFormat = kIsHdr ? GL_RGBA : GL_RGB;
  const GLenum kType = kIsHdr ? GL_FLOAT : GL_UNSIGNED_BYTE;

  int width = 0;
  int height = 0;
  int components = 0;
  void* pixels = kIsHdr ? static_cast<void*>(stbi_loadf(
                              kPath.c_str(), &width, &height, &components, 3))
                        : static_cast<void*>(stbi_load(
                              kPath.c_str(), &width, &height, &components, 3));
  if (pixels == nullptr) {
    return Result<void>::Err("Failed to load environment map " + kPath + ": " +
                             StbError());
  }

  // Source texture: only needed for the conversion below.
  GLuint source = 0;
  glGenTextures(1, &source);
  glBindTexture(GL_TEXTURE_2D, source);
  {
    const ScopedUnpackAlignment kUnpack;
    glTexImage2D(GL_TEXTURE_2D, 0, kSourceInternalFormat, width, height, 0,
                 GL_RGB, kType, pixels);
  }
  stbi_image_free(pixels);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

  GLuint cubeMap = 0;
  glGenTextures(1, &cubeMap);
  glBindTexture(GL_TEXTURE_CUBE_MAP, cubeMap);
  for (size_t face = 0; face < kCubeFaces; ++face) {
    glTexImage2D(static_cast<GLenum>(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face), 0,
                 kCubeInternalFormat, kCaptureSize, kCaptureSize, 0,
                 kCubePixelFormat, kType, nullptr);
  }
  SetCubeMapParameters();

  const glm::mat4 kCaptureProjection =
      glm::perspective(glm::radians(90.0f), 1.0f, 0.1f, 10.0f);
  const auto kCaptureViews = CaptureViews();

  std::string error;
  {
    const ScopedViewport kRestoreViewport;
    BindCaptureFramebuffer(container);
    glUseProgram(kProgram);
    glUniform1i(glGetUniformLocation(kProgram, "equirectangularMap"), 0);
    glUniformMatrix4fv(glGetUniformLocation(kProgram, "projection"), 1,
                       GL_FALSE, &kCaptureProjection[0][0]);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, source);
    glViewport(0, 0, kCaptureSize, kCaptureSize);

    for (size_t face = 0; face < kCubeFaces; ++face) {
      glUniformMatrix4fv(glGetUniformLocation(kProgram, "view"), 1, GL_FALSE,
                         &kCaptureViews[face][0][0]);
      glFramebufferTexture2D(
          GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
          static_cast<GLenum>(GL_TEXTURE_CUBE_MAP_POSITIVE_X + face), cubeMap,
          0);
      if (face == 0 &&
          glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
        error = "Framebuffer incomplete while converting " + kPath;
        break;
      }
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
      if (auto drawn = DrawCube(container, kProgram); drawn.err()) {
        error = drawn.error();
        break;
      }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
  }
  glDeleteTextures(1, &source);

  if (!error.empty()) {
    glDeleteTextures(1, &cubeMap);
    return Result<void>::Err(error);
  }
  ReplaceCubeMap(container, cubeMap);

  Texture texture;
  texture.path = kPath;
  texture.width = width;
  texture.height = height;
  texture.nrComponents = 3;
  container.textures.push_back(std::move(texture));

  std::cout << "Allocated env map from " << (kIsHdr ? "HDR " : "LDR ") << kPath
            << '\n';
  return Result<void>::Ok();
}

Result<void> TextureManager::LoadBrdfLut(RenderTexturesContainer& container) {
  const GLuint kProgram = container.brdfLutShader.GetProgramId();
  if (kProgram == 0) {
    return Result<void>::Err(
        "brdfLutShader program missing — compile it before LoadBrdfLut");
  }
  if (container.brdfLutTextureId != 0) {
    std::cout << "BRDF LUT already allocated, skipping\n";
    return Result<void>::Ok();
  }

  GLuint lut = 0;
  glGenTextures(1, &lut);
  glBindTexture(GL_TEXTURE_2D, lut);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RG8, kCaptureSize, kCaptureSize, 0, GL_RG,
               GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

  std::string error;
  {
    const ScopedViewport kRestoreViewport;
    // Own FBO even without a previous LoadFromHdr: never draw the LUT into
    // the default framebuffer.
    BindCaptureFramebuffer(container);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D,
                           lut, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
      error = "Framebuffer incomplete while rendering the BRDF LUT";
    } else {
      glViewport(0, 0, kCaptureSize, kCaptureSize);
      glUseProgram(kProgram);
      glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
      if (auto drawn = DrawQuad(container, kProgram); drawn.err()) {
        error = drawn.error();
      }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
  }

  if (!error.empty()) {
    glDeleteTextures(1, &lut);
    return Result<void>::Err(error);
  }
  container.brdfLutTextureId = lut;
  std::cout << "BRDF LUT allocated\n";
  return Result<void>::Ok();
}

void TextureManager::Clear(RenderTexturesContainer& container) noexcept {
  container.Clear();
}

}  // namespace Mgtt::Rendering
