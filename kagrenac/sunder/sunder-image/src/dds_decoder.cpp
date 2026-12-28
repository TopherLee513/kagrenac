/**
 * @file sunder/src/dds_decoder.cpp
 * @brief dds decoder.
 */

// sunder/src/dds_decoder.cpp - Fixed version
#include "sunder/dds_decoder.hpp"
#include <cstring>
#include <cmath>

namespace sunder {

constexpr uint32_t DDS_MAGIC = 0x20534444u; // "DDS "

static uint16_t read_u16_le(const uint8_t* p) {
    return static_cast<uint16_t>(p[0] | (p[1] << 8));
}

static uint32_t read_u32_le(const uint8_t* p) {
    return static_cast<uint32_t>(p[0] | (p[1] << 8) | (p[2] << 16) | (p[3] << 24));
}

static void unpack_rgb565(uint16_t c, uint8_t& r, uint8_t& g, uint8_t& b) {
    r = static_cast<uint8_t>(((c >> 11) & 0x1F) * 255 / 31);
    g = static_cast<uint8_t>(((c >> 5) & 0x3F) * 255 / 63);
    b = static_cast<uint8_t>((c & 0x1F) * 255 / 31);
}

static void decode_dxt1_block(const uint8_t* block, uint8_t out[16 * 4], bool dxt1_alpha) {
    const uint16_t c0 = read_u16_le(block);
    const uint16_t c1 = read_u16_le(block + 2);
    const uint32_t bits = read_u32_le(block + 4);

    uint8_t colors[4][4];
    unpack_rgb565(c0, colors[0][0], colors[0][1], colors[0][2]);
    colors[0][3] = 255;
    unpack_rgb565(c1, colors[1][0], colors[1][1], colors[1][2]);
    colors[1][3] = 255;

    if (c0 > c1 || !dxt1_alpha) {
        colors[2][0] = static_cast<uint8_t>((2 * colors[0][0] + colors[1][0]) / 3);
        colors[2][1] = static_cast<uint8_t>((2 * colors[0][1] + colors[1][1]) / 3);
        colors[2][2] = static_cast<uint8_t>((2 * colors[0][2] + colors[1][2]) / 3);
        colors[2][3] = 255;
        colors[3][0] = static_cast<uint8_t>((colors[0][0] + 2 * colors[1][0]) / 3);
        colors[3][1] = static_cast<uint8_t>((colors[0][1] + 2 * colors[1][1]) / 3);
        colors[3][2] = static_cast<uint8_t>((colors[0][2] + 2 * colors[1][2]) / 3);
        colors[3][3] = 255;
    } else {
        colors[2][0] = static_cast<uint8_t>((colors[0][0] + colors[1][0]) / 2);
        colors[2][1] = static_cast<uint8_t>((colors[0][1] + colors[1][1]) / 2);
        colors[2][2] = static_cast<uint8_t>((colors[0][2] + colors[1][2]) / 2);
        colors[2][3] = 255;
        colors[3][0] = 0;
        colors[3][1] = 0;
        colors[3][2] = 0;
        colors[3][3] = 0;
    }

    for (int i = 0; i < 16; ++i) {
        const int code = (bits >> (i * 2)) & 0x3;
        out[i * 4 + 0] = colors[code][0];
        out[i * 4 + 1] = colors[code][1];
        out[i * 4 + 2] = colors[code][2];
        out[i * 4 + 3] = colors[code][3];
    }
}

static void decode_dxt3_alpha(const uint8_t* block, uint8_t out_a[16]) {
    for (int i = 0; i < 8; ++i) {
        const uint8_t b = block[i];
        out_a[i * 2 + 0] = static_cast<uint8_t>((b & 0x0F) * 17);
        out_a[i * 2 + 1] = static_cast<uint8_t>(((b >> 4) & 0x0F) * 17);
    }
}

static void decode_dxt5_alpha(const uint8_t* block, uint8_t out_a[16]) {
    const uint8_t a0 = block[0];
    const uint8_t a1 = block[1];
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i)
        bits |= static_cast<uint64_t>(block[2 + i]) << (8 * i);

    uint8_t table[8];
    table[0] = a0;
    table[1] = a1;
    if (a0 > a1) {
        for (int i = 1; i <= 6; ++i)
            table[i + 1] = static_cast<uint8_t>(((7 - i) * a0 + i * a1) / 7);
    } else {
        for (int i = 1; i <= 4; ++i)
            table[i + 1] = static_cast<uint8_t>(((5 - i) * a0 + i * a1) / 5);
        table[6] = 0;
        table[7] = 255;
    }

