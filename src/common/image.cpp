
#include "image.hpp"

#include <limits>
#include <memory>
#include <utility>

#include "stb_image.h"
#include "stb_image_write.h"

namespace image_io
{

    bool Image::is_valid() const noexcept
    {

        if (width <= 0 || height <= 0 || channels != CHANNELS)
        {
            return false;
        }

        const std::size_t w = static_cast<std::size_t>(width);
        const std::size_t h = static_cast<std::size_t>(height);

        if (w > std::numeric_limits<std::size_t>::max() / h / CHANNELS)
        {
            return false;
        }

        const std::size_t expected_size = w * h * CHANNELS;

        return pixels.size() == expected_size;
    }

    bool load_image(
        const std::string &filename,
        Image &image,
        std::string &error)
    {

        int width = 0;
        int height = 0;
        int original_channels = 0;

        // STB is used only to read the image.
        // Force the result to have four channels (RGBA).
        stbi_uc *raw_data = stbi_load(
            filename.c_str(),
            &width,
            &height,
            &original_channels,
            CHANNELS);

        if (raw_data == nullptr)
        {

            const char *reason = stbi_failure_reason();

            error = "Failed to load image: " + filename +
                    " (" + (reason ? reason : "unknown error") + ")";

            return false;
        }

        // Automatically release STB memory when leaving this scope.
        std::unique_ptr<stbi_uc, decltype(&stbi_image_free)>
            data(raw_data, stbi_image_free);

        if (width <= 0 || height <= 0)
        {
            error = "Invalid image dimensions.";
            return false;
        }

        const std::size_t w = static_cast<std::size_t>(width);
        const std::size_t h = static_cast<std::size_t>(height);

        if (w > std::numeric_limits<std::size_t>::max() / h / CHANNELS)
        {
            error = "Image is too large.";
            return false;
        }

        const std::size_t total_size = w * h * CHANNELS;

        Image loaded;

        loaded.width = width;
        loaded.height = height;
        loaded.channels = CHANNELS;

        // Copy the image data into our own vector.
        loaded.pixels.assign(data.get(), data.get() + total_size);

        image = std::move(loaded);

        error.clear();

        return true;
    }

    bool save_png(
        const std::string &filename,
        const Image &image,
        std::string &error)
    {

        if (!image.is_valid())
        {
            error = "Cannot save an invalid image.";
            return false;
        }

        if (image.width >
            std::numeric_limits<int>::max() / image.channels)
        {

            error = "Image row is too large.";
            return false;
        }

        const int stride = image.width * image.channels;

        // STB is used only to write the image.
        const int success = stbi_write_png(
            filename.c_str(),
            image.width,
            image.height,
            image.channels,
            image.pixels.data(),
            stride);

        if (success == 0)
        {
            error = "Failed to save image: " + filename;
            return false;
        }

        error.clear();

        return true;
    }

}
