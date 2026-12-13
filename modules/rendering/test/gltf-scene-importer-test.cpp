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
#include <gltf-scene-importer.h>
#include <gtest/gtest.h>
#include <scene-uploader.h>

#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <glm/glm.hpp>
#include <string>
#include <utility>
#include <vector>

namespace Mgtt::Rendering::Test {

namespace {

const ShaderPaths kPbrShaderPaths{"assets/shader/core/pbr.vert",
                                  "assets/shader/core/pbr.frag"};
constexpr const char* kWaterBottle =
    "assets/scenes/water-bottle/WaterBottle.gltf";

// glTF component types
constexpr int kUnsignedByte = 5121;
constexpr int kUnsignedShort = 5123;
constexpr int kUnsignedInt = 5125;
constexpr int kFloat = 5126;

/**
 * @brief Parts of the generated test triangle that individual tests vary.
 */
struct TriangleSpec {
  std::vector<uint32_t> indices{0, 1, 2};
  int indexComponentType = kUnsignedShort;
  bool indexed = true;
  std::string nodes = R"([{"mesh":0}])";
  std::string attributes = R"("POSITION":0)";
  // Accessor 0 (positions) without its bufferView.
  std::string positionAccessor =
      R"("componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[2,2,0])";
  std::string primitiveExtras;  // e.g. R"(,"material":5)"
  std::string topLevelExtras;   // e.g. R"(,"materials":[...])"
};

std::filesystem::path TestOutputDir() {
  const auto kDir = std::filesystem::current_path() / "test-output" /
                    "gltf-scene-importer-test";
  std::filesystem::create_directories(kDir);
  return kDir;
}

size_t IndexSize(int componentType) {
  switch (componentType) {
    case kUnsignedByte:
      return 1;
    case kUnsignedShort:
      return 2;
    default:
      return 4;
  }
}

std::vector<unsigned char> EncodeIndices(const TriangleSpec& spec) {
  const size_t kSize = IndexSize(spec.indexComponentType);
  std::vector<unsigned char> out;
  for (const uint32_t kIndex : spec.indices) {
    std::array<unsigned char, 4> bytes{};
    if (spec.indexComponentType == kUnsignedByte) {
      const auto kValue = static_cast<uint8_t>(kIndex);
      std::memcpy(bytes.data(), &kValue, sizeof(kValue));
    } else if (spec.indexComponentType == kUnsignedShort) {
      const auto kValue = static_cast<uint16_t>(kIndex);
      std::memcpy(bytes.data(), &kValue, sizeof(kValue));
    } else if (spec.indexComponentType == kFloat) {
      const auto kValue = static_cast<float>(kIndex);
      std::memcpy(bytes.data(), &kValue, sizeof(kValue));
    } else {
      std::memcpy(bytes.data(), &kIndex, sizeof(kIndex));
    }
    out.insert(out.end(), bytes.begin(),
               bytes.begin() + static_cast<std::ptrdiff_t>(kSize));
  }
  return out;
}

/**
 * @brief Write a minimal glTF triangle (2 units wide, flat in z) plus its
 * .bin buffer to the test output directory (below the working directory, not
 * the world-writable system temp dir) and return the .gltf path.
 */
std::string WriteTriangleGltf(const std::string& fileName,
                              const TriangleSpec& spec = {}) {
  const auto kDir = TestOutputDir();
  const std::string kBinName = fileName + ".bin";

  const float kPositions[] = {0.f, 0.f, 0.f, 2.f, 0.f, 0.f, 0.f, 2.f, 0.f};
  std::vector<unsigned char> bin(sizeof(kPositions));
  std::memcpy(bin.data(), kPositions, sizeof(kPositions));
  const std::vector<unsigned char> kIndexBytes = EncodeIndices(spec);
  bin.insert(bin.end(), kIndexBytes.begin(), kIndexBytes.end());
  std::ofstream(kDir / kBinName, std::ios::binary)
      .write(reinterpret_cast<const char*>(bin.data()),
             static_cast<std::streamsize>(bin.size()));

  const std::string kIndices = spec.indexed ? R"(,"indices":1)" : std::string{};
  const std::string kJson =
      R"({"asset":{"version":"2.0"},"scene":0,"scenes":[{"nodes":[0]}],"nodes":)" +
      spec.nodes + R"(,"meshes":[{"primitives":[{"attributes":{)" +
      spec.attributes + "}" + kIndices + spec.primitiveExtras + "}]}]" +
      spec.topLevelExtras + R"(,"buffers":[{"uri":")" + kBinName +
      R"(","byteLength":)" + std::to_string(bin.size()) + "}]" +
      R"(,"bufferViews":[{"buffer":0,"byteOffset":0,"byteLength":36},)" +
      R"({"buffer":0,"byteOffset":36,"byteLength":)" +
      std::to_string(kIndexBytes.size()) + "}]" +
      R"(,"accessors":[{"bufferView":0,)" + spec.positionAccessor + "}," +
      R"({"bufferView":1,"componentType":)" +
      std::to_string(spec.indexComponentType) + R"(,"count":)" +
      std::to_string(spec.indices.size()) + R"(,"type":"SCALAR"}]})";

  const auto kPath = kDir / fileName;
  std::ofstream(kPath) << kJson;
  return kPath.string();
}

