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

#ifdef MGTT_OPENGL_VIEWER
#include <opengl-viewer.h>

#ifndef __EMSCRIPTEN__
#include <nfd.h>
#endif

#include <imgui.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <utils.h>

#include <cstdlib>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <string>
#include <utility>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
EM_JS(int, CanvasGetWidth, (), { return Module.canvas.width; });
EM_JS(int, CanvasGetHeight, (), { return Module.canvas.height; });
EM_JS(void, ResizeCanvas, (), { resizeCanvas(); });
#endif

namespace Mgtt::Apps {

namespace {

using Mgtt::Common::Result;

constexpr uint32_t kInitialWidth = 1000;
constexpr uint32_t kInitialHeight = 1000;
constexpr std::string_view kDefaultScene =
    "assets/scenes/texture-cat/texture-cat-plane.usda";
// constexpr std::string_view kDefaultScene =
//     "assets/scenes/water-bottle/WaterBottle.gltf";
constexpr std::string_view kDefaultEnvironment = "assets/texture/surgery.jpg";

}  // namespace

// PbrUniforms::Cache
void PbrUniforms::Cache(uint32_t id) noexcept {
  auto loc = [id](const char* n) { return glGetUniformLocation(id, n); };
  model = loc("model");
  mvp = loc("mvp");
  matrix = loc("matrix");
  lightPosition = loc("lightPosition");
  cameraPosition = loc("cameraPosition");
  scaleIblAmbient = loc("scaleIblAmbient");
  samplerEnvMap = loc("samplerEnvMap");
  samplerIrradianceMap = loc("samplerIrradianceMap");
  samplerBrdfLut = loc("samplerBrdfLut");
  baseColorTextureSet = loc("baseColorTextureSet");
  physicalDescriptorTextureSet = loc("physicalDescriptorTextureSet");
  normalTextureSet = loc("normalTextureSet");
  emissiveTextureSet = loc("emissiveTextureSet");
  occlusionTextureSet = loc("occlusionTextureSet");
  baseColorMap = loc("baseColorMap");
  physicalDescriptorMap = loc("physicalDescriptorMap");
  normalMap = loc("normalMap");
  emissiveMap = loc("emissiveMap");
  occlusionMap = loc("occlusionMap");
  baseColorFactor = loc("baseColorFactor");
  emissiveFactor = loc("emissiveFactor");
  occlusionFactor = loc("occlusionFactor");
  metallicFactor = loc("metallicFactor");
  roughnessFactor = loc("roughnessFactor");
  alphaMaskSet = loc("alphaMaskSet");
  alphaMaskCutoff = loc("alphaMaskCutoff");
}

// Platform constants
Mgtt::Rendering::ShaderPaths OpenGlViewer::Platform::PbrShaderPaths() noexcept {
#ifdef __EMSCRIPTEN__
  return {"assets/shader/es/pbr.vert", "assets/shader/es/pbr.frag"};
#else
  return {"assets/shader/core/pbr.vert", "assets/shader/core/pbr.frag"};
#endif
}

Mgtt::Rendering::ShaderPaths
OpenGlViewer::Platform::Eq2CubeMapPaths() noexcept {
#ifdef __EMSCRIPTEN__
  return {"assets/shader/es/eq2CubeMap.vert",
          "assets/shader/es/eq2CubeMap.frag"};
#else
  return {"assets/shader/core/eq2CubeMap.vert",
          "assets/shader/core/eq2CubeMap.frag"};
#endif
}

Mgtt::Rendering::ShaderPaths OpenGlViewer::Platform::BrdfLutPaths() noexcept {
#ifdef __EMSCRIPTEN__
  return {"assets/shader/es/genBrdf.vert", "assets/shader/es/genBrdf.frag"};
#else
  return {"assets/shader/core/genBrdf.vert", "assets/shader/core/genBrdf.frag"};
#endif
}

Mgtt::Rendering::ShaderPaths OpenGlViewer::Platform::EnvMapPaths() noexcept {
#ifdef __EMSCRIPTEN__
  return {"assets/shader/es/envMap.vert", "assets/shader/es/envMap.frag"};
#else
  return {"assets/shader/core/envMap.vert", "assets/shader/core/envMap.frag"};
#endif
}

const char* OpenGlViewer::Platform::ImGuiGlslVersion() noexcept {
#ifdef __EMSCRIPTEN__
  return "#version 300 es";
#else
  return "#version 330 core";
#endif
}

// Creation / destruction
Result<std::unique_ptr<OpenGlViewer>> OpenGlViewer::Create() {
  using ViewerResult = Result<std::unique_ptr<OpenGlViewer>>;

  auto context = Mgtt::Window::GlfwContext::Create();
  if (context.err()) {
    return ViewerResult::Err(context.error());
  }
  auto window = Mgtt::Window::GlfwWindow::Create(
      context.value(), "opengl-viewer", kInitialWidth, kInitialHeight);
  if (window.err()) {
    return ViewerResult::Err(window.error());
  }

#ifndef __EMSCRIPTEN__
  glewExperimental = GL_TRUE;  // needed for core profiles
  if (glewInit() != GLEW_OK) {
    return ViewerResult::Err("GLEW init failed");
  }
#endif
  glEnable(GL_DEPTH_TEST);

  // GL objects are created after the window, so on an early return they are
  // destroyed first, while the context still exists.
  auto pbrShader =
      Mgtt::Rendering::OpenGlShader::Create(Platform::PbrShaderPaths());
  if (pbrShader.err()) {
    return ViewerResult::Err("PBR shader: " + pbrShader.error());
  }
  auto ibl = Mgtt::Rendering::RenderTexturesContainer::Create(
      Platform::Eq2CubeMapPaths(), Platform::BrdfLutPaths(),
      Platform::EnvMapPaths());
  if (ibl.err()) {
    return ViewerResult::Err("IBL: " + ibl.error());
  }

  // Private constructor, so std::make_unique cannot be used.
  std::unique_ptr<OpenGlViewer> viewer(
      new OpenGlViewer(std::move(context).value(), std::move(window).value(),
                       std::move(pbrShader).value(), std::move(ibl).value()));

  if (auto result = viewer->InitImGui(); result.err()) {
    return ViewerResult::Err(result.error());
  }
  if (auto result = viewer->LoadDefaultIbl(); result.err()) {
    return ViewerResult::Err(result.error());
  }
  // A broken default scene should not stop the viewer: another one can be
  // picked from the UI.
  if (auto result = viewer->LoadScene(kDefaultScene); result.err()) {
    std::cerr << result.error() << '\n';
  }
  return ViewerResult::Ok(std::move(viewer));
}

OpenGlViewer::OpenGlViewer(Mgtt::Window::GlfwContext&& context,
                           Mgtt::Window::GlfwWindow&& window,
                           Mgtt::Rendering::OpenGlShader&& pbrShader,
                           Mgtt::Rendering::RenderTexturesContainer&& ibl)
    : glfwContext_(std::move(context)),
      window_(std::move(window)),
      ibl_(std::move(ibl)) {
  scene_.shader = std::move(pbrShader);
  uniforms_.Cache(scene_.shader.GetProgramId());
}

OpenGlViewer::~OpenGlViewer() {
  // GL resources (scene_, ibl_) are released by their destructors, which run
  // after this body and before window_ and glfwContext_ are destroyed.
  if (imguiInitialized_) {
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
  }
}

// Initialisation
Result<void> OpenGlViewer::InitImGui() {
  IMGUI_CHECKVERSION();
  ImGui::CreateContext();
  if (!ImGui_ImplGlfw_InitForOpenGL(window_.GetWindow(), true)) {
    ImGui::DestroyContext();
    return Result<void>::Err("ImGui GLFW backend init failed");
  }
  if (!ImGui_ImplOpenGL3_Init(Platform::ImGuiGlslVersion())) {
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    return Result<void>::Err("ImGui OpenGL3 backend init failed");
  }
  imguiInitialized_ = true;
#ifdef __EMSCRIPTEN__
  ResizeCanvas();
#endif
  return Result<void>::Ok();
}

Result<void> OpenGlViewer::LoadDefaultIbl() {
  if (auto result = textureManager_.LoadFromHdr(ibl_, kDefaultEnvironment);
      result.err()) {
    return Result<void>::Err("HDR load: " + result.error());
  }
  if (auto result = textureManager_.LoadBrdfLut(ibl_); result.err()) {
    return Result<void>::Err("BRDF LUT: " + result.error());
  }
  return Result<void>::Ok();
}

Mgtt::Rendering::ISceneImporter* OpenGlViewer::ImporterFor(
    std::string_view path) {
  if (Mgtt::Rendering::HasExtension(path,
                                    {".usd", ".usda", ".usdc", ".usdz"})) {
    return &usdSceneImporter_;
  }
  if (Mgtt::Rendering::HasExtension(path, {".gltf", ".glb"})) {
    return &gltfSceneImporter_;
  }
  return nullptr;
}

Result<void> OpenGlViewer::LoadScene(std::string_view path) {
  Mgtt::Rendering::ISceneImporter* importer = ImporterFor(path);
  if (importer == nullptr) {
    return Result<void>::Err("Unsupported scene format: " + std::string(path));
  }
  // On failure Load leaves scene_ untouched, so the previous scene stays.
  if (auto result = importer->Load(scene_, path); result.err()) {
    return Result<void>::Err("Load failed: " + result.error());
  }
  if (auto result = sceneUploader_.Upload(scene_); result.err()) {
    return Result<void>::Err("Upload failed: " + result.error());
  }

  scaleIblAmbient_ = 1.0f;
  showEnvMap_ = false;
  transform_ = {};
  return Result<void>::Ok();
}

// Run loop
void OpenGlViewer::Run() {
#ifndef __EMSCRIPTEN__
  while (!window_.WindowShouldClose()) {
    RenderFrame();
  }
#else
  // Emscripten: single-frame entry; the browser drives the loop.
  RenderFrame();
#endif
}

void OpenGlViewer::RenderFrame() {
#ifdef __EMSCRIPTEN__
  const int kCanvasWidth = CanvasGetWidth();
  const int kCanvasHeight = CanvasGetHeight();
  if (kCanvasWidth > 0 && kCanvasHeight > 0) {
    if (auto result =
            window_.SetWindowSize(static_cast<uint32_t>(kCanvasWidth),
                                  static_cast<uint32_t>(kCanvasHeight));
        result.err()) {
      std::cerr << result.error() << '\n';
    }
  }
#endif

  auto [width, height] = window_.GetWindowSize();
  if (width <= 0 || height <= 0) {
    // Minimised: nothing to draw, avoid a zero aspect ratio.
    window_.SwapBuffersAndPollEvents();
    return;
  }

  // Set every frame from the framebuffer size (pixels, larger than the window
  // size on HiDPI). Robust against anything else that changed the viewport,
  // without relying on a resize callback.
  auto [fbWidth, fbHeight] = window_.GetFramebufferSize();
  glViewport(0, 0, fbWidth, fbHeight);

  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  UpdateMatrices(width, height);

  ImGui_ImplOpenGL3_NewFrame();
  ImGui_ImplGlfw_NewFrame();
  ImGui::NewFrame();

  RenderScene();
  RenderEnvMap();
  RenderUi(width, height);
  EndFrame();
}

// Per-frame pipeline steps
void OpenGlViewer::UpdateMatrices(int width, int height) {
  matrices_.view = glm::translate(glm::mat4(1.0f), cameraPos_);
  matrices_.projection = glm::perspective(
      glm::radians(45.0f),
      static_cast<float>(width) / static_cast<float>(height), 0.1f, 1000.0f);

  const glm::vec3 kOffset = -scene_.aabb.center + transform_.translation;

  matrices_.model = glm::mat4(1.0f);
  matrices_.model =
      glm::scale(matrices_.model, glm::vec3(1.0f / scene_.aabb.scale));
  matrices_.model = glm::scale(matrices_.model, transform_.scale);
  matrices_.model = glm::translate(matrices_.model, kOffset);
  matrices_.model = glm::rotate(
      matrices_.model, glm::radians(transform_.rotation.x), glm::vec3(1, 0, 0));
  matrices_.model = glm::rotate(
      matrices_.model, glm::radians(transform_.rotation.y), glm::vec3(0, 1, 0));
  matrices_.model = glm::rotate(
      matrices_.model, glm::radians(transform_.rotation.z), glm::vec3(0, 0, 1));
  matrices_.model = glm::translate(matrices_.model, -kOffset);
  matrices_.model = glm::translate(matrices_.model, kOffset);

  scene_.mvp = matrices_.projection * matrices_.view * matrices_.model;
}

void OpenGlViewer::RenderScene() {
  if (auto result = scene_.shader.Use(); result.err()) {
    std::cerr << "Shader not ready: " << result.error() << '\n';
    return;
  }

  glUniformMatrix4fv(uniforms_.model, 1, GL_FALSE,
                     glm::value_ptr(matrices_.model));
  glUniformMatrix4fv(uniforms_.mvp, 1, GL_FALSE, glm::value_ptr(scene_.mvp));
  glUniform3fv(uniforms_.lightPosition, 1, glm::value_ptr(cameraPos_));
  glUniform3fv(uniforms_.cameraPosition, 1, glm::value_ptr(cameraPos_));
  glUniform1f(uniforms_.scaleIblAmbient, scaleIblAmbient_);

  glUniform1i(uniforms_.samplerEnvMap, static_cast<int>(TextureSlot::EnvMap));
  glUniform1i(uniforms_.samplerIrradianceMap,
              static_cast<int>(TextureSlot::IrradianceMap));
  glUniform1i(uniforms_.samplerBrdfLut, static_cast<int>(TextureSlot::BrdfLut));

  glActiveTexture(GL_TEXTURE0 + static_cast<int>(TextureSlot::EnvMap));
  glBindTexture(GL_TEXTURE_CUBE_MAP, ibl_.cubeMapTextureId);
  glActiveTexture(GL_TEXTURE0 + static_cast<int>(TextureSlot::IrradianceMap));
  glBindTexture(GL_TEXTURE_CUBE_MAP, ibl_.cubeMapTextureId);
  glActiveTexture(GL_TEXTURE0 + static_cast<int>(TextureSlot::BrdfLut));
  glBindTexture(GL_TEXTURE_2D, ibl_.brdfLutTextureId);

  for (const auto& node : scene_.nodes) {
    TraverseNode(*node);
  }
}

void OpenGlViewer::RenderEnvMap() const {
  if (!showEnvMap_) {
    return;
  }

  glDepthFunc(GL_LEQUAL);
  if (auto result = ibl_.envMapShader.Use(); result.err()) {
    std::cerr << "Shader not ready: " << result.error() << '\n';
    glDepthFunc(GL_LESS);
    return;
  }
  ibl_.envMapShader.SetMat4("projection", matrices_.projection);
  ibl_.envMapShader.SetMat4("view", matrices_.view);
  ibl_.envMapShader.SetInt("envMap", 0);

  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_CUBE_MAP, ibl_.cubeMapTextureId);
  glBindVertexArray(ibl_.cubeVao);
  glDrawArrays(GL_TRIANGLES, 0, 36);
  glBindVertexArray(0);
  glDepthFunc(GL_LESS);
}

