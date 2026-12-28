/**
 * @file sunder/src/nif_reader.cpp
 * @brief nif reader.
 */

#include "sunder/nif_reader.hpp"
#include <algorithm>
#include <cstring>
#include <limits>

namespace sunder::nif {

Reader::Reader(const uint8_t* data, size_t size, Endian endian)
    : data_(data), size_(size), endian_(endian) {}

Reader::Reader(const std::vector<uint8_t>& data, Endian endian)
    : Reader(data.data(), data.size(), endian) {}

size_t Reader::tell() const noexcept { return pos_; }
size_t Reader::size() const noexcept { return size_; }
size_t Reader::remaining() const noexcept { return pos_ <= size_ ? size_ - pos_ : 0; }
const uint8_t* Reader::data() const noexcept { return data_; }
Endian Reader::endian() const noexcept { return endian_; }

bool Reader::seek(size_t absolute) {
    if (absolute > size_) { set_error("seek beyond reader bounds"); return false; }
    pos_ = absolute;
    return true;
}

bool Reader::skip(size_t bytes) {
    if (bytes > remaining()) { set_error("read beyond reader bounds"); return false; }
    pos_ += bytes;
    return true;
}

Reader Reader::subreader(size_t bytes) const {
    if (bytes > remaining()) bytes = remaining();
    Reader out(data_ + pos_, bytes, endian_);
    return out;
}

template <typename T>
bool Reader::read_integral(T& value) {
    static_assert(std::is_integral_v<T>);
    if (sizeof(T) > remaining()) { set_error("truncated integer"); return false; }
    std::make_unsigned_t<T> raw = 0;
    for (size_t i = 0; i < sizeof(T); ++i) {
        const size_t shift_index = endian_ == Endian::Little ? i : (sizeof(T) - 1 - i);
        raw |= static_cast<std::make_unsigned_t<T>>(data_[pos_ + i]) << (shift_index * 8);
    }
    std::memcpy(&value, &raw, sizeof(T));
    pos_ += sizeof(T);
    return true;
}

bool Reader::u8(uint8_t& v) { if (remaining() < 1) { set_error("truncated u8"); return false; } v = data_[pos_++]; return true; }
bool Reader::i8(int8_t& v) { uint8_t x; if (!u8(x)) return false; v = static_cast<int8_t>(x); return true; }
bool Reader::u16(uint16_t& v) { return read_integral(v); }
bool Reader::i16(int16_t& v) { return read_integral(v); }
bool Reader::u32(uint32_t& v) { return read_integral(v); }
bool Reader::i32(int32_t& v) { return read_integral(v); }
bool Reader::u64(uint64_t& v) { return read_integral(v); }
bool Reader::i64(int64_t& v) { return read_integral(v); }

bool Reader::f32(float& value) {
    uint32_t raw = 0;
    if (!u32(raw)) return false;
    std::memcpy(&value, &raw, sizeof(value));
    return true;
}

bool Reader::f64(double& value) {
    uint64_t raw = 0;
    if (!u64(raw)) return false;
    std::memcpy(&value, &raw, sizeof(value));
    return true;
}

bool Reader::boolean(bool& value, bool wide) {
    if (wide) {
        uint32_t x = 0;
        if (!u32(x)) return false;
        value = x != 0;
    } else {
        uint8_t x = 0;
        if (!u8(x)) return false;
        value = x != 0;
    }
    return true;
}

bool Reader::sized_string(std::string& value, size_t max_length) {
    uint32_t length = 0;
    if (!u32(length)) return false;
    if (length > remaining() || static_cast<size_t>(length) > max_length) {
        set_error("invalid sized string length (" + std::to_string(length) + ")");
        return false;
    }
    value.assign(reinterpret_cast<const char*>(data_ + pos_), length);
    pos_ += length;
    return true;
}

bool Reader::line_string(std::string& value, size_t max_length) {
    value.clear();
    while (remaining()) {
        uint8_t c = 0;
        if (!u8(c)) return false;
        if (c == '\n' || c == 0) return true;
        value.push_back(static_cast<char>(c));
        if (value.size() >= max_length) { set_error("line string too long"); return false; }
    }
    set_error("unterminated line string");
    return false;
}

bool Reader::c_string(std::string& value, size_t max_length) {
    value.clear();
    while (remaining()) {
        uint8_t c = 0;
        if (!u8(c)) return false;
        if (c == 0) return true;
        value.push_back(static_cast<char>(c));
        if (value.size() >= max_length) { set_error("unterminated string"); return false; }
    }
    set_error("unterminated string");
    return false;
}

bool Reader::bytes(std::vector<uint8_t>& value, size_t count) {
    if (count > remaining()) { set_error("truncated byte array"); return false; }
    value.assign(data_ + pos_, data_ + pos_ + count);
    pos_ += count;
    return true;
}

bool Reader::vec2(Vector2& v) { return f32(v.x) && f32(v.y); }
bool Reader::vec3(Vector3& v) { return f32(v.x) && f32(v.y) && f32(v.z); }
bool Reader::vec4(Vector4& v) { return f32(v.x) && f32(v.y) && f32(v.z) && f32(v.w); }
bool Reader::color3(Color3& c) { return f32(c.r) && f32(c.g) && f32(c.b); }
bool Reader::color4(Color4& c) { return f32(c.r) && f32(c.g) && f32(c.b) && f32(c.a); }

bool Reader::matrix33(Matrix33& m) {
    // NIF stores the rotation row by row. m12 is row 1, column 2.
    return f32(m.m11) && f32(m.m12) && f32(m.m13) &&
           f32(m.m21) && f32(m.m22) && f32(m.m23) &&
           f32(m.m31) && f32(m.m32) && f32(m.m33);
}

bool Reader::transform(NiTransform& t) {
    return matrix33(t.Rotation) && vec3(t.Translation) && f32(t.Scale);
}

bool Reader::quaternion(Quaternion& q) {
    return f32(q.w) && f32(q.x) && f32(q.y) && f32(q.z);
}

std::string Reader::error() const { return error_; }
void Reader::set_error(std::string message) { if (error_.empty()) error_ = std::move(message); }
bool Reader::ok() const noexcept { return error_.empty(); }

} // namespace sunder::nif
