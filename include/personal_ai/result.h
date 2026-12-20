#pragma once

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace personal_ai {

template <typename T>
class Result {
public:
    static Result from_value(T value) {
        return Result(std::move(value), std::string{});
    }

    static Result from_error(std::string message) {
        return Result(std::nullopt, std::move(message));
    }

    bool ok() const {
        return value_.has_value();
    }

    T& get() {
        if (!value_) {
            throw std::logic_error(error_);
        }
        return *value_;
    }

    const T& get() const {
        if (!value_) {
            throw std::logic_error(error_);
        }
        return *value_;
    }

    const std::string& error() const {
        return error_;
    }

private:
    Result(std::optional<T> value, std::string error)
        : value_(std::move(value)), error_(std::move(error)) {}

    std::optional<T> value_;
    std::string error_;
};

template <>
class Result<void> {
public:
    static Result success() {
        return Result(true, std::string{});
    }

    static Result from_error(std::string message) {
        return Result(false, std::move(message));
    }

    bool ok() const {
        return ok_;
    }

    void get() const {
        if (!ok_) {
            throw std::logic_error(error_);
        }
    }

    const std::string& error() const {
        return error_;
    }

private:
    Result(bool ok, std::string error)
        : ok_(ok), error_(std::move(error)) {}

    bool ok_;
    std::string error_;
};

}