void OpenGlViewer::RenderUi(int width, int height) {
  ImGui::SetNextWindowSize(
      ImVec2(static_cast<float>(width) * 0.3f, static_cast<float>(height)));
  ImGui::SetNextWindowPos(ImVec2(static_cast<float>(width) * 0.7f, 0.0f));

  ImGui::Begin("Settings");
  if (ImGui::BeginTabBar("Settings")) {
    PanelScene();
    PanelTransform();
    PanelLight();
    ImGui::EndTabBar();
  }
  ImGui::End();
  ImGui::Render();
}

void OpenGlViewer::EndFrame() {
  ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
  window_.SwapBuffersAndPollEvents();
}

// Scene traversal
void OpenGlViewer::TraverseNode(const Mgtt::Rendering::Node& node) const {
  if (node.mesh != nullptr) {
    RenderMesh(*node.mesh);
  }
  for (const auto& child : node.children) {
    TraverseNode(*child);
  }
}

void OpenGlViewer::RenderMesh(const Mgtt::Rendering::Mesh& mesh) const {
  if (mesh.vao == 0) {
    return;  // not uploaded (e.g. the upload failed)
  }

  glUniformMatrix4fv(uniforms_.matrix, 1, GL_FALSE,
                     glm::value_ptr(mesh.matrix));

  for (const auto& prim : mesh.meshPrimitives) {
    BindMeshTextures(prim.pbrMaterial);

    glUniform4fv(uniforms_.baseColorFactor, 1,
                 glm::value_ptr(prim.pbrMaterial.baseColorTexture.color));
    glUniform3fv(uniforms_.emissiveFactor, 1,
                 glm::value_ptr(prim.pbrMaterial.emissiveTexture.color));
    glUniform1f(uniforms_.occlusionFactor,
                prim.pbrMaterial.occlusionTexture.strength);
    glUniform1f(uniforms_.metallicFactor,
                prim.pbrMaterial.metallicRoughnessTexture.metallicFactor);
    glUniform1f(uniforms_.roughnessFactor,
                prim.pbrMaterial.metallicRoughnessTexture.roughnessFactor);
    glUniform1i(uniforms_.alphaMaskSet, 1);
    glUniform1f(uniforms_.alphaMaskCutoff, prim.pbrMaterial.alphaCutoff);

    glBindVertexArray(mesh.vao);
    glDrawElements(
        GL_TRIANGLES, static_cast<GLsizei>(prim.indexCount), GL_UNSIGNED_INT,
        // NOLINTNEXTLINE(performance-no-int-to-ptr)
        reinterpret_cast<const void*>(prim.firstIndex * sizeof(uint32_t)));
    glBindVertexArray(0);
  }
}

