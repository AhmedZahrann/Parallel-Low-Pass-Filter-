#pragma once

#include <string>
#include "image.hpp"

namespace sequential
{

    bool apply_low_pass_filter(
        const image_io::Image &input,
        int kernel_size,
        double alpha,
        image_io::Image &output,
        std::string &error);

}