#pragma once

#include <unistd.h>

#include <cerrno>
#include <filesystem>
#include <format>
#include <system_error>
#include <utility>


// RAII and static wrapper for POSIX file removal
class RM {
private:
    std::filesystem::path path_;
    bool active_ = false;

    RM() noexcept = default;

public:
    explicit RM(std::filesystem::path path) noexcept
        : path_(std::move(path)),
          active_(true)
    {}

    // Non-copyable
    RM(const RM&) = delete;
    RM& operator=(const RM&) = delete;

    // Movable
    RM(RM&& other) noexcept
        : path_(std::move(other.path_)),
          active_(std::exchange(other.active_, false))
    {}

    RM& operator=(RM&& other) noexcept {
        if (this != &other) {
            if (active_ && !path_.empty()) {
                ::unlink(path_.c_str());
            }
            path_ = std::move(other.path_);
            active_ = std::exchange(other.active_, false);
        }
        return *this;
    }

    // Remove a file immediately using POSIX unlink
    static void unlink(const std::filesystem::path& path) {
        if (::unlink(path.c_str()) == -1) {
            throw std::system_error(errno, std::generic_category(),
                                    std::format("Failed to remove: {}", path.string()));
        }
    }

    static void remove(const std::filesystem::path& path) {
        unlink(path);
    }

    // Check if scheduled removal is active
    [[nodiscard]] bool is_valid() const noexcept {
        return active_ && !path_.empty();
    }

    [[nodiscard]] explicit operator bool() const noexcept {
        return is_valid();
    }

    // Cancel scheduled removal
    void release() noexcept {
        active_ = false;
        path_.clear();
    }

    ~RM() noexcept {
        if (active_ && !path_.empty()) {
            ::unlink(path_.c_str());
        }
    }
};