std::string WriteTextFile(const std::string& fileName,
                          const std::string& content) {
  const auto kPath = TestOutputDir() / fileName;
  std::ofstream(kPath) << content;
  return kPath.string();
}

}  // namespace

class GltfSceneImporterTest : public GlTestFixture {
 protected:
  void CompileShader() {
    const auto kResult = scene.shader.Compile(kPbrShaderPaths);
    ASSERT_TRUE(kResult.ok()) << kResult.error();
  }

  Scene scene;
  GltfSceneImporter importer;
  SceneUploader uploader;
};

// --- Load: valid input ----------------------------------------------------

TEST_F(GltfSceneImporterTest, LoadThenUploadWaterBottle) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());

  // CPU parse: no GL ids allocated yet
  const auto kLoad = importer.Load(scene, kWaterBottle);
  ASSERT_TRUE(kLoad.ok()) << kLoad.error();
  EXPECT_EQ(scene.path, kWaterBottle);
  EXPECT_EQ(scene.textureMap.size(), 4u);
  ASSERT_EQ(scene.nodes.size(), 1u);

  const auto& mesh = scene.nodes[0]->mesh;
  ASSERT_NE(mesh, nullptr);
  EXPECT_FALSE(mesh->indices.empty());
  EXPECT_FALSE(mesh->vertexPositionAttribs.empty());
  EXPECT_FALSE(mesh->vertexNormalAttribs.empty());
  EXPECT_FALSE(mesh->vertexTextureAttribs.empty());
  ASSERT_FALSE(mesh->meshPrimitives.empty());
  EXPECT_EQ(mesh->vao, 0u);
  EXPECT_EQ(mesh->pos, 0u);

  // GPU upload
  const auto kUpload = uploader.Upload(scene);
  ASSERT_TRUE(kUpload.ok()) << kUpload.error();
  EXPECT_GT(mesh->vao, 0u);
  EXPECT_GT(mesh->pos, 0u);
  EXPECT_GT(mesh->normal, 0u);
  EXPECT_GT(mesh->tex, 0u);

  const auto& material = mesh->meshPrimitives[0].pbrMaterial;
  EXPECT_GT(material.baseColorTexture.id, 0u);
  EXPECT_GT(material.metallicRoughnessTexture.id, 0u);
  EXPECT_GT(material.normalTexture.id, 0u);
  EXPECT_GT(material.occlusionTexture.id, 0u);
  EXPECT_GT(material.emissiveTexture.id, 0u);
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(GltfSceneImporterTest, MaterialTexturesReferenceTheTextureMap) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  ASSERT_TRUE(importer.Load(scene, kWaterBottle).ok());
  ASSERT_TRUE(uploader.Upload(scene).ok());

  // Materials hold non-owning references: same GL id as the map entry that
  // owns the texture, and no pixel data of their own.
  const auto& material = scene.nodes[0]->mesh->meshPrimitives[0].pbrMaterial;
  for (const Texture* texture :
       {static_cast<const Texture*>(&material.baseColorTexture),
        static_cast<const Texture*>(&material.normalTexture),
        static_cast<const Texture*>(&material.emissiveTexture)}) {
    ASSERT_EQ(scene.textureMap.count(texture->path), 1u) << texture->path;
    EXPECT_EQ(texture->id, scene.textureMap.at(texture->path).id);
    EXPECT_TRUE(texture->pixels.empty());
  }
  // Uploaded textures release their CPU pixels.
  for (const auto& [key, texture] : scene.textureMap) {
    EXPECT_TRUE(texture.pixels.empty()) << key;
  }
}

