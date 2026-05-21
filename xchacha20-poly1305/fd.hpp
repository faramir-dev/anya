#pragma once

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#include <cerrno>
#include <filesystem>
#include <system_error>
#include <utility>


// RAII wrapper for POSIX file descriptors
class FD {
private:
    int fd_;

    // Private constructors
    constexpr FD() noexcept
        : fd_(-1)
    {}

    constexpr explicit FD(int fd) noexcept
        : fd_(fd)
    {}

public:
    // Non-copyable
    FD(const FD&) = delete;
    FD& operator=(const FD&) = delete;

    // Movable
    FD(FD&& other) noexcept
        : fd_(std::exchange(other.fd_, -1))
    {}

    FD& operator=(FD&& other) noexcept {
        if (this != &other) {
            // Close current fd if valid
            if (fd_ != -1) {
                ::close(fd_);
            }
            // Move from other
            fd_ = std::exchange(other.fd_, -1);
        }
        return *this;
    }

    // Factory methods for opening files
    [[nodiscard]] static FD open(const std::filesystem::path& path, int flags) {
        int fd = ::open(path.c_str(), flags);
        if (fd == -1) {
            throw std::system_error(errno, std::generic_category(),
                                    std::format("Failed to open: {}", path.string()));
        }
        return FD{fd};
    }

    [[nodiscard]] static FD open(const std::filesystem::path& path, int flags, mode_t mode) {
        int fd = ::open(path.c_str(), flags, mode);
        if (fd == -1) {
            throw std::system_error(errno, std::generic_category(),
                                    std::format("Failed to open: {}", path.string()));
        }
        return FD{fd};
    }

    // Get the underlying file descriptor
    [[nodiscard]] constexpr int get() const noexcept {
        return fd_;
    }

    [[nodiscard]] constexpr int operator*() const noexcept {
        return fd_;
    }

    // Check if the file descriptor is valid
    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return fd_ != -1;
    }

    [[nodiscard]] constexpr explicit operator bool() const noexcept {
        return is_valid();
    }

    // Release ownership of the file descriptor
    [[nodiscard]] constexpr int release() noexcept {
        return std::exchange(fd_, -1);
    }

    ~FD() noexcept {
        if (fd_ != -1) {
            ::close(fd_);
        }
    }
};
