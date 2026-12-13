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

#ifdef MGTT_ROTATING_TEXTURED_CUBE
#include <opengl-shader.h>
#include <rotating-textured-cube.h>
#include <scene-uploader.h>
#include <stb_image.h>

#include <cstdint>
#include <cstdlib>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#ifdef __EMSCRIPTEN__
#include <emscripten/emscripten.h>
EM_JS(int, CanvasGetWidth, (), { return Module.canvas.width; });
EM_JS(int, CanvasGetHeight, (), { return Module.canvas.height; });
#endif

namespace Mgtt::Apps {

namespace {

using Mgtt::Common::Result;
using Mgtt::Rendering::Texture;

constexpr uint32_t kInitialWidth = 1000;
constexpr uint32_t kInitialHeight = 1000;
constexpr const char* kTexturePath = "assets/texture/surgery.jpg";

Mgtt::Rendering::ShaderPaths CoordinateShaderPaths() noexcept {
#ifdef __EMSCRIPTEN__
  return {"assets/shader/es/coordinate.vert",
          "assets/shader/es/coordinate.frag"};
#else
  return {"assets/shader/core/coordinate.vert",
          "assets/shader/core/coordinate.frag"};
#endif
}

Result<Texture> LoadTexture(const std::string& path) {
  Texture texture;
  texture.name = path;
  texture.path = path;
  stbi_uc* pixels = stbi_load(path.c_str(), &texture.width, &texture.height,
                              &texture.nrComponents, 0);
  if (pixels == nullptr) {
    return Result<Texture>::Err("Failed to load texture: " + path);
  }
  const size_t kSize = static_cast<size_t>(texture.width) *
                       static_cast<size_t>(texture.height) *
                       static_cast<size_t>(texture.nrComponents);
  texture.pixels.assign(pixels, pixels + kSize);
  stbi_image_free(pixels);
  return Result<Texture>::Ok(std::move(texture));
}

// 36 vertices (6 faces x 2 triangles), drawn with generated indices.
std::shared_ptr<Mgtt::Rendering::Mesh> CreateCubeMesh(const Texture& texture) {
  auto mesh = std::make_shared<Mgtt::Rendering::Mesh>();
  mesh->name = "cube";
  mesh->vertexPositionAttribs = {
      {-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, 0.5f, -0.5f},
      {0.5f, 0.5f, -0.5f},   {-0.5f, 0.5f, -0.5f}, {-0.5f, -0.5f, -0.5f},

      {-0.5f, -0.5f, 0.5f},  {0.5f, -0.5f, 0.5f},  {0.5f, 0.5f, 0.5f},
      {0.5f, 0.5f, 0.5f},    {-0.5f, 0.5f, 0.5f},  {-0.5f, -0.5f, 0.5f},

      {-0.5f, 0.5f, 0.5f},   {-0.5f, 0.5f, -0.5f}, {-0.5f, -0.5f, -0.5f},
      {-0.5f, -0.5f, -0.5f}, {-0.5f, -0.5f, 0.5f}, {-0.5f, 0.5f, 0.5f},

      {0.5f, 0.5f, 0.5f},    {0.5f, 0.5f, -0.5f},  {0.5f, -0.5f, -0.5f},
      {0.5f, -0.5f, -0.5f},  {0.5f, -0.5f, 0.5f},  {0.5f, 0.5f, 0.5f},

      {-0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, -0.5f}, {0.5f, -0.5f, 0.5f},
      {0.5f, -0.5f, 0.5f},   {-0.5f, -0.5f, 0.5f}, {-0.5f, -0.5f, -0.5f},

      {-0.5f, 0.5f, -0.5f},  {0.5f, 0.5f, -0.5f},  {0.5f, 0.5f, 0.5f},
      {0.5f, 0.5f, 0.5f},    {-0.5f, 0.5f, 0.5f},  {-0.5f, 0.5f, -0.5f},
  };
  mesh->vertexTextureAttribs = {
      {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {1.0f, 1.0f}, {0.0f, 1.0f},
      {0.0f, 0.0f}, {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {1.0f, 1.0f},
      {0.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f}, {0.0f, 1.0f},
      {0.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 0.0f}, {1.0f, 1.0f},
      {0.0f, 1.0f}, {0.0f, 1.0f}, {0.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 1.0f},
      {1.0f, 1.0f}, {1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 1.0f},
      {0.0f, 1.0f}, {1.0f, 1.0f}, {1.0f, 0.0f}, {1.0f, 0.0f}, {0.0f, 0.0f},
      {0.0f, 1.0f},
  };
  for (uint32_t i = 0; i < mesh->vertexPositionAttribs.size(); ++i) {
    mesh->indices.push_back(i);
  }

  Mgtt::Rendering::MeshPrimitive primitive;
  primitive.name = "cube";
  primitive.indexCount = static_cast<uint32_t>(mesh->indices.size());
  primitive.vertexCount =
      static_cast<uint32_t>(mesh->vertexPositionAttribs.size());
  primitive.hasIndices = true;
  // Non-owning reference; the scene's textureMap owns the texture.
  primitive.pbrMaterial.baseColorTexture =
      Mgtt::Rendering::BaseColorTexture(texture.Reference(), glm::vec4(1.0f));
  mesh->meshPrimitives.push_back(std::move(primitive));
  return mesh;
}

}  // namespace

// Creation

Result<std::unique_ptr<RotatingTexturedCube>> RotatingTexturedCube::Create() {
  using CubeResult = Result<std::unique_ptr<RotatingTexturedCube>>;

  auto context = Mgtt::Window::GlfwContext::Create();
  if (context.err()) {
    return CubeResult::Err(context.error());
  }
  auto window = Mgtt::Window::GlfwWindow::Create(
      context.value(), "rotating-textured-cube", kInitialWidth, kInitialHeight);
  if (window.err()) {
    return CubeResult::Err(window.error());
  }

#ifndef __EMSCRIPTEN__
  glewExperimental = GL_TRUE;  // needed for core profiles
  if (glewInit() != GLEW_OK) {
    return CubeResult::Err("GLEW could not be initialized");
  }
#endif
  glEnable(GL_DEPTH_TEST);

  // The scene owns every GL object (shader, buffers, texture); it is created
  // after the window, so it is destroyed first on an early return.
  Mgtt::Rendering::Scene scene;
  auto shader = Mgtt::Rendering::OpenGlShader::Create(CoordinateShaderPaths());
  if (shader.err()) {
    return CubeResult::Err("Coordinate shader: " + shader.error());
  }
  scene.shader = std::move(shader).value();

  auto texture = LoadTexture(kTexturePath);
  if (texture.err()) {
    return CubeResult::Err(texture.error());
  }
  auto node = std::make_shared<Mgtt::Rendering::Node>();
  node->name = "cube";
  node->mesh = CreateCubeMesh(texture.value());
  scene.nodes.push_back(std::move(node));
  scene.textureMap.emplace(kTexturePath, std::move(texture).value());

  if (auto result = Mgtt::Rendering::SceneUploader{}.Upload(scene);
      result.err()) {
    return CubeResult::Err("Upload failed: " + result.error());
  }

  // Private constructor, so std::make_unique cannot be used.
  return CubeResult::Ok(std::unique_ptr<RotatingTexturedCube>(
      new RotatingTexturedCube(std::move(context).value(),
                               std::move(window).value(), std::move(scene))));
}

RotatingTexturedCube::RotatingTexturedCube(Mgtt::Window::GlfwContext&& context,
                                           Mgtt::Window::GlfwWindow&& window,
                                           Mgtt::Rendering::Scene&& scene)
    : glfwContext_(std::move(context)),
      window_(std::move(window)),
      scene_(std::move(scene)) {
  window_.SetFramebufferSizeCallback(FramebufferSizeCallback);
  auto [fbWidth, fbHeight] = window_.GetFramebufferSize();
  glViewport(0, 0, fbWidth, fbHeight);
}

// Render loop

void RotatingTexturedCube::Run() {
#ifndef __EMSCRIPTEN__
  while (!window_.WindowShouldClose()) {
    RenderFrame();
  }
#else
  RenderFrame();  // the browser drives the loop
#endif
}

void RotatingTexturedCube::RenderFrame() {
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
  ProcessInput();

  auto [width, height] = window_.GetWindowSize();
  if (width <= 0 || height <= 0) {
    // Minimised: nothing to draw, avoid a zero aspect ratio.
    window_.SwapBuffersAndPollEvents();
    return;
  }

  glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
  glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

  if (auto result = scene_.shader.Use(); result.err()) {
    std::cerr << "Shader not ready: " << result.error() << '\n';
    return;
  }
  scene_.shader.SetInt("textureMap", 0);

  const Mgtt::Rendering::Mesh& mesh = *scene_.nodes.front()->mesh;
  const Mgtt::Rendering::MeshPrimitive& primitive = mesh.meshPrimitives.front();
  glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, primitive.pbrMaterial.baseColorTexture.id);

  matrices_.model =
      glm::rotate(glm::mat4(1.0f), static_cast<float>(glfwGetTime()),
                  glm::vec3(0.5f, 1.0f, 0.0f));
  matrices_.view =
      glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, 0.0f, -3.0f));
  matrices_.projection = glm::perspective(
      glm::radians(45.0f),
      static_cast<float>(width) / static_cast<float>(height), 0.1f, 1000.0f);
  matrices_.mvp = matrices_.projection * matrices_.view * matrices_.model;
  scene_.shader.SetMat4("mvp", matrices_.mvp);