TEST_F(GltfSceneImporterTest, LoadDoesNotNeedAShaderButUploadDoes) {
  const auto kLoad = importer.Load(scene, kWaterBottle);
  ASSERT_TRUE(kLoad.ok()) << kLoad.error();
  EXPECT_TRUE(uploader.Upload(scene).err());
}

TEST_F(GltfSceneImporterTest, ExtensionIsCaseInsensitive) {
  const std::string kPath = WriteTriangleGltf("mgtt-TRIANGLE.GLTF");
  const auto kResult = importer.Load(scene, kPath);
  EXPECT_TRUE(kResult.ok()) << kResult.error();
}

TEST_F(GltfSceneImporterTest, FlatModelGetsItsRealScale) {
  ASSERT_TRUE(importer.Load(scene, WriteTriangleGltf("mgtt-flat.gltf")).ok());
  EXPECT_FLOAT_EQ(scene.aabb.scale, 2.0f);  // not 1, although z extent is 0
}

TEST_F(GltfSceneImporterTest, NonIndexedPrimitiveGetsGeneratedIndices) {
  TriangleSpec spec;
  spec.indexed = false;
  ASSERT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-noidx.gltf", spec)).ok());
  const auto& mesh = *scene.nodes[0]->mesh;
  EXPECT_EQ(mesh.indices, (std::vector<uint32_t>{0, 1, 2}));
  EXPECT_TRUE(mesh.meshPrimitives[0].hasIndices);
}

TEST_F(GltfSceneImporterTest, NonTrianglePrimitiveIsSkipped) {
  TriangleSpec spec;
  spec.primitiveExtras = R"(,"mode":1)";  // LINES
  ASSERT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-lines.gltf", spec)).ok());
  ASSERT_EQ(scene.nodes.size(), 1u);
  EXPECT_EQ(scene.nodes[0]->mesh, nullptr);
}

TEST_F(GltfSceneImporterTest, UnsignedByteAndIntIndicesAreRead) {
  for (const int kType : {kUnsignedByte, kUnsignedInt}) {
    TriangleSpec spec;
    spec.indexComponentType = kType;
    const std::string kName = "mgtt-indices-" + std::to_string(kType) + ".gltf";
    Scene loaded;
    const auto kResult = importer.Load(loaded, WriteTriangleGltf(kName, spec));
    ASSERT_TRUE(kResult.ok()) << kResult.error();
    EXPECT_EQ(loaded.nodes[0]->mesh->indices, (std::vector<uint32_t>{0, 1, 2}))
        << kType;
  }
}

TEST_F(GltfSceneImporterTest, NormalsAreNormalized) {
  TriangleSpec spec;
  spec.attributes = R"("POSITION":0,"NORMAL":0)";  // positions as normals
  ASSERT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-normals.gltf", spec)).ok());
  const auto& normals = scene.nodes[0]->mesh->vertexNormalAttribs;
  ASSERT_EQ(normals.size(), 3u);
  EXPECT_EQ(normals[0], glm::vec3(0.0f));  // zero length stays zero
  EXPECT_EQ(normals[1], glm::vec3(1.0f, 0.0f, 0.0f));
  EXPECT_EQ(normals[2], glm::vec3(0.0f, 1.0f, 0.0f));
}

