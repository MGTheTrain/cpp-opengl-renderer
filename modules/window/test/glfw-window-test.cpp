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

#ifdef MGTT_WINDOW_TEST
#include <glfw-context.h>
#include <glfw-window.h>
#include <gtest/gtest.h>

#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>

namespace Mgtt::Window::Test {

namespace {

constexpr uint32_t kWidth = 800;
constexpr uint32_t kHeight = 600;

// SetWindowSize is a request: X11/Wayland window managers apply it
// asynchronously. Pump events until it takes effect or ~0.5 s pass.
bool WaitForWindowSize(const GlfwWindow& window, int width, int height) {
  for (int attempt = 0; attempt < 50; ++attempt) {
    auto [currentWidth, currentHeight] = window.GetWindowSize();
    if (currentWidth == width && currentHeight == height) {
      return true;
    }
    glfwWaitEventsTimeout(0.01);
  }
  return false;
}

void KeyCallback(GLFWwindow*, int, int, int, int) {}
void ScrollCallback(GLFWwindow*, double, double) {}
void FramebufferSizeCallback(GLFWwindow*, int, int) {}

}  // namespace

class GlfwWindowTest : public ::testing::Test {
 protected:
  // Created here instead of during static initialisation: a missing display
  // becomes a skip instead of std::terminate before main().
  static void SetUpTestSuite() {
    auto result = GlfwContext::Create();
    if (result.err()) {
      initError = result.error();
      return;
    }
    context.emplace(std::move(result.value()));
  }

  static void TearDownTestSuite() { context.reset(); }

  // Each test gets its own window so tests are independent of execution
  // order (--gtest_shuffle) and of resizes done by other tests.
  void SetUp() override {
    if (!context) {
      GTEST_SKIP() << "GLFW unavailable: " << initError;
    }
    auto result = GlfwWindow::Create(*context, "test-window", kWidth, kHeight);
    ASSERT_TRUE(result.ok()) << result.error();
    window.emplace(std::move(result.value()));
  }

