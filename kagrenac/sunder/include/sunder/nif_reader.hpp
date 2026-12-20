#pragma once

/**
 * @file sunder/include/sunder/nif_reader.hpp
 * @brief Reader interface for Bethesda NIF files.
 */


#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>
#include "sunder/nif_structs.hpp"

namespace sunder::nif {

enum class Endian : uint8_t { Little, Big };

class Reader {
public:
    Reader() = default;
    Reader(const uint8_t* data, size_t size, Endian endian = Endian::Little);
    explicit Reader(const std::vector<uint8_t>& data, Endian endian = Endian::Little);

    size_t tell() const noexcept;
    size_t size() const noexcept;
    size_t remaining() const noexcept;
    const uint8_t* data() const noexcept;
    Endian endian() const noexcept;

    bool seek(size_t absolute);
    bool skip(size_t bytes);
    Reader subreader(size_t bytes) const;

    bool u8(uint8_t& value);
    bool i8(int8_t& value);
    bool u16(uint16_t& value);
    bool i16(int16_t& value);
    bool u32(uint32_t& value);
    bool i32(int32_t& value);
    bool u64(uint64_t& value);
    bool i64(int64_t& value);
    bool f32(float& value);
    bool f64(double& value);

    bool boolean(bool& value, bool wide = true);
    bool sized_string(std::string& value, size_t max_length = 1024 * 1024);
    bool c_string(std::string& value, size_t max_length = 1024 * 1024);
    bool line_string(std::string& value, size_t max_length = 4096);
    bool bytes(std::vector<uint8_t>& value, size_t count);

    bool vec2(Vector2& value);
    bool vec3(Vector3& value);
    bool vec4(Vector4& value);
    bool color3(Color3& value);
    bool color4(Color4& value);
    bool matrix33(Matrix33& value);
    bool transform(NiTransform& value);
    bool quaternion(Quaternion& value);

    std::string error() const;
    void set_error(std::string message);
    bool ok() const noexcept;

private:
    const uint8_t* data_ = nullptr;
    size_t size_ = 0;
    size_t pos_ = 0;
    Endian endian_ = Endian::Little;
    std::string error_;

    template <typename T> bool read_integral(T& value);
};

} // namespace sunder::nif
