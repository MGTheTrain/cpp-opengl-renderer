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

#pragma once

#include <aabb.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <glm/glm.hpp>
#include <initializer_list>
#include <string>
#include <string_view>

namespace Mgtt::Rendering {

/**
 * @brief True if any of the values is greater than zero (e.g. "is any of
 * these GL ids allocated?").
 */
[[nodiscard]] constexpr bool HasValuesGreaterThanZero(
    std::initializer_list<uint32_t> values) noexcept {
  for (const uint32_t kValue : values) {
    if (kValue > 0) {
      return true;
    }
  }
  return false;
}

/**
 * @brief Case-insensitive check whether `path` ends with one of
 * `extensions`, each given with its dot (e.g. ".gltf").
 */
[[nodiscard]] inline bool HasExtension(
    std::string_view path, std::initializer_list<std::string_view> extensions) {
  const auto kEqualsIgnoreCase = [](char lhs, char rhs) {
    return std::tolower(static_cast<unsigned char>(lhs)) ==
           std::tolower(static_cast<unsigned char>(rhs));
  };
  for (const std::string_view kExtension : extensions) {
    if (path.size() >= kExtension.size() &&
        std::equal(kExtension.begin(), kExtension.end(),
                   path.end() - kExtension.size(), kEqualsIgnoreCase)) {
      return true;
    }
  }
  return false;
}

/**
 * @brief Directory part of `path` including the trailing separator, or an
 * empty string if `path` has no directory.
 */
[[nodiscard]] inline std::string ParentDirectory(std::string_view path) {
  const size_t kSeparator = path.find_last_of("\\/");
  return kSeparator == std::string_view::npos
             ? std::string{}
             : std::string(path.substr(0, kSeparator + 1));
}

/**
 * @brief Derive center and scale from the box's min/max.
 *
 * scale is the largest extent, so flat models (e.g. a plane with zero
 * height) still get their real size. Empty or invalid boxes get center 0
 * and scale 1.
 */
inline void UpdateCenterAndScale(AABB& aabb) {
  const glm::vec3 kExtent = aabb.max - aabb.min;
  const float kLargest = std::max({kExtent.x, kExtent.y, kExtent.z});
  if (!std::isfinite(kLargest) || kLargest <= 0.0f) {
    aabb.center = glm::vec3(0.0f);
    aabb.scale = 1.0f;
    return;
  }
  aabb.center = (aabb.min + aabb.max) * 0.5f;
  aabb.scale = kLargest;
}

}  // namespace Mgtt::Rendering
