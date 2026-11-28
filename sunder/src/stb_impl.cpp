/**
 * @file sunder/src/stb_impl.cpp
 * @brief stb impl.
 */

// sunder/src/stb_impl.cpp

#ifndef STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#endif


#ifndef STB_IMAGE_WRITE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#include "stb_image_write.h"
#endif
// Fix for dlmalloc on Android
#if defined(__ANDROID__) || defined(ANDROID)
#include <malloc.h>
extern "C" size_t dlmalloc_usable_size(void* ptr) {
    return malloc_usable_size(ptr);
}
#endif