    for (int i = 0; i < 16; ++i) {
        const int code = static_cast<int>((bits >> (i * 3)) & 0x7);
        out_a[i] = table[code];
    }
}

// BC4/BC5 decoder
static void decode_bc4_block(const uint8_t* block, uint8_t out[16], bool snorm) {
    const uint8_t r0 = block[0];
    const uint8_t r1 = block[1];
    uint64_t bits = 0;
    for (int i = 0; i < 6; ++i)
        bits |= static_cast<uint64_t>(block[2 + i]) << (8 * i);

    uint8_t table[8];
    table[0] = r0;
    table[1] = r1;
    if (snorm) {
        int8_t s0 = static_cast<int8_t>(r0);
        int8_t s1 = static_cast<int8_t>(r1);
        if (r0 > r1) {
            for (int i = 1; i <= 6; ++i)
                table[i + 1] = static_cast<uint8_t>(((7 - i) * s0 + i * s1) / 7 + 128);
        } else {
            for (int i = 1; i <= 4; ++i)
                table[i + 1] = static_cast<uint8_t>(((5 - i) * s0 + i * s1) / 5 + 128);
            table[6] = 0;
            table[7] = 255;
        }
    } else {
        if (r0 > r1) {
            for (int i = 1; i <= 6; ++i)
                table[i + 1] = static_cast<uint8_t>(((7 - i) * r0 + i * r1) / 7);
        } else {
            for (int i = 1; i <= 4; ++i)
                table[i + 1] = static_cast<uint8_t>(((5 - i) * r0 + i * r1) / 5);
            table[6] = 0;
            table[7] = 255;
        }
    }

    for (int i = 0; i < 16; ++i) {
        const int code = static_cast<int>((bits >> (i * 3)) & 0x7);
        out[i] = table[code];
    }
}

static void decode_bc5_block(const uint8_t* block, uint8_t out_r[16], uint8_t out_g[16], bool snorm) {
    decode_bc4_block(block, out_r, snorm);
    decode_bc4_block(block + 8, out_g, snorm);
}

static int mask_shift(uint32_t mask) {
    if (mask == 0) return 0;
    int s = 0;
    while ((mask & 1u) == 0) {
        mask >>= 1;
        ++s;
    }
    return s;
}

static int mask_bits(uint32_t mask) {
    if (mask == 0) return 0;
    while ((mask & 1u) == 0) mask >>= 1;
    int n = 0;
    while (mask & 1u) {
        mask >>= 1;
        ++n;
    }
    return n;
}

static uint8_t extract_channel(uint32_t pixel, uint32_t mask) {
    if (mask == 0) return 0;
    const int shift = mask_shift(mask);
    const int bits = mask_bits(mask);
    const uint32_t val = (pixel & mask) >> shift;
    if (bits >= 8) return static_cast<uint8_t>(val);
    if (bits == 0) return 0;
    return static_cast<uint8_t>((val * 255u) / ((1u << bits) - 1u));
}

bool is_dds(const std::vector<uint8_t>& data) {
    return data.size() >= 4 && read_u32_le(data.data()) == DDS_MAGIC;
}

