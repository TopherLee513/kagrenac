# Generic.cmake resets the suffix after loading nxdk's toolchain. Keep the
# name used by try_compile's archive lookup consistent with the build rule.
set(CMAKE_STATIC_LIBRARY_SUFFIX ".lib")
