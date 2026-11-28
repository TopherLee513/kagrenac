/**
 * @file sunder/src/tinygltf_impl.cpp
 * @brief tinygltf impl.
 */

// sunder/src/tinygltf_impl.cpp
// Single translation unit for tinygltf implementation.
// STB implementation is in stb_impl.cpp

// Don't define STB here - it's in stb_impl.cpp
// Just include the headers for the function declarations
#include <stb_image.h>
#include <stb_image_write.h>

// Define TINYGLTF_IMPLEMENTATION
#define TINYGLTF_IMPLEMENTATION
#define TINYGLTF_NO_INCLUDE_JSON

// Use STB from the existing implementation
#define TINYGLTF_USE_STB_IMAGE
#define TINYGLTF_USE_STB_IMAGE_WRITE

// Don't include STB headers again
#define TINYGLTF_NO_INCLUDE_STB_IMAGE
#define TINYGLTF_NO_INCLUDE_STB_IMAGE_WRITE

// Don't define STB implementation
#undef STB_IMAGE_IMPLEMENTATION
#undef STB_IMAGE_WRITE_IMPLEMENTATION

#include <nlohmann/json.hpp>
#include <tinygltf/tiny_gltf.h>