bool decode_dds(const std::vector<uint8_t>& data,
                int& width, int& height, int& channels,
                std::vector<uint8_t>& pixels) {
    if (data.size() < 4 + sizeof(DDSHeader)) return false;
    if (read_u32_le(data.data()) != DDS_MAGIC) return false;

    DDSHeader hdr{};
    std::memcpy(&hdr, data.data() + 4, sizeof(DDSHeader));
    if (hdr.size != 124 || hdr.ddspf.size != 32) return false;
    if (hdr.width == 0 || hdr.height == 0) return false;
    if (hdr.width > 16384 || hdr.height > 16384) return false;

    width = static_cast<int>(hdr.width);
    height = static_cast<int>(hdr.height);
    channels = 4;

    const size_t data_off = 4 + sizeof(DDSHeader);
    const uint8_t* src = data.data() + data_off;
    const size_t src_len = data.size() - data_off;
    pixels.assign(static_cast<size_t>(width) * static_cast<size_t>(height) * 4, 0);

    const bool has_fourcc = (hdr.ddspf.flags & DDPF_FOURCC) != 0;
    const uint32_t fourcc = hdr.ddspf.fourCC;

    // Check for DX10 header
    if (has_fourcc && fourcc == FOURCC_DX10) {
        if (src_len < sizeof(DDSHeaderDX10)) return false;
        DDSHeaderDX10 dx10{};
        std::memcpy(&dx10, src, sizeof(DDSHeaderDX10));
        
        // Handle DX10 formats using the enum values
        switch (dx10.dxgiFormat) {
            case DXGI_FORMAT::BC1_UNORM:
            case DXGI_FORMAT::BC1_UNORM_SRGB:
                // Fall through to DXT1 handling
                break;
            case DXGI_FORMAT::BC2_UNORM:
            case DXGI_FORMAT::BC2_UNORM_SRGB:
                // Fall through to DXT3 handling
                break;
            case DXGI_FORMAT::BC3_UNORM:
            case DXGI_FORMAT::BC3_UNORM_SRGB:
                // Fall through to DXT5 handling
                break;
            case DXGI_FORMAT::BC4_UNORM:
            case DXGI_FORMAT::BC4_SNORM:
                // BC4 not fully implemented yet
                return false;
            case DXGI_FORMAT::BC5_UNORM:
            case DXGI_FORMAT::BC5_SNORM:
                // BC5 not fully implemented yet
                return false;
            default:
                return false;
        }
    }

    // DXT compression
    if (has_fourcc && (fourcc == FOURCC_DXT1 || fourcc == FOURCC_DXT3 || 
                       fourcc == FOURCC_DXT5 || fourcc == FOURCC_ATI1 || 
                       fourcc == FOURCC_ATI2 || fourcc == FOURCC_BC4U ||
                       fourcc == FOURCC_BC4S || fourcc == FOURCC_BC5U ||
                       fourcc == FOURCC_BC5S)) {
        
        const int block_w = (width + 3) / 4;
        const int block_h = (height + 3) / 4;
        const bool is_dxt1 = (fourcc == FOURCC_DXT1);
        const bool is_bc4 = (fourcc == FOURCC_ATI1 || fourcc == FOURCC_BC4U || fourcc == FOURCC_BC4S);
        const bool is_bc5 = (fourcc == FOURCC_ATI2 || fourcc == FOURCC_BC5U || fourcc == FOURCC_BC5S);
        const size_t block_bytes = is_dxt1 ? 8u : (is_bc4 ? 8u : (is_bc5 ? 16u : 16u));
        const size_t need = static_cast<size_t>(block_w) * static_cast<size_t>(block_h) * block_bytes;
        if (src_len < need) return false;

        size_t off = 0;
        for (int by = 0; by < block_h; ++by) {
            for (int bx = 0; bx < block_w; ++bx) {
                if (is_bc4) {
                    uint8_t decoded[16];
                    bool snorm = (fourcc == FOURCC_BC4S);
                    decode_bc4_block(src + off, decoded, snorm);
                    off += 8;
                    
                    for (int py = 0; py < 4; ++py) {
                        const int y = by * 4 + py;
                        if (y >= height) continue;
                        for (int px = 0; px < 4; ++px) {
                            const int x = bx * 4 + px;
                            if (x >= width) continue;
                            const size_t di = (static_cast<size_t>(y) * static_cast<size_t>(width) +
                                               static_cast<size_t>(x)) * 4;
                            const size_t si = static_cast<size_t>(py * 4 + px);
                            uint8_t val = decoded[si];
                            pixels[di + 0] = val;
                            pixels[di + 1] = val;
                            pixels[di + 2] = val;
                            pixels[di + 3] = 255;
                        }
                    }
                } else if (is_bc5) {
                    uint8_t decoded_r[16], decoded_g[16];
                    bool snorm = (fourcc == FOURCC_BC5S);
                    decode_bc5_block(src + off, decoded_r, decoded_g, snorm);
                    off += 16;
                    
                    for (int py = 0; py < 4; ++py) {
                        const int y = by * 4 + py;
                        if (y >= height) continue;
                        for (int px = 0; px < 4; ++px) {
                            const int x = bx * 4 + px;
                            if (x >= width) continue;
                            const size_t di = (static_cast<size_t>(y) * static_cast<size_t>(width) +
                                               static_cast<size_t>(x)) * 4;
                            const size_t si = static_cast<size_t>(py * 4 + px);
                            pixels[di + 0] = decoded_r[si];
                            pixels[di + 1] = decoded_g[si];
                            pixels[di + 2] = 0;
                            pixels[di + 3] = 255;
                        }
                    }
                } else {
                    uint8_t decoded[16 * 4];
                    if (is_dxt1) {
                        decode_dxt1_block(src + off, decoded, true);
                        off += 8;
                    } else if (fourcc == FOURCC_DXT3) {
                        uint8_t alphas[16];
                        decode_dxt3_alpha(src + off, alphas);
                        decode_dxt1_block(src + off + 8, decoded, false);
                        for (int i = 0; i < 16; ++i) decoded[i * 4 + 3] = alphas[i];
                        off += 16;
                    } else { // DXT5
                        uint8_t alphas[16];
                        decode_dxt5_alpha(src + off, alphas);
                        decode_dxt1_block(src + off + 8, decoded, false);
                        for (int i = 0; i < 16; ++i) decoded[i * 4 + 3] = alphas[i];
                        off += 16;
                    }

                    for (int py = 0; py < 4; ++py) {
                        const int y = by * 4 + py;
                        if (y >= height) continue;
                        for (int px = 0; px < 4; ++px) {
                            const int x = bx * 4 + px;
                            if (x >= width) continue;
                            const size_t di = (static_cast<size_t>(y) * static_cast<size_t>(width) +
                                               static_cast<size_t>(x)) * 4;
                            const size_t si = static_cast<size_t>(py * 4 + px) * 4;
                            pixels[di + 0] = decoded[si + 0];
                            pixels[di + 1] = decoded[si + 1];
                            pixels[di + 2] = decoded[si + 2];
                            pixels[di + 3] = decoded[si + 3];
                        }
                    }
                }
            }
        }
        return true;
    }

    // Uncompressed
    if ((hdr.ddspf.flags & DDPF_RGB) == 0 && !has_fourcc)
        return false;

    const uint32_t bpp = hdr.ddspf.rgbBitCount;
    if (bpp != 8 && bpp != 16 && bpp != 24 && bpp != 32) return false;
    const size_t stride = (static_cast<size_t>(width) * bpp + 7) / 8;
    const size_t pitch = (hdr.pitchOrLinearSize > 0 && hdr.pitchOrLinearSize >= stride)
                             ? hdr.pitchOrLinearSize
                             : ((stride + 3) & ~size_t(3));
    if (src_len < pitch * static_cast<size_t>(height)) return false;

    const bool has_alpha = (hdr.ddspf.flags & DDPF_ALPHAPIXELS) != 0 || bpp == 32;

    for (int y = 0; y < height; ++y) {
        const uint8_t* row = src + static_cast<size_t>(y) * pitch;
        for (int x = 0; x < width; ++x) {
            const size_t di = (static_cast<size_t>(y) * static_cast<size_t>(width) +
                               static_cast<size_t>(x)) * 4;
            if (bpp == 8) {
                const uint8_t v = row[x];
                pixels[di + 0] = v;
                pixels[di + 1] = v;
                pixels[di + 2] = v;
                pixels[di + 3] = 255;
            } else if (bpp == 16) {
                const uint16_t p = read_u16_le(row + x * 2);
                if (hdr.ddspf.rBitMask || hdr.ddspf.gBitMask || hdr.ddspf.bBitMask) {
                    pixels[di + 0] = extract_channel(p, hdr.ddspf.rBitMask);
                    pixels[di + 1] = extract_channel(p, hdr.ddspf.gBitMask);
                    pixels[di + 2] = extract_channel(p, hdr.ddspf.bBitMask);
                    pixels[di + 3] = has_alpha ? extract_channel(p, hdr.ddspf.aBitMask) : 255;
                } else {
                    unpack_rgb565(p, pixels[di + 0], pixels[di + 1], pixels[di + 2]);
                    pixels[di + 3] = 255;
                }
            } else if (bpp == 24) {
                pixels[di + 0] = row[x * 3 + 2]; // BGR → RGB
                pixels[di + 1] = row[x * 3 + 1];
                pixels[di + 2] = row[x * 3 + 0];
                pixels[di + 3] = 255;
            } else { // 32
                if (hdr.ddspf.rBitMask || hdr.ddspf.gBitMask) {
                    const uint32_t p = read_u32_le(row + x * 4);
                    pixels[di + 0] = extract_channel(p, hdr.ddspf.rBitMask);
                    pixels[di + 1] = extract_channel(p, hdr.ddspf.gBitMask);
                    pixels[di + 2] = extract_channel(p, hdr.ddspf.bBitMask);
                    pixels[di + 3] = has_alpha ? extract_channel(p, hdr.ddspf.aBitMask) : 255;
                } else {
                    // BGRA
                    pixels[di + 0] = row[x * 4 + 2];
                    pixels[di + 1] = row[x * 4 + 1];
                    pixels[di + 2] = row[x * 4 + 0];
                    pixels[di + 3] = row[x * 4 + 3];
                }
            }
        }
    }
    return true;
}

} // namespace sunder