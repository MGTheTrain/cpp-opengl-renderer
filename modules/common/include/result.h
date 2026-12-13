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

// NOTE: drop-in for the codebase, no C++23 (std::expected) needed
#pragma once

#include <cassert>
#include <optional>
#include <string>
#include <utility>
#include <variant>

namespace Mgtt::Common {

namespace detail {
template <typename E>
struct ErrTag {
  E value;
};
}  // namespace detail

/**
 * @brief Holds either a value or an error (like Rust's Result /
 * std::expected).
 *
 * [[nodiscard]] on the class makes every function returning a Result warn
 * when its result is ignored, without repeating the attribute everywhere.
 *
 * Calling value() on an error or error() on a success is a precondition
 * violation and is asserted in debug builds.
 */
template <typename T, typename E = std::string>
class [[nodiscard]] Result {
  std::variant<T, detail::ErrTag<E>> storage_;

  explicit Result(T val) : storage_(std::move(val)) {}
  explicit Result(detail::ErrTag<E> err) : storage_(std::move(err)) {}

 public:
  [[nodiscard]] static Result Ok(T val) { return Result(std::move(val)); }
  [[nodiscard]] static Result Err(E err) {
    return Result(detail::ErrTag<E>{std::move(err)});
  }

  [[nodiscard]] bool ok() const noexcept {
    return std::holds_alternative<T>(storage_);
  }
  [[nodiscard]] bool err() const noexcept { return !ok(); }

  [[nodiscard]] const T& value() const& {
    assert(ok() && "value() called on an error Result");
    return std::get<T>(storage_);
  }
  [[nodiscard]] T& value() & {
    assert(ok() && "value() called on an error Result");
    return std::get<T>(storage_);
  }
  // Lets `std::move(result).value()` move the value out instead of copying.
  [[nodiscard]] T&& value() && {
    assert(ok() && "value() called on an error Result");
    return std::get<T>(std::move(storage_));
  }

  [[nodiscard]] const E& error() const& {
    assert(err() && "error() called on a successful Result");
    return std::get<detail::ErrTag<E>>(storage_).value;
  }
};

template <typename E>
class [[nodiscard]] Result<void, E> {
  std::optional<E> err_;

  explicit Result() = default;
  explicit Result(E err) : err_(std::move(err)) {}

 public:
  [[nodiscard]] static Result Ok() { return Result{}; }
  [[nodiscard]] static Result Err(E err) { return Result(std::move(err)); }

  [[nodiscard]] bool ok() const noexcept { return !err_.has_value(); }
  [[nodiscard]] bool err() const noexcept { return err_.has_value(); }

  [[nodiscard]] const E& error() const& {
    assert(err() && "error() called on a successful Result");
    return *err_;
  }
};

}  // namespace Mgtt::Common
