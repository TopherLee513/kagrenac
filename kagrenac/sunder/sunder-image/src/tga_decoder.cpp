/**
 * @file sunder/src/tga_decoder.cpp
 * @brief tga decoder.
 */

#include "sunder/tga_decoder.hpp"
#include <cstring>

namespace sunder {

static uint16_t read_u16_le(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

bool is_tga(const std::vector<uint8_t>& data) {
    if (data.size() < 18) return false;
    const uint8_t type = data[2];
    return type == 2 || type == 3 || type == 10 || type == 11;
}

bool decode_tga(const std::vector<uint8_t>& data,
                int& width, int& height, int& channels,
                std::vector<uint8_t>& pixels) {
    if (data.size() < 18) return false;

    const uint8_t id_len = data[0];
    const uint8_t cmap_type = data[1];
    const uint8_t img_type = data[2];
    const uint16_t cmap_len = read_u16_le(data.data() + 5);
    const uint8_t cmap_entry_size = data[7];
    width = read_u16_le(data.data() + 12);
    height = read_u16_le(data.data() + 14);
    const uint8_t bpp = data[16];
    const uint8_t descriptor = data[17];

    if (width <= 0 || height <= 0 || width > 16384 || height > 16384) return false;
    if (bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) return false;
    if (img_type != 2 && img_type != 3 && img_type != 10 && img_type != 11) return false;

    channels = 4;
    const bool rle = (img_type == 10 || img_type == 11);
    const bool top_left = (descriptor & 0x20) != 0;
    const int bytes_pp = bpp / 8;

    size_t off = 18 + id_len;
    if (cmap_type == 1)
        off += static_cast<size_t>(cmap_len) * ((cmap_entry_size + 7) / 8);
    if (off >= data.size()) return false;

    const size_t pixel_count = static_cast<size_t>(width) * static_cast<size_t>(height);
    std::vector<uint8_t> raw(pixel_count * static_cast<size_t>(bytes_pp));

    if (!rle) {
        const size_t need = raw.size();
        if (data.size() - off < need) return false;
        std::memcpy(raw.data(), data.data() + off, need);
    } else {
        size_t dst = 0;
        while (dst < raw.size() && off < data.size()) {
            const uint8_t packet = data[off++];
            const int count = (packet & 0x7F) + 1;
            if (packet & 0x80) {
                if (off + static_cast<size_t>(bytes_pp) > data.size()) return false;
                for (int i = 0; i < count && dst + static_cast<size_t>(bytes_pp) <= raw.size(); ++i) {
                    std::memcpy(raw.data() + dst, data.data() + off, static_cast<size_t>(bytes_pp));
                    dst += static_cast<size_t>(bytes_pp);
                }
                off += static_cast<size_t>(bytes_pp);
            } else {
                const size_t nbytes = static_cast<size_t>(count) * static_cast<size_t>(bytes_pp);
                if (off + nbytes > data.size() || dst + nbytes > raw.size()) return false;
                std::memcpy(raw.data() + dst, data.data() + off, nbytes);
                off += nbytes;
                dst += nbytes;
            }
        }
        if (dst < raw.size()) return false;
    }

    pixels.assign(pixel_count * 4, 0);
    for (size_t i = 0; i < pixel_count; ++i) {
        const uint8_t* p = raw.data() + i * static_cast<size_t>(bytes_pp);
        size_t di = i * 4;
        if (!top_left) {
            const int x = static_cast<int>(i % static_cast<size_t>(width));
            const int y = static_cast<int>(i / static_cast<size_t>(width));
            const int fy = height - 1 - y;
            di = (static_cast<size_t>(fy) * static_cast<size_t>(width) + static_cast<size_t>(x)) * 4;
        }

        if (bytes_pp == 1) {
            pixels[di + 0] = p[0];
            pixels[di + 1] = p[0];
            pixels[di + 2] = p[0];
            pixels[di + 3] = 255;
        } else if (bytes_pp == 2) {
            const uint16_t v = read_u16_le(p);
            pixels[di + 0] = static_cast<uint8_t>(((v >> 10) & 0x1F) * 255 / 31);
            pixels[di + 1] = static_cast<uint8_t>(((v >> 5) & 0x1F) * 255 / 31);
            pixels[di + 2] = static_cast<uint8_t>((v & 0x1F) * 255 / 31);
            pixels[di + 3] = (v & 0x8000) ? 255 : 0;
        } else if (bytes_pp == 3) {
            pixels[di + 0] = p[2];
            pixels[di + 1] = p[1];
            pixels[di + 2] = p[0];
            pixels[di + 3] = 255;
        } else {
            pixels[di + 0] = p[2];
            pixels[di + 1] = p[1];
            pixels[di + 2] = p[0];
            pixels[di + 3] = p[3];
        }
    }
    return true;
}

} // namespace sunder