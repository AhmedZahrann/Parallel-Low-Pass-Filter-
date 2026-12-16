#include "low_pass_filter.hpp"

#include <iostream>
#include <string>

using image_io::Image;

// Create a 3x3 image.
// All pixels are black except the center RGB pixel,
// which has intensity 90.
// All alpha values are 255.
Image create_test_image()
{

    Image image;

    image.width = 3;
    image.height = 3;
    image.channels = 4;

    image.pixels.assign(3 * 3 * 4, 0);

    for (int i = 0; i < 9; ++i)
    {
        image.pixels[i * 4 + 3] = 255;
    }

    const std::size_t center = (1 * 3 + 1) * 4;

    image.pixels[center] = 90;
    image.pixels[center + 1] = 90;
    image.pixels[center + 2] = 90;

    return image;
}

bool check_center(
    const Image &image,
    unsigned char expected,
    const std::string &test_name)
{

    const std::size_t center = (1 * 3 + 1) * 4;

    for (int c = 0; c < 3; ++c)
    {

        if (image.pixels[center + c] != expected)
        {

            std::cerr << test_name
                      << " FAILED. Expected "
                      << static_cast<int>(expected)
                      << ", got "
                      << static_cast<int>(image.pixels[center + c])
                      << '\n';

            return false;
        }
    }

    std::cout << test_name << " PASSED\n";

    return true;
}

int main()
{

    std::string error;

    // ==================================
    // PART 1: Test mathematical results
    // ==================================

    const Image synthetic = create_test_image();

    Image result;

    // Test 1: 3x3, alpha = 1.
    if (!sequential::apply_low_pass_filter(
            synthetic, 3, 1.0, result, error))
    {

        std::cerr << error << '\n';
        return 1;
    }

    if (!check_center(result, 10, "3x3 full blur"))
    {
        return 1;
    }

    // Test 2: 3x3, alpha = 0.5.
    if (!sequential::apply_low_pass_filter(
            synthetic, 3, 0.5, result, error))
    {

        std::cerr << error << '\n';
        return 1;
    }

    if (!check_center(result, 50, "3x3 half blur"))
    {
        return 1;
    }

    // Test 3: 5x5 dynamic kernel.
    if (!sequential::apply_low_pass_filter(
            synthetic, 5, 1.0, result, error))
    {

        std::cerr << error << '\n';
        return 1;
    }

    if (!check_center(result, 4, "5x5 full blur"))
    {
        return 1;
    }

    // Test 4: Kernel size 1 should preserve every pixel.
    if (!sequential::apply_low_pass_filter(
            synthetic, 1, 1.0, result, error))
    {

        std::cerr << error << '\n';
        return 1;
    }

    if (result.pixels != synthetic.pixels)
    {

        std::cerr << "1x1 identity test FAILED\n";
        return 1;
    }

    std::cout << "1x1 identity test PASSED\n";

    // Test 5: Invalid even kernel must fail.
    if (sequential::apply_low_pass_filter(
            synthetic, 4, 1.0, result, error))
    {

        std::cerr << "Invalid kernel test FAILED\n";
        return 1;
    }

    std::cout << "Invalid kernel test PASSED\n";

    // Test 6: Invalid alpha must fail.
    if (sequential::apply_low_pass_filter(
            synthetic, 3, 1.5, result, error))
    {

        std::cerr << "Invalid alpha test FAILED\n";
        return 1;
    }

    std::cout << "Invalid alpha test PASSED\n";

    // ==================================
    // PART 2: Process the real image
    // ==================================

    Image original;

    if (!image_io::load_image(
            "data/input/sample.png", original, error))
    {

        std::cerr << error << '\n';
        return 1;
    }

    std::cout << "\nOriginal image loaded successfully!\n";

    struct FilterConfig
    {
        int kernel_size;
        double alpha;
        const char *output_path;
    };

    const FilterConfig configurations[] = {

        {3, 1.0, "results/images/blur_k3_alpha1.png"},

        {5, 0.5, "results/images/blur_k5_alpha0_5.png"},

        {7, 0.75, "results/images/blur_k7_alpha0_75.png"}};

    for (const auto &config : configurations)
    {

        Image filtered;

        if (!sequential::apply_low_pass_filter(
                original,
                config.kernel_size,
                config.alpha,
                filtered,
                error))
        {

            std::cerr << error << '\n';
            return 1;
        }

        if (!image_io::save_png(
                config.output_path, filtered, error))
        {

            std::cerr << error << '\n';
            return 1;
        }

        std::cout << "Saved: " << config.output_path << '\n';
    }

    std::cout << "\nAll sequential tests passed!\n";

    return 0;
}