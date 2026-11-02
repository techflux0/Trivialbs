#include <iostream>
#include <fstream>
#include <vector>
#include <filesystem>
#include <cstdint>
#include <algorithm>

#include "aes.hpp"

namespace fs = std::filesystem;

static uint8_t kA[16] = {
        0x10,0x22,0x33,0x44,
        0x55,0x66,0x77,0x88,
        0x99,0xAA,0xBB,0xCC,
        0xDD,0xEE,0xFF,0x01
};

static uint8_t kB[16] = {
        0x55,0x11,0x22,0x99,
        0x10,0x20,0x30,0x40,
        0x01,0x02,0x03,0x04,
        0xA0,0xB0,0xC0,0xD0
};

static void buildKey(uint8_t out[16]) {
    for (int i = 0; i < 16; i++)
        out[i] = kA[i] ^ kB[i];
}

static std::vector<uint8_t> readFile(const std::string& path) {
    std::ifstream f(path, std::ios::binary);
    return std::vector<uint8_t>(
            (std::istreambuf_iterator<char>(f)),
            std::istreambuf_iterator<char>()
    );
}

static void writeU32(std::ofstream& o, uint32_t v) {
    o.write(reinterpret_cast<char*>(&v), sizeof(v));
}

static std::vector<uint8_t> encrypt(std::vector<uint8_t> data, uint8_t key[16]) {

    AES_ctx ctx;
    AES_init_ctx(&ctx, key);

    uint8_t block[16];

    size_t pad = 16 - (data.size() % 16);
    for (size_t i = 0; i < pad; i++)
        data.push_back((uint8_t)pad);

    for (size_t i = 0; i < data.size(); i += 16) {
        for (int j = 0; j < 16; j++)
            block[j] = data[i + j];

        AES_ECB_encrypt(&ctx, block);

        for (int j = 0; j < 16; j++)
            data[i + j] = block[j];
    }

    return data;
}

void pack(const std::string& inputFolder, const std::string& outputFile) {

    if (!fs::exists(inputFolder)) {
        std::cerr << "Input folder not found: " << inputFolder << "\n";
        std::exit(1);
    }

    std::ofstream out(outputFile, std::ios::binary);

    if (!out.is_open()) {
        std::cerr << "Failed to open output file: " << outputFile << "\n";
        std::exit(1);
    }

    uint8_t key[16];
    buildKey(key);

    std::vector<fs::path> files;

    for (auto& f : fs::recursive_directory_iterator(inputFolder)) {
        if (fs::is_regular_file(f))
            files.push_back(f.path());
    }

    writeU32(out, (uint32_t)files.size());

    for (auto& file : files) {

        auto data = readFile(file.string());
        auto enc = encrypt(data, key);

        std::string rel = fs::relative(file, inputFolder).string();
        std::replace(rel.begin(), rel.end(), '\\', '/');

        uint32_t pathSize = (uint32_t)rel.size();
        uint32_t dataSize = (uint32_t)enc.size();

        writeU32(out, pathSize);
        out.write(rel.c_str(), pathSize);

        writeU32(out, dataSize);
        out.write(reinterpret_cast<char*>(enc.data()), dataSize);
    }

    out.close();
}

int main() {

    fs::create_directories("app/src/main/assets");

    pack("app/src/main/assets/images", "app/src/main/assets/data1");
    pack("app/src/main/assets/audios", "app/src/main/assets/data2");

    std::cout << "Assets packed successfully\n";
    return 0;
}