TEST_F(GltfSceneImporterTest, NodeTransformsAreRead) {
  TriangleSpec spec;
  spec.nodes =
      R"([{"mesh":0,"translation":[1,2,3],"rotation":[0,0,0,1],"scale":[2,2,2]}])";
  ASSERT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-trs.gltf", spec)).ok());
  EXPECT_EQ(scene.nodes[0]->pos, glm::vec3(1.0f, 2.0f, 3.0f));
  EXPECT_EQ(scene.nodes[0]->scale, glm::vec3(2.0f));
}

TEST_F(GltfSceneImporterTest, NodeMatrixIsRead) {
  TriangleSpec spec;
  spec.nodes = R"([{"mesh":0,"matrix":[1,0,0,0,0,1,0,0,0,0,1,0,5,0,0,1]}])";
  ASSERT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-matrix.gltf", spec)).ok());
  EXPECT_FLOAT_EQ(scene.nodes[0]->matrix[3][0], 5.0f);  // translation x
}

TEST_F(GltfSceneImporterTest, ChildNodesBuildATree) {
  TriangleSpec spec;
  spec.nodes = R"([{"children":[1]},{"mesh":0}])";
  ASSERT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-tree.gltf", spec)).ok());
  ASSERT_EQ(scene.nodes.size(), 1u);
  EXPECT_EQ(scene.nodes[0]->mesh, nullptr);
  ASSERT_EQ(scene.nodes[0]->children.size(), 1u);
  EXPECT_NE(scene.nodes[0]->children[0]->mesh, nullptr);
  EXPECT_FLOAT_EQ(scene.aabb.scale, 2.0f);  // child bounds reach the scene
}

TEST_F(GltfSceneImporterTest, MaterialAlphaModesAndMissingTextures) {
  TriangleSpec spec;
  spec.primitiveExtras = R"(,"material":0)";
  spec.topLevelExtras =
      R"(,"materials":[)"
      R"({"alphaMode":"MASK","pbrMetallicRoughness":{"baseColorTexture":{"index":7}}},)"
      R"({"alphaMode":"BLEND","normalTexture":{"index":0}},)"
      R"({"alphaMode":"OPAQUE"},)"
      R"({"alphaMode":"UNKNOWN"}],)"
      R"("textures":[{"source":3}])";
  const auto kResult =
      importer.Load(scene, WriteTriangleGltf("mgtt-materials.gltf", spec));
  ASSERT_TRUE(kResult.ok()) << kResult.error();

  ASSERT_EQ(scene.materials.size(), 4u);
  EXPECT_EQ(scene.materials[0].alphaMode, AlphaMode::MASK);
  EXPECT_EQ(scene.materials[1].alphaMode, AlphaMode::BLEND);
  EXPECT_EQ(scene.materials[2].alphaMode, AlphaMode::OPAQ);
  EXPECT_EQ(scene.materials[3].alphaMode, AlphaMode::NONE);
  // Texture index out of range / texture without a valid image: no texture.
  EXPECT_TRUE(scene.materials[0].baseColorTexture.path.empty());
  EXPECT_TRUE(scene.materials[1].normalTexture.path.empty());
}

// --- Load: invalid input ----------------------------------------------------

TEST_F(GltfSceneImporterTest, LoadMissingFileReturnsErr) {
  EXPECT_TRUE(
      importer
          .Load(scene,
                "assets/scenes/water-bottle/None-Existent-WaterBottle.gltf")
          .err());
}

TEST_F(GltfSceneImporterTest, LoadUnsupportedSuffixReturnsErr) {
  EXPECT_TRUE(importer.Load(scene, "scene.obj").err());
}

TEST_F(GltfSceneImporterTest, InvalidJsonReturnsErr) {
  EXPECT_TRUE(
      importer.Load(scene, WriteTextFile("mgtt-invalid.gltf", "not json"))
          .err());
}