  inline static std::optional<GlfwContext> context;
  inline static std::string initError;
  std::optional<GlfwWindow> window;
};

// --- Creation ---------------------------------------------------------------

TEST_F(GlfwWindowTest, CreateReturnsValidHandleAndMakesContextCurrent) {
  EXPECT_NE(window->GetWindow(), nullptr);
  EXPECT_EQ(glfwGetCurrentContext(), window->GetWindow());
}

TEST_F(GlfwWindowTest, CreateRejectsZeroDimensions) {
  EXPECT_TRUE(GlfwWindow::Create(*context, "w", 0, kHeight).err());
  EXPECT_TRUE(GlfwWindow::Create(*context, "w", kWidth, 0).err());
}

TEST_F(GlfwWindowTest, CreateRejectsDimensionsAboveIntMax) {
  constexpr auto kTooLarge = std::numeric_limits<uint32_t>::max();
  EXPECT_TRUE(GlfwWindow::Create(*context, "w", kTooLarge, kHeight).err());
  EXPECT_TRUE(GlfwWindow::Create(*context, "w", kWidth, kTooLarge).err());
}

TEST_F(GlfwWindowTest, CreateAcceptsEmptyTitle) {
  EXPECT_TRUE(GlfwWindow::Create(*context, "", kWidth, kHeight).ok());
}

// --- Context lifetime -------------------------------------------------------

TEST_F(GlfwWindowTest, MovedFromContextIsRejected) {
  auto result = GlfwContext::Create();
  ASSERT_TRUE(result.ok()) << result.error();
  GlfwContext source = std::move(result.value());
  GlfwContext target = std::move(source);

  EXPECT_FALSE(source.IsInitialized());  // NOLINT(bugprone-use-after-move)
  EXPECT_TRUE(target.IsInitialized());
  EXPECT_TRUE(GlfwWindow::Create(source, "w", kWidth, kHeight).err());
}

TEST_F(GlfwWindowTest, DestroyingSecondContextKeepsGlfwAlive) {
  {
    auto second = GlfwContext::Create();
    ASSERT_TRUE(second.ok()) << second.error();
  }  // ref count drops back to 1: glfwTerminate() must not run

  auto result = GlfwWindow::Create(*context, "after", kWidth, kHeight);
  ASSERT_TRUE(result.ok()) << result.error();
  EXPECT_FALSE(window->WindowShouldClose());
}

// --- Move semantics ---------------------------------------------------------

TEST_F(GlfwWindowTest, MoveConstructionTransfersHandle) {
  GLFWwindow* const kHandle = window->GetWindow();
  GlfwWindow moved(std::move(*window));
  EXPECT_EQ(moved.GetWindow(), kHandle);
  EXPECT_EQ(window->GetWindow(), nullptr);  // NOLINT(bugprone-use-after-move)
}

TEST_F(GlfwWindowTest, MoveAssignmentReplacesHandle) {
  auto other = GlfwWindow::Create(*context, "other", 400, 300);
  ASSERT_TRUE(other.ok()) << other.error();
  GLFWwindow* const kOtherHandle = other.value().GetWindow();

  *window = std::move(other.value());
  EXPECT_EQ(window->GetWindow(), kOtherHandle);
  EXPECT_EQ(other.value().GetWindow(), nullptr);
}

TEST_F(GlfwWindowTest, SelfMoveAssignmentKeepsHandle) {
  GLFWwindow* const kHandle = window->GetWindow();
  GlfwWindow& alias = *window;
  *window = std::move(alias);
  EXPECT_EQ(window->GetWindow(), kHandle);
}

// --- Size -------------------------------------------------------------------

TEST_F(GlfwWindowTest, InitialWindowSizeMatchesRequest) {
  EXPECT_TRUE(WaitForWindowSize(*window, kWidth, kHeight));
}

TEST_F(GlfwWindowTest, FramebufferIsAtLeastWindowSize) {
  auto [winWidth, winHeight] = window->GetWindowSize();
  auto [fbWidth, fbHeight] = window->GetFramebufferSize();
  EXPECT_GE(fbWidth, winWidth);  // larger on HiDPI / Retina
  EXPECT_GE(fbHeight, winHeight);
}

TEST_F(GlfwWindowTest, SetWindowSizeResizes) {
  ASSERT_TRUE(window->SetWindowSize(640, 480).ok());
  EXPECT_TRUE(WaitForWindowSize(*window, 640, 480));
}

TEST_F(GlfwWindowTest, SetWindowSizeRejectsInvalidDimensions) {
  EXPECT_TRUE(window->SetWindowSize(0, 480).err());
  EXPECT_TRUE(
      window->SetWindowSize(std::numeric_limits<uint32_t>::max(), 480).err());
}

// --- Callbacks & events -----------------------------------------------------

TEST_F(GlfwWindowTest, CallbacksAreInstalled) {
  window->SetKeyCallback(KeyCallback);
  window->SetScrollCallback(ScrollCallback);
  window->SetFramebufferSizeCallback(FramebufferSizeCallback);

  // glfwSet*Callback returns the previously installed callback.
  EXPECT_EQ(glfwSetKeyCallback(window->GetWindow(), nullptr), &KeyCallback);
  EXPECT_EQ(glfwSetScrollCallback(window->GetWindow(), nullptr),
            &ScrollCallback);
  EXPECT_EQ(glfwSetFramebufferSizeCallback(window->GetWindow(), nullptr),
            &FramebufferSizeCallback);
}

TEST_F(GlfwWindowTest, SwapBuffersAndPollEventsKeepsWindowOpen) {
  window->SwapBuffersAndPollEvents();
  EXPECT_FALSE(window->WindowShouldClose());
}

TEST_F(GlfwWindowTest, WindowShouldCloseReflectsCloseFlag) {
  EXPECT_FALSE(window->WindowShouldClose());
  glfwSetWindowShouldClose(window->GetWindow(), GLFW_TRUE);
  EXPECT_TRUE(window->WindowShouldClose());
}

// --- Multiple windows -------------------------------------------------------

TEST_F(GlfwWindowTest, SecondWindowTakesCurrentContextUntilSwitchedBack) {
  auto second = GlfwWindow::Create(*context, "second", 400, 400);
  ASSERT_TRUE(second.ok()) << second.error();
  EXPECT_EQ(glfwGetCurrentContext(), second.value().GetWindow());

  window->MakeContextCurrent();
  EXPECT_EQ(glfwGetCurrentContext(), window->GetWindow());
}

}  // namespace Mgtt::Window::Test
#endif