  glBindVertexArray(mesh.vao);
  glDrawElements(GL_TRIANGLES, static_cast<GLsizei>(primitive.indexCount),
                 GL_UNSIGNED_INT, nullptr);
  glBindVertexArray(0);

  window_.SwapBuffersAndPollEvents();
}

// Input / callbacks

void RotatingTexturedCube::ProcessInput() {
  if (glfwGetKey(window_.GetWindow(), GLFW_KEY_ESCAPE) == GLFW_PRESS) {
    glfwSetWindowShouldClose(window_.GetWindow(), GLFW_TRUE);
  }
}

void RotatingTexturedCube::FramebufferSizeCallback(GLFWwindow*, int width,
                                                   int height) {
  glViewport(0, 0, width, height);
}

}  // namespace Mgtt::Apps

// Entry point

#ifdef __EMSCRIPTEN__
namespace {
std::unique_ptr<Mgtt::Apps::RotatingTexturedCube> gCube;
void EmscriptenMainLoop() { gCube->Run(); }
}  // namespace
#endif

int main() {
  auto cube = Mgtt::Apps::RotatingTexturedCube::Create();
  if (cube.err()) {
    std::cerr << cube.error() << '\n';
    return EXIT_FAILURE;
  }
#ifndef __EMSCRIPTEN__
  cube.value()->Run();
#else
  gCube = std::move(cube).value();
  emscripten_set_main_loop(&EmscriptenMainLoop, 0, 1);
#endif
  return EXIT_SUCCESS;
}
#endif