void OpenGlViewer::BindMeshTextures(
    const Mgtt::Rendering::PbrMaterial& mat) const {
  auto bind = [](uint32_t texId, TextureSlot slot, GLint flagLoc,
                 GLint samplerLoc) {
    const bool kHas = texId > 0;
    glUniform1i(flagLoc, kHas ? 1 : 0);
    if (!kHas) {
      return;
    }
    glUniform1i(samplerLoc, static_cast<int>(slot));
    glActiveTexture(GL_TEXTURE0 + static_cast<int>(slot));
    glBindTexture(GL_TEXTURE_2D, texId);
  };

  bind(mat.baseColorTexture.id, TextureSlot::BaseColor,
       uniforms_.baseColorTextureSet, uniforms_.baseColorMap);
  bind(mat.metallicRoughnessTexture.id, TextureSlot::MetallicRoughness,
       uniforms_.physicalDescriptorTextureSet, uniforms_.physicalDescriptorMap);
  bind(mat.normalTexture.id, TextureSlot::Normal, uniforms_.normalTextureSet,
       uniforms_.normalMap);
  bind(mat.emissiveTexture.id, TextureSlot::Emissive,
       uniforms_.emissiveTextureSet, uniforms_.emissiveMap);
  bind(mat.occlusionTexture.id, TextureSlot::Occlusion,
       uniforms_.occlusionTextureSet, uniforms_.occlusionMap);
}

