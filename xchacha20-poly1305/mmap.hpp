#pragma once

#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>

#include <cerrno>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <format>
#include <span>
#include <system_error>
#include <type_traits>
#include <utility>

#include "fd.hpp"

// RAII wrapper for memory-mapped files
class MMap {
private:
    void* ptr_;
    size_t size_;

    // Private constructors
    constexpr MMap() noexcept
        : ptr_(nullptr),
          size_(0)
    {}

    constexpr MMap(void* ptr, size_t size) noexcept
        : ptr_(ptr),
          size_(size)
    {}

public:
    // Non-copyable
    MMap(const MMap&) = delete;
    MMap& operator=(const MMap&) = delete;

    // Movable
    MMap(MMap&& other) noexcept
        : ptr_(std::exchange(other.ptr_, nullptr)),
          size_(std::exchange(other.size_, 0))
    {}

    MMap& operator=(MMap&& other) noexcept {
        if (this != &other) {
            // Unmap current mapping if valid
            if (ptr_ != nullptr) {
                ::munmap(ptr_, size_);
            }
            // Move from other
            ptr_ = std::exchange(other.ptr_, nullptr);
            size_ = std::exchange(other.size_, 0);
        }
        return *this;
    }

    // Low-level mmap wrapper
    [[nodiscard]] static MMap memory(void* addr, size_t length, int prot, int flags, int fd, off_t offset) {
        void* ptr = ::mmap(addr, length, prot, flags, fd, offset);
        if (ptr == MAP_FAILED) {
            throw std::system_error(errno, std::generic_category(), "mmap failed");
        }
        return MMap{ptr, length};
    }

    // Open existing file for reading (memory-mapped)
    [[nodiscard]] static MMap open(const std::filesystem::path& filepath) {
        auto fd = FD::open(filepath, O_RDONLY);

        struct stat fileStats;
        if (fstat(*fd, &fileStats) == -1) {
            throw std::system_error(errno, std::generic_category(),
                                    std::format("fstat failed for: {}", filepath.string()));
        }

        off_t filesize = fileStats.st_size;
        if (filesize < 0) {
            throw std::runtime_error(std::format("File size is negative: {}", filepath.string()));
        }

        if (filesize == 0) {
            // Empty file - return empty mapping
            return MMap{};
        }

        void* ptr = ::mmap(nullptr, filesize, PROT_READ, get_mmap_flags(filesize), *fd, 0);
        if (ptr == MAP_FAILED) {
            throw std::system_error(errno, std::generic_category(),
                                    std::format("mmap failed for: {}", filepath.string()));
        }

        return MMap{ptr, static_cast<size_t>(filesize)};
    }

    // Create new file for writing (memory-mapped)
    // Fails with EEXIST if the file already exists, unless overwrite is true
    [[nodiscard]] static MMap create(const std::filesystem::path& filepath, size_t filesize,
                                     bool overwrite = false) {
        const int flags = O_RDWR | O_CREAT | (overwrite ? O_TRUNC : O_EXCL);
        auto fd = FD::open(filepath, flags, 0644);

        if (ftruncate(*fd, filesize) == -1) {
            throw std::system_error(errno, std::generic_category(),
                                    std::format("ftruncate failed for: {}", filepath.string()));
        }

        if (filesize == 0) {
            // Empty file - return empty mapping
            return MMap{};
        }

        void* ptr = ::mmap(nullptr, filesize, PROT_READ | PROT_WRITE, get_mmap_flags(filesize), *fd, 0);
        if (ptr == MAP_FAILED) {
            throw std::system_error(errno, std::generic_category(),
                                    std::format("mmap failed for: {}", filepath.string()));
        }

        return MMap{ptr, filesize};
    }

    // Access as byte pointer
    template<typename Self>
    [[nodiscard]] auto data(this Self&& self) noexcept {
        using ReturnType = std::conditional_t<
            std::is_const_v<std::remove_reference_t<Self>>,
            const std::byte*,
            std::byte*
        >;
        return static_cast<ReturnType>(self.ptr_);
    }

    // Access as uint8_t pointer for compatibility
    template<typename Self>
    [[nodiscard]] auto ptr(this Self&& self) noexcept {
        using ReturnType = std::conditional_t<
            std::is_const_v<std::remove_reference_t<Self>>,
            const uint8_t*,
            uint8_t*
        >;
        return static_cast<ReturnType>(self.ptr_);
    }

    template<typename Self>
    [[nodiscard]] auto operator*(this Self&& self) noexcept {
        return self.ptr();
    }

    // Get size
    [[nodiscard]] constexpr size_t size() const noexcept {
        return size_;
    }

    [[nodiscard]] constexpr size_t operator+() const noexcept {
        return size();
    }

    // Get as span of bytes
    template<typename Self>
    [[nodiscard]] auto as_span(this Self&& self) noexcept {
        using ByteType = std::conditional_t<
            std::is_const_v<std::remove_reference_t<Self>>,
            const std::byte,
            std::byte
        >;
        return std::span<ByteType>{self.data(), self.size_};
    }

    // Check if mapping is valid
    [[nodiscard]] constexpr bool is_valid() const noexcept {
        return ptr_ != nullptr;
    }

    [[nodiscard]] constexpr explicit operator bool() const noexcept {
        return is_valid();
    }

    ~MMap() noexcept {
        if (ptr_ != nullptr) {
            ::munmap(ptr_, size_);
        }
    }

private:
    static constexpr int get_mmap_flags(size_t filesize) noexcept {
        (void)filesize;

        int flags = MAP_SHARED;
#ifdef __APPLE__
        // macOS-specific: prevent caching for large sequential reads
        if (filesize > 10'485'760uz) { // > 10MB
            flags |= MAP_NOCACHE;
        }
#elif defined(__linux__)
        // Linux-specific: pre-fault pages for better performance
        flags |= MAP_POPULATE;
#endif
        return flags;
    }
};
