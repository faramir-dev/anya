#pragma once

#include <sys/stat.h>
#include <sys/types.h>

#include <cerrno>
#include <filesystem>
#include <format>
#include <optional>
#include <system_error>


// Wrapper for POSIX stat
class Stat {
private:
    struct stat st_;

    // Private constructor
    constexpr explicit Stat(const struct stat& st) noexcept
        : st_(st)
    {}

public:
    // Factory method: stat an existing file (follows symlinks)
    [[nodiscard]] static Stat file(const std::filesystem::path& path) {
        struct stat st;
        if (::stat(path.c_str(), &st) == -1) {
            throw std::system_error(errno, std::generic_category(),
                                    std::format("stat failed for: {}", path.string()));
        }
        return Stat{st};
    }

    // Same as file(), but returns nullopt if the file does not exist
    [[nodiscard]] static std::optional<Stat> file_if_exists(const std::filesystem::path& path) {
        struct stat st;
        if (::stat(path.c_str(), &st) == -1) {
            if (errno == ENOENT) {
                return std::nullopt;
            }
            throw std::system_error(errno, std::generic_category(),
                                    std::format("stat failed for: {}", path.string()));
        }
        return Stat{st};
    }

    // Get the underlying stat structure
    [[nodiscard]] constexpr const struct stat& get() const noexcept {
        return st_;
    }

    [[nodiscard]] constexpr const struct stat& operator*() const noexcept {
        return st_;
    }

    // Check if this is a regular file
    [[nodiscard]] bool is_regular_file() const noexcept {
        return S_ISREG(st_.st_mode);
    }

    // Check if both refer to the same file (device and inode match).
    // Catches identical paths, relative/absolute aliases, symlinks and hard links.
    [[nodiscard]] constexpr bool same_file(const Stat& other) const noexcept {
        return st_.st_dev == other.st_.st_dev && st_.st_ino == other.st_.st_ino;
    }
};