// ImGui panels
void OpenGlViewer::PanelScene() {
  if (!ImGui::BeginTabItem("Scene")) {
    return;
  }
#ifndef __EMSCRIPTEN__
  if (ImGui::Button("Select glTF or USD scene")) {
    NFD_Init();
    nfdu8filteritem_t filters[1] = {
        {"3D Models", "gltf,glb,usd,usda,usdc,usdz"}};
    nfdopendialogu8args_t args{};
    args.filterList = filters;
    args.filterCount = 1;
    nfdu8char_t* selectedPath = nullptr;
    if (NFD_OpenDialogU8_With(&selectedPath, &args) == NFD_OKAY) {
      if (auto result = LoadScene(selectedPath); result.err()) {
        std::cerr << result.error() << '\n';
      }
      NFD_FreePathU8(selectedPath);
    } else if (const char* error = NFD_GetError(); error != nullptr) {
      std::cerr << error << '\n';
    }
    NFD_Quit();
  }
#endif
  ImGui::EndTabItem();
}

void OpenGlViewer::PanelTransform() {
  if (!ImGui::BeginTabItem("Model space transformation")) {
    return;
  }
  ImGui::SliderFloat3("Translation", glm::value_ptr(transform_.translation),
                      -scene_.aabb.scale, scene_.aabb.scale);
  ImGui::Dummy(ImVec2(0, 5));
  ImGui::SliderFloat3("Rotation", glm::value_ptr(transform_.rotation), 0.0f,
                      360.0f);
  ImGui::Dummy(ImVec2(0, 5));
  ImGui::SliderFloat3("Scale", glm::value_ptr(transform_.scale), 0.01f, 3.0f);
  ImGui::EndTabItem();
}

void OpenGlViewer::PanelLight() {
  if (!ImGui::BeginTabItem("Light")) {
    return;
  }
  ImGui::Text("Image based lighting");
  ImGui::SliderFloat("Scale ibl ambient", &scaleIblAmbient_, 0.0f, 2.0f);
  ImGui::Dummy(ImVec2(0, 5));
  ImGui::Checkbox("Show env map", &showEnvMap_);
  ImGui::EndTabItem();
}

}  // namespace Mgtt::Apps

// Entry point
#ifdef __EMSCRIPTEN__
namespace {
std::unique_ptr<Mgtt::Apps::OpenGlViewer> gViewer;
void EmscriptenMainLoop() { gViewer->Run(); }
}  // namespace
#endif

int main() {
  auto viewer = Mgtt::Apps::OpenGlViewer::Create();
  if (viewer.err()) {
    std::cerr << viewer.error() << '\n';
    return EXIT_FAILURE;
  }
#ifndef __EMSCRIPTEN__
  viewer.value()->Run();
#else
  gViewer = std::move(viewer).value();
  emscripten_set_main_loop(&EmscriptenMainLoop, 0, 1);
#endif
  return EXIT_SUCCESS;
}
#endif
