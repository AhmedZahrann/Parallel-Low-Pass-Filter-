#include "low_pass_filter.hpp"
#include <vector>
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <utility>

namespace sequential
{

    bool apply_low_pass_filter(
        const image_io::Image &input,
        int kernel_size,
        double alpha,
        image_io::Image &output,
        std::string &error)
    {

        // 1. Validate input image.
        if (!input.is_valid())
        {
            error = "Invalid input image.";
            return false;
        }

        // 2. Validate kernel size.
        // Kernel must be a positive odd number.
        if (kernel_size <= 0 || kernel_size % 2 == 0)
        {
            error = "Kernel size must be a positive odd number.";
            return false;
        }

        // 3. Validate blur strength.
        if (!std::isfinite(alpha) || alpha < 0.0 || alpha > 1.0)
        {
            error = "Alpha must be between 0 and 1.";
            return false;
        }

        // 4. Prepare output image.
        image_io::Image result;

        result.width = input.width;
        result.height = input.height;
        result.channels = input.channels;

        result.pixels.resize(input.pixels.size());

        // Radius determines how many neighbors we inspect.
        // Examples:
        // Kernel 3 -> radius 1
        // Kernel 5 -> radius 2
        // Kernel 7 -> radius 3

        const int radius = kernel_size / 2;

        const double kernel_area =
            static_cast<double>(kernel_size) * kernel_size;

        // Prepare an extended image with replicated top and bottom rows.
        const std::size_t row_bytes =
            static_cast<std::size_t>(input.width) * input.channels;

        const std::size_t extended_rows =
            static_cast<std::size_t>(input.height) +
            2 * static_cast<std::size_t>(radius);

        std::vector<unsigned char> extended(
            extended_rows * row_bytes);

        std::copy(
            input.pixels.begin(),
            input.pixels.end(),
            extended.begin() + static_cast<std::size_t>(radius) * row_bytes);

        // Replicate the first and last image rows.
        const unsigned char *last_row =
            input.pixels.data() +
            static_cast<std::size_t>(input.height - 1) * row_bytes;

        for (int h = 0; h < radius; ++h)
        {
            std::copy_n(
                input.pixels.data(),
                row_bytes,
                extended.data() + static_cast<std::size_t>(h) * row_bytes);

            std::copy_n(
                last_row,
                row_bytes,
                extended.data() +
                    (static_cast<std::size_t>(radius) + input.height + h) * row_bytes);
        }

        // 5. Process every pixel.
        for (int y = 0; y < input.height; ++y)
        {

            for (int x = 0; x < input.width; ++x)
            {

                const std::size_t pixel_index =
                    (static_cast<std::size_t>(y) * input.width + x) * input.channels;

                const int center_y = y + radius;

                const std::size_t center_index =
                    static_cast<std::size_t>(center_y) * row_bytes +
                    static_cast<std::size_t>(x) * input.channels;

                for (int c = 0; c < 3; ++c)
                {
                    double sum = 0.0;

                    for (int dy = -radius; dy <= radius; ++dy)
                    {
                        const int neighbor_y = center_y + dy;

                        for (int dx = -radius; dx <= radius; ++dx)
                        {
                            const int neighbor_x = static_cast<int>(
                                std::clamp(
                                    static_cast<long long>(x) + dx,
                                    0LL,
                                    static_cast<long long>(input.width - 1)));

                            const std::size_t neighbor_index =
                                static_cast<std::size_t>(neighbor_y) * row_bytes +
                                static_cast<std::size_t>(neighbor_x) * input.channels + c;

                            sum += extended[neighbor_index];
                        }
                    }

                    const double blurred_value = sum / kernel_area;

                    const double original_value = extended[center_index + c];

                    const double blended_value =
                        (1.0 - alpha) * original_value + alpha * blurred_value;

                    const long rounded_value =
                        static_cast<long>(blended_value + 0.5);

                    result.pixels[pixel_index + c] =
                        static_cast<unsigned char>(
                            std::clamp(rounded_value, 0L, 255L));
                }

                // Preserve original alpha.
                result.pixels[pixel_index + 3] = extended[center_index + 3];
            }
        }

        // Only replace output after successfully processing the image.
        output = std::move(result);

        error.clear();

        return true;
    }
}