TEST_F(GltfSceneImporterTest, InvalidBinaryReturnsErr) {
  EXPECT_TRUE(
      importer.Load(scene, WriteTextFile("mgtt-invalid.glb", "not a glb"))
          .err());
}

TEST_F(GltfSceneImporterTest, FileWithoutSceneReturnsErr) {
  EXPECT_TRUE(importer
                  .Load(scene, WriteTextFile("mgtt-noscene.gltf",
                                             R"({"asset":{"version":"2.0"}})"))
                  .err());
}

TEST_F(GltfSceneImporterTest, IndexOutOfRangeReturnsErr) {
  TriangleSpec spec;
  spec.indices = {0, 1, 7};
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-badindex.gltf", spec))
          .err());
}

TEST_F(GltfSceneImporterTest, FloatIndicesReturnErr) {
  TriangleSpec spec;
  spec.indexComponentType = kFloat;
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-floatidx.gltf", spec))
          .err());
}

TEST_F(GltfSceneImporterTest, CyclicNodeGraphReturnsErr) {
  TriangleSpec spec;
  spec.nodes = R"([{"mesh":0,"children":[0]}])";
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-cycle.gltf", spec)).err());
}

TEST_F(GltfSceneImporterTest, ChildIndexOutOfRangeReturnsErr) {
  TriangleSpec spec;
  spec.nodes = R"([{"mesh":0,"children":[9]}])";
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-badchild.gltf", spec))
          .err());
}

TEST_F(GltfSceneImporterTest, MeshIndexOutOfRangeReturnsErr) {
  TriangleSpec spec;
  spec.nodes = R"([{"mesh":4}])";
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-badmesh.gltf", spec)).err());
}

TEST_F(GltfSceneImporterTest, MaterialIndexOutOfRangeReturnsErr) {
  TriangleSpec spec;
  spec.primitiveExtras = R"(,"material":5)";
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-badmat.gltf", spec)).err());
}

TEST_F(GltfSceneImporterTest, MissingPositionReturnsErr) {
  TriangleSpec spec;
  spec.attributes = R"("NORMAL":0)";
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-nopos.gltf", spec)).err());
}

TEST_F(GltfSceneImporterTest, PositionAccessorOutOfRangeReturnsErr) {
  TriangleSpec spec;
  spec.attributes = R"("POSITION":9)";
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-badacc.gltf", spec)).err());
}

TEST_F(GltfSceneImporterTest, WrongPositionTypeReturnsErr) {
  TriangleSpec spec;
  spec.positionAccessor = R"("componentType":5126,"count":3,"type":"VEC2")";
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-vec2pos.gltf", spec)).err());
}

TEST_F(GltfSceneImporterTest, NonFloatPositionReturnsErr) {
  TriangleSpec spec;
  spec.positionAccessor = R"("componentType":5123,"count":3,"type":"VEC3")";
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-u16pos.gltf", spec)).err());
}

TEST_F(GltfSceneImporterTest, AccessorExceedingBufferViewReturnsErr) {
  TriangleSpec spec;
  spec.positionAccessor = R"("componentType":5126,"count":4,"type":"VEC3")";
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-overrun.gltf", spec)).err());
}

TEST_F(GltfSceneImporterTest, TexcoordWithWrongTypeReturnsErr) {
  TriangleSpec spec;
  spec.attributes = R"("POSITION":0,"TEXCOORD_0":0)";  // VEC3, not VEC2
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-badtex.gltf", spec)).err());
}

// --- Strong guarantee
// ---------------------------------------------------------

TEST_F(GltfSceneImporterTest, FailedLoadLeavesSceneUntouched) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  ASSERT_TRUE(importer.Load(scene, kWaterBottle).ok());
  const uint32_t kShaderId = scene.shader.GetProgramId();
  const size_t kNodes = scene.nodes.size();

  TriangleSpec spec;
  spec.indices = {0, 1, 7};
  EXPECT_TRUE(
      importer.Load(scene, WriteTriangleGltf("mgtt-badindex2.gltf", spec))
          .err());

  EXPECT_EQ(scene.path, kWaterBottle);
  EXPECT_EQ(scene.nodes.size(), kNodes);
  EXPECT_EQ(scene.shader.GetProgramId(), kShaderId);
}

