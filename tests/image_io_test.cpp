
#include "image.hpp"

#include <iostream>
#include <string>

int main(int argc, char *argv[])
{

    const std::string input_path =
        (argc >= 2) ? argv[1] : "data/input/sample.png";

    const std::string output_path =
        (argc >= 3) ? argv[2] : "results/images/copy.png";

    if (argc > 3)
    {
        std::cerr << "Usage: image_io_test [input] [output]\n";
        return 1;
    }

    std::string error;

    image_io::Image original;

    // Step 1: Load the image.
    if (!image_io::load_image(input_path, original, error))
    {
        std::cerr << error << '\n';
        return 1;
    }

    std::cout << "Image loaded successfully!\n";

    std::cout << "Width: " << original.width << '\n';
    std::cout << "Height: " << original.height << '\n';
    std::cout << "Channels: " << original.channels << " (RGBA)\n";

    std::cout << "Pixel values stored: "
              << original.pixels.size() << '\n';

    // Step 2: Save the unchanged image.
    if (!image_io::save_png(output_path, original, error))
    {
        std::cerr << error << '\n';
        return 1;
    }

    std::cout << "\nImage saved successfully!\n";

    // Step 3: Load the saved image again.
    image_io::Image copied;

    if (!image_io::load_image(output_path, copied, error))
    {
        std::cerr << error << '\n';
        return 1;
    }

    // Step 4: Verify the pixel data.
    if (original.width != copied.width ||
        original.height != copied.height ||
        original.pixels != copied.pixels)
    {

        std::cerr << "Pixel verification FAILED!\n";
        return 1;
    }

    std::cout << "Pixel verification: PASSED!\n";

    return 0;
}
