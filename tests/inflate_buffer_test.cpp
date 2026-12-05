#include "inflate_buffer.hpp"

#include <array>
#include <string_view>

int main() {
    // zlib streams containing "hello" and an empty payload.
    constexpr Bytef hello[]{0x78, 0x9c, 0xcb, 0x48, 0xcd, 0xc9, 0xc9, 0x07, 0x00, 0x06, 0x2c, 0x02, 0x15};
    constexpr Bytef empty[]{0x78, 0x9c, 0x03, 0x00, 0x00, 0x00, 0x00, 0x01};
    std::array<Bytef, 8> output{};
    uLongf size = output.size();
    if (kagrenac::inflate_buffer(output.data(), &size, hello, sizeof(hello)) != Z_OK ||
        std::string_view(reinterpret_cast<const char*>(output.data()), size) != "hello")
        return 1;

    size = 4;
    if (kagrenac::inflate_buffer(output.data(), &size, hello, sizeof(hello)) != Z_BUF_ERROR)
        return 1;

    size = 0;
    if (kagrenac::inflate_buffer(nullptr, &size, empty, sizeof(empty)) != Z_OK || size != 0)
        return 1;

    size = output.size();
    return kagrenac::inflate_buffer(output.data(), &size, hello, sizeof(hello) - 1) == Z_DATA_ERROR ? 0 : 1;
}
