# stb image headers

This directory contains the upstream `stb_image.h` and `stb_image_write.h`
headers used by Sunder. They are compiled through Kagrenac's image-conversion
implementation and remain independent of Godot and other renderers.

When refreshing these vendored headers, record the upstream revision and retain
the license notice embedded in each header. Do not download unpinned `master`
headers as part of a normal build.
