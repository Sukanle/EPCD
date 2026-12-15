/*
 * Copyright 2026 Sukanle(https://github.com/Sukanle)
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

module;

#include <assert.h>
#if defined(SKL_EPCD_PROFILE_C)
#  include <new>
#endif

export module skl.epcd:result;

import std.compat;
import :error;
import :status;

export namespace skl::epcd {

#if defined(SKL_EPCD_PROFILE_C)

template<class T>
class Result final {
public:
    using value_type = T;
    using error_type = Error;

    Result(T value)
        : _has_value(true) {
        ::new (static_cast<void *>(&_storage.value)) T(std::move(value));
    }

    Result(Error error) noexcept
        : _has_value(false) {
        ::new (static_cast<void *>(&_storage.error)) Error(error);
    }

    Result(const Result &other)
        : _has_value(other._has_value) {
        if (_has_value) {
            ::new (static_cast<void *>(&_storage.value)) T(other._storage.value);
        } else {
            ::new (static_cast<void *>(&_storage.error)) Error(other._storage.error);
        }
    }

    Result(Result &&other) noexcept(std::is_nothrow_move_constructible<T>::value)
        : _has_value(other._has_value) {
        if (_has_value) {
            ::new (static_cast<void *>(&_storage.value)) T(std::move(other._storage.value));
        } else {
            ::new (static_cast<void *>(&_storage.error)) Error(other._storage.error);
        }
    }

    Result &operator=(const Result &other) {
        if (this != &other) {
            destroy();
            _has_value = other._has_value;
            if (_has_value) {
                ::new (static_cast<void *>(&_storage.value)) T(other._storage.value);
            } else {
                ::new (static_cast<void *>(&_storage.error)) Error(other._storage.error);
            }
        }
        return *this;
    }

    Result &operator=(Result &&other) noexcept(std::is_nothrow_move_constructible<T>::value) {
        if (this != &other) {
            destroy();
            _has_value = other._has_value;
            if (_has_value) {
                ::new (static_cast<void *>(&_storage.value)) T(std::move(other._storage.value));
            } else {
                ::new (static_cast<void *>(&_storage.error)) Error(other._storage.error);
            }
        }
        return *this;
    }

    ~Result() { destroy(); }

    [[nodiscard]] bool has_value() const noexcept { return _has_value; }

    [[nodiscard]] explicit operator bool() const noexcept { return _has_value; }

    [[nodiscard]] T &value() & {
        assert(_has_value);
        return _storage.value;
    }

    [[nodiscard]] const T &value() const & {
        assert(_has_value);
        return _storage.value;
    }

    [[nodiscard]] T &&value() && {
        assert(_has_value);
        return std::move(_storage.value);
    }

    // Precondition: !has_value().
    [[nodiscard]] Error error() const noexcept {
        assert(!_has_value);
        return _has_value ? Error{} : _storage.error;
    }

    template<class U>
    [[nodiscard]] T value_or(U &&fallback) const & {
        return _has_value ? _storage.value : static_cast<T>(std::forward<U>(fallback));
    }

    template<class F>
    [[nodiscard]] auto map(F &&f) && -> Result<std::decay_t<std::invoke_result_t<F, T &&>>> {
        using U = std::decay_t<std::invoke_result_t<F, T &&>>;
        if (!_has_value) return Result<U>{error()};
        if constexpr (std::is_void_v<U>) {
            std::forward<F>(f)(std::move(_storage.value));
            return Result<U>::success();
        } else {
            return Result<U>{std::forward<F>(f)(std::move(_storage.value))};
        }
    }

    template<class F>
    [[nodiscard]] auto and_then(F &&f) && -> std::invoke_result_t<F, T &&> {
        using R = std::invoke_result_t<F, T &&>;
        if (!_has_value) return R{error()};
        return std::forward<F>(f)(std::move(_storage.value));
    }

private:
    union Storage {
        T value;
        Error error;

        Storage() noexcept {}
        ~Storage() noexcept {}
    } _storage;
    bool _has_value;

    void destroy() noexcept {
        if (_has_value) {
            _storage.value.~T();
        } else {
            _storage.error.~Error();
        }
    }
};

#else

template<class T>
class Result final {
public:
    using value_type = T;
    using error_type = Error;

    Result(T value)
        : _storage(std::in_place_index<0>, std::move(value)) {}

    Result(Error error)
        : _storage(std::in_place_index<1>, error) {}

    [[nodiscard]] bool has_value() const noexcept { return _storage.index() == 0; }

    [[nodiscard]] explicit operator bool() const noexcept { return has_value(); }

    [[nodiscard]] T &value() & {
        assert(has_value());
        return std::get<0>(_storage);
    }

    [[nodiscard]] const T &value() const & {
        assert(has_value());
        return std::get<0>(_storage);
    }

    [[nodiscard]] T &&value() && {
        assert(has_value());
        return std::get<0>(std::move(_storage));
    }

    // Precondition: !has_value().
    [[nodiscard]] Error error() const noexcept {
        assert(!has_value());
        return has_value() ? Error{} : std::get<1>(_storage);
    }

    template<class U>
    [[nodiscard]] T value_or(U &&fallback) const & {
        return has_value() ? std::get<0>(_storage) : static_cast<T>(std::forward<U>(fallback));
    }

    template<class F>
    [[nodiscard]] auto map(F &&f) && -> Result<std::decay_t<std::invoke_result_t<F, T &&>>> {
        using U = std::decay_t<std::invoke_result_t<F, T &&>>;
        if (!has_value()) return Result<U>{error()};
        if constexpr (std::is_void_v<U>) {
            std::forward<F>(f)(std::move(value()));
            return Result<U>::success();
        } else {
            return Result<U>{std::forward<F>(f)(std::move(value()))};
        }
    }

    template<class F>
    [[nodiscard]] auto and_then(F &&f) && -> std::invoke_result_t<F, T &&> {
        using R = std::invoke_result_t<F, T &&>;
        if (!has_value()) return R{error()};
        return std::forward<F>(f)(std::move(value()));
    }

private:
    std::variant<T, Error> _storage;
};

#endif

template<>
class Result<void> final {
public:
    using value_type = void;
    using error_type = Error;

    Result() noexcept = default;   // uninitialized failure

    [[nodiscard]] static Result success() noexcept { return Result{Status::success()}; }

    Result(Status status) noexcept
        : _status{status} {}

    Result(Error error) noexcept
        : _status{error} {}

    [[nodiscard]] bool has_value() const noexcept { return _status.ok(); }

    [[nodiscard]] explicit operator bool() const noexcept { return has_value(); }

    [[nodiscard]] constexpr operator Status() const noexcept { return _status; }

    void value() const noexcept { assert(has_value()); }

    // Precondition: !has_value().
    [[nodiscard]] Error error() const noexcept { return _status.error(); }

    template<class F>
    [[nodiscard]] auto map(F &&f) && -> Result<std::decay_t<std::invoke_result_t<F>>> {
        using U = std::decay_t<std::invoke_result_t<F>>;
        if (!has_value()) return Result<U>{error()};
        if constexpr (std::is_void_v<U>) {
            std::forward<F>(f)();
            return Result<U>::success();
        } else {
            return Result<U>{std::forward<F>(f)()};
        }
    }

    template<class F>
    [[nodiscard]] auto and_then(F &&f) && -> std::invoke_result_t<F> {
        using R = std::invoke_result_t<F>;
        if (!has_value()) return R{error()};
        return std::forward<F>(f)();
    }

private:
    Status _status{};
};



}   // namespace skl::epcd

export namespace skl::epcd::detail {

// Moves the value out of a successful Result. EPCD_TRY expands to this helper,
// so the macro header needs no standard include and only works after
// `import skl.epcd`.
template<class T>
[[nodiscard]] constexpr T &&take_value(Result<T> &result) noexcept {
    return std::move(result).value();
}

}   // namespace skl::epcd::detail
