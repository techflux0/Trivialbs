#pragma once

#include <string>
#include <vector>

namespace ImageLoader {
    void prepare();
    std::vector<unsigned char> fetchUrl(const std::string& url);
}
