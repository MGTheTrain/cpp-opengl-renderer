// The MIT License
//
// Copyright (c) 2024 MGTheTrain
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

#pragma once

#ifdef __EMSCRIPTEN__
#include <GLES3/gl3.h>
#else
#include <GL/glew.h>
#endif

#include <glfw-context.h>
#include <glfw-window.h>
#include <gltf-scene-importer.h>
#include <iscene-importer.h>
#include <opengl-shader.h>
#include <result.h>
#include <scene-uploader.h>
#include <texture-manager.h>
#include <usd-scene-importer.h>

#include <cstdint>
#include <glm/glm.hpp>
#include <memory>
#include <string_view>

namespace Mgtt::Apps {

// Texture slots
enum class TextureSlot : int {
  BaseColor = 0,
  MetallicRoughness = 1,
  Normal = 2,
  Emissive = 3,
  Occlusion = 4,
  EnvMap = 7,
  IrradianceMap = 8,
  BrdfLut = 9,
};

// Cached uniform locations
struct PbrUniforms {
  GLint model{-1};
  GLint mvp{-1};
  GLint matrix{-1};
  GLint lightPosition{-1};
  GLint cameraPosition{-1};
  GLint scaleIblAmbient{-1};
  GLint samplerEnvMap{-1};
  GLint samplerIrradianceMap{-1};
  GLint samplerBrdfLut{-1};
  GLint baseColorTextureSet{-1};
  GLint physicalDescriptorTextureSet{-1};
  GLint normalTextureSet{-1};
  GLint emissiveTextureSet{-1};
  GLint occlusionTextureSet{-1};
  GLint baseColorMap{-1};
  GLint physicalDescriptorMap{-1};
  GLint normalMap{-1};
  GLint emissiveMap{-1};
  GLint occlusionMap{-1};
  GLint baseColorFactor{-1};
  GLint emissiveFactor{-1};
  GLint occlusionFactor{-1};
  GLint metallicFactor{-1};
  GLint roughnessFactor{-1};
  GLint alphaMaskSet{-1};
  GLint alphaMaskCutoff{-1};

  void Cache(uint32_t programId) noexcept;
};

// Transform state (plain data, stack allocated)
struct ViewMatrices {
  glm::mat4 model{1.0f};
  glm::mat4 view{1.0f};
  glm::mat4 projection{1.0f};
};

struct TransformVectors {
  glm::vec3 translation{0.0f};
  glm::vec3 rotation{0.0f};
  glm::vec3 scale{1.0f};
};

/**
 * @brief glTF / USD viewer with image-based lighting and an ImGui panel.
 */
class OpenGlViewer {
 public:
  /**
   * @brief Create the window, GL context, shaders, IBL resources and UI, and
   * load the default scene (a failing default scene is only logged).
   *
   * Returned behind a unique_ptr because the object must not move: ImGui
   * and the Emscripten main loop keep pointers to it and its window.
   *
   * @return Err if any required resource cannot be created.
   */
  [[nodiscard]] static Mgtt::Common::Result<std::unique_ptr<OpenGlViewer>>
  Create();

  ~OpenGlViewer();

  OpenGlViewer(const OpenGlViewer&) = delete;
  OpenGlViewer& operator=(const OpenGlViewer&) = delete;
  OpenGlViewer(OpenGlViewer&&) = delete;
  OpenGlViewer& operator=(OpenGlViewer&&) = delete;

  /**
   * @brief Desktop: run until the window closes. Web: render one frame.
   */
  void Run();

 private:
  OpenGlViewer(Mgtt::Window::GlfwContext&& context,
               Mgtt::Window::GlfwWindow&& window,
               Mgtt::Rendering::OpenGlShader&& pbrShader,
               Mgtt::Rendering::RenderTexturesContainer&& ibl);

  // Lifecycle
  [[nodiscard]] Mgtt::Common::Result<void> InitImGui();
  [[nodiscard]] Mgtt::Common::Result<void> LoadDefaultIbl();
  [[nodiscard]] Mgtt::Common::Result<void> LoadScene(std::string_view path);

  // Per-frame pipeline
  void RenderFrame();
  void UpdateMatrices(int width, int height);
  void RenderScene();
  void RenderEnvMap();
  void RenderUi(int width, int height);
  void EndFrame();

  // Scene traversal
  void TraverseNode(const Mgtt::Rendering::Node& node) const;
  void RenderMesh(const Mgtt::Rendering::Mesh& mesh) const;
  void BindMeshTextures(const Mgtt::Rendering::PbrMaterial& mat) const;

  // ImGui panels
  void PanelScene();
  void PanelTransform();
  void PanelLight();

  // Helpers
  [[nodiscard]] Mgtt::Rendering::ISceneImporter* ImporterFor(
      std::string_view path);
  static void FramebufferSizeCallback(GLFWwindow*, int width, int height);

  // Platform constants
  struct Platform {
    static Mgtt::Rendering::ShaderPaths PbrShaderPaths() noexcept;
    static Mgtt::Rendering::ShaderPaths Eq2CubeMapPaths() noexcept;
    static Mgtt::Rendering::ShaderPaths BrdfLutPaths() noexcept;
    static Mgtt::Rendering::ShaderPaths EnvMapPaths() noexcept;
    static const char* ImGuiGlslVersion() noexcept;
  };

  // State. Declaration order matters: members are destroyed in reverse, so
  // the GL objects (scene_, ibl_) go before the window and its context.
  Mgtt::Window::GlfwContext glfwContext_;
  Mgtt::Window::GlfwWindow window_;

  Mgtt::Rendering::GltfSceneImporter gltfSceneImporter_;
  Mgtt::Rendering::UsdSceneImporter usdSceneImporter_;
  Mgtt::Rendering::SceneUploader sceneUploader_;
  Mgtt::Rendering::TextureManager textureManager_;

  Mgtt::Rendering::Scene scene_;
  Mgtt::Rendering::RenderTexturesContainer ibl_;

  PbrUniforms uniforms_{};
  ViewMatrices matrices_{};
  TransformVectors transform_{};

  glm::vec3 cameraPos_{0.0f, 0.0f, -3.0f};
  float scaleIblAmbient_{1.0f};
  bool showEnvMap_{false};
  bool imguiInitialized_{false};
};

}  // namespace Mgtt::Apps
