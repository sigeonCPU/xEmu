#pragma once
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

namespace xemu {
class Ram {
public:
    static constexpr std::size_t default_size = 1024 * 1024;
    explicit Ram(std::size_t size = default_size);
    [[nodiscard]] std::size_t size() const noexcept;
    [[nodiscard]] std::uint8_t read8(std::size_t address) const;
    void write8(std::size_t address, std::uint8_t value);
    void clear() noexcept;
    // Empty data is valid at any address up to and including size().
    // Throws std::out_of_range before changing memory if the range is invalid.
    void load(std::size_t address, std::span<const std::uint8_t> data);
private:
    std::vector<std::uint8_t> bytes_;
};
}
