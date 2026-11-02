#pragma once

#include <string>
#include <vector>

namespace ImageLoader {
    std::vector<unsigned char> fetchUrl(const std::string& url);
}
