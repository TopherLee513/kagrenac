#pragma once

#ifdef Z_SOLO
#include <cstdlib>
#include <limits>
#endif
#include <zlib.h>

namespace kagrenac {
#ifdef Z_SOLO
// nxdk requires caller-provided allocators and omits uncompress().
inline int inflate_buffer(Bytef* output, uLongf* output_size, const Bytef* input, uLong input_size) {
    // Plugin and archive records use 32-bit lengths.
    if (*output_size > std::numeric_limits<uInt>::max() || input_size > std::numeric_limits<uInt>::max())
        return Z_BUF_ERROR;
    z_stream stream{};
    stream.zalloc = [](voidpf, uInt count, uInt size) { return std::calloc(count, size); };
    stream.zfree = [](voidpf, voidpf address) { std::free(address); };
    int result = inflateInit(&stream);
    if (result != Z_OK)
        return result;

    Bytef empty_buffer{};
    const auto capacity = *output_size;
    stream.next_out = capacity ? output : &empty_buffer;
    stream.avail_out = capacity ? capacity : 1;
    stream.next_in = const_cast<Bytef*>(input);
    stream.avail_in = input_size;
    result = inflate(&stream, Z_FINISH);
    *output_size = stream.total_out;
    inflateEnd(&stream);
    if (result == Z_STREAM_END)
        return stream.total_out <= capacity ? Z_OK : Z_BUF_ERROR;
    if (result == Z_NEED_DICT || (result == Z_BUF_ERROR && stream.avail_out))
        return Z_DATA_ERROR;
    return result;
}
#else
inline constexpr auto inflate_buffer = &::uncompress;
#endif
}
