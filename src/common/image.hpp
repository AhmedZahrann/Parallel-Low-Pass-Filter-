
#pragma once

#include <string>
#include <vector>

namespace image_io
{

    constexpr int CHANNELS = 4;

    // Represents an image stored in RGBA format.
    struct Image
    {
        int width = 0;
        int height = 0;
        int channels = CHANNELS;

        std::vector<unsigned char> pixels;

        bool is_valid() const noexcept;
    };

    // Load an image and convert it to RGBA.
    bool load_image(
        const std::string &filename,
        Image &image,
        std::string &error);

    // Save an RGBA image as PNG.
    bool save_png(
        const std::string &filename,
        const Image &image,
        std::string &error);

}