TEST_F(GltfSceneImporterTest, ReloadReplacesContentAndKeepsShader) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  const uint32_t kShaderId = scene.shader.GetProgramId();
  ASSERT_TRUE(importer.Load(scene, kWaterBottle).ok());
  const size_t kNodes = scene.nodes.size();

  ASSERT_TRUE(importer.Load(scene, kWaterBottle).ok());
  EXPECT_EQ(scene.nodes.size(), kNodes);  // replaced, not appended
  EXPECT_EQ(scene.shader.GetProgramId(), kShaderId);
}

// --- Upload
// -------------------------------------------------------------------

TEST_F(GltfSceneImporterTest, UploadEmptySceneSucceeds) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  EXPECT_TRUE(uploader.Upload(scene).ok());
}

TEST_F(GltfSceneImporterTest, UploadWithoutShaderReturnsErr) {
  EXPECT_TRUE(uploader.Upload(scene).err());
}

TEST_F(GltfSceneImporterTest, UploadRejectsCorruptedMesh) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  ASSERT_TRUE(importer.Load(scene, kWaterBottle).ok());
  scene.nodes[0]->mesh->indices.push_back(static_cast<uint32_t>(
      scene.nodes[0]->mesh->vertexPositionAttribs.size()));
  EXPECT_TRUE(uploader.Upload(scene).err());
}

// --- Clear & ownership
// --------------------------------------------------------

TEST_F(GltfSceneImporterTest, ClearReleasesEverything) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  ASSERT_TRUE(importer.Load(scene, kWaterBottle).ok());
  ASSERT_TRUE(uploader.Upload(scene).ok());
  std::vector<GLuint> textureIds;
  for (const auto& [key, texture] : scene.textureMap) {
    textureIds.push_back(texture.id);
  }

  importer.Clear(scene);

  EXPECT_TRUE(scene.path.empty());
  EXPECT_TRUE(scene.textureMap.empty());
  EXPECT_TRUE(scene.nodes.empty());
  for (const GLuint kId : textureIds) {
    EXPECT_EQ(glIsTexture(kId), GL_FALSE);
  }
  EXPECT_EQ(TakeGlError(), static_cast<GLenum>(GL_NO_ERROR));
}

TEST_F(GltfSceneImporterTest, SceneMoveConstruct) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  ASSERT_TRUE(importer.Load(scene, kWaterBottle).ok());
  ASSERT_TRUE(uploader.Upload(scene).ok());

  Scene moved(std::move(scene));
  EXPECT_FALSE(moved.nodes.empty());
  EXPECT_TRUE(scene.nodes.empty());  // NOLINT(bugprone-use-after-move)
}

TEST_F(GltfSceneImporterTest, SceneMoveAssign) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  ASSERT_TRUE(importer.Load(scene, kWaterBottle).ok());
  ASSERT_TRUE(uploader.Upload(scene).ok());

  Scene other;
  other = std::move(scene);
  EXPECT_FALSE(other.nodes.empty());
  EXPECT_TRUE(scene.nodes.empty());  // NOLINT(bugprone-use-after-move)
}

TEST_F(GltfSceneImporterTest, MeshMoveConstruct) {
  ASSERT_NO_FATAL_FAILURE(CompileShader());
  ASSERT_TRUE(importer.Load(scene, kWaterBottle).ok());
  ASSERT_TRUE(uploader.Upload(scene).ok());

  Mesh& source = *scene.nodes[0]->mesh;
  const uint32_t kVao = source.vao;
  Mesh moved(std::move(source));
  EXPECT_EQ(moved.vao, kVao);
  EXPECT_EQ(source.vao, 0u);  // NOLINT(bugprone-use-after-move)
}

}  // namespace Mgtt::Rendering::Test
#endif
