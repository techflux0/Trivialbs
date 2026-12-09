#include "AssetManager.h"
#include "aes.h"
#include "jni/image_loader.h"
#include <fstream>
#include <iostream>
#include <algorithm>
#include <thread>
#include <cstring>
#include <sys/stat.h>
#include <dirent.h>
#include <android/log.h>

#define LOG_TAG "AssetManager"
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

AAssetManager* AssetManager::assetManager = nullptr;
std::unordered_map<std::string, std::vector<unsigned char>> AssetManager::cache;
std::unordered_map<std::string, std::string> AssetManager::pathCache;
std::mutex AssetManager::cacheMutex;

std::atomic<int>  AssetManager::s_preloadTotal{0};
std::atomic<int>  AssetManager::s_preloadDone{0};
std::atomic<bool> AssetManager::s_preloadStarted{false};
std::atomic<bool> AssetManager::s_preloadComplete{false};

static unsigned char kA[16] = {
        0x10,0x22,0x33,0x44,
        0x55,0x66,0x77,0x88,
        0x99,0xAA,0xBB,0xCC,
        0xDD,0xEE,0xFF,0x01
};

static unsigned char kB[16] = {
        0x55,0x11,0x22,0x99,
        0x10,0x20,0x30,0x40,
        0x01,0x02,0x03,0x04,
        0xA0,0xB0,0xC0,0xD0
};

static void buildKey(unsigned char out[16]) {
    for (int i = 0; i < 16; i++)
        out[i] = kA[i] ^ kB[i];
}

static std::string normalizeAssetPath(std::string path) {
    std::replace(path.begin(), path.end(), '\\', '/');
    while (!path.empty() && path.front() == '/') path.erase(path.begin());
    if (path.rfind("assets/", 0) == 0) path = path.substr(7);
    return path;
}

static bool isRemoteUrl(const std::string& path) {
    return path.rfind("http://", 0) == 0 || path.rfind("https://", 0) == 0;
}

static void safeDeleteDir(const std::string& path) {
    DIR* d = opendir(path.c_str());
    if (!d) return;
    struct dirent* entry;
    while ((entry = readdir(d)) != nullptr) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) continue;
        std::string child = path + "/" + entry->d_name;
        struct stat st{};
        if (stat(child.c_str(), &st) == 0) {
            if (S_ISDIR(st.st_mode)) safeDeleteDir(child);
            else remove(child.c_str());
        }
    }
    closedir(d);
}

void AssetManager::init(AAssetManager* mgr) {
    assetManager = mgr;

    static const std::string kCacheDir = "/data/data/com.linbytestudios.trivia/cache";
    mkdir(kCacheDir.c_str(), 0777);
}

std::vector<unsigned char> AssetManager::decrypt(std::vector<unsigned char> data) {
    unsigned char key[16];
    buildKey(key);

    struct AES_ctx ctx;
    AES_init_ctx(&ctx, key);

    unsigned char block[16];
    for (size_t i = 0; i + 16 <= data.size(); i += 16) {
        for (int j = 0; j < 16; j++) block[j] = data[i + j];
        AES_ECB_decrypt(&ctx, block);
        for (int j = 0; j < 16; j++) data[i + j] = block[j];
    }

    if (!data.empty()) {
        unsigned char pad = data.back();
        if (pad <= 16 && pad <= data.size())
            data.resize(data.size() - pad);
    }
    return data;
}

std::vector<unsigned char> AssetManager::readFromPack(
        const std::string& packFile,
        const std::string& targetPath) {

    AAsset* asset = AAssetManager_open(assetManager, packFile.c_str(), AASSET_MODE_UNKNOWN);
    if (!asset) return {};

    off_t fileSize = AAsset_getLength(asset);
    std::vector<unsigned char> packData(fileSize);
    int bytesRead = AAsset_read(asset, packData.data(), fileSize);
    AAsset_close(asset);
    if (bytesRead != fileSize) return {};

    size_t offset = 0;
    uint32_t count = 0;
    memcpy(&count, packData.data() + offset, sizeof(count));
    offset += sizeof(count);

    std::string searchPath = normalizeAssetPath(targetPath);
    size_t lastSlash = searchPath.find_last_of('/');
    if (lastSlash != std::string::npos)
        searchPath = searchPath.substr(lastSlash + 1);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t pathSize;
        memcpy(&pathSize, packData.data() + offset, sizeof(pathSize));
        offset += sizeof(pathSize);

        std::string path(pathSize, ' ');
        memcpy(&path[0], packData.data() + offset, pathSize);
        offset += pathSize;
        path = normalizeAssetPath(path);

        uint32_t dataSize;
        memcpy(&dataSize, packData.data() + offset, sizeof(dataSize));
        offset += sizeof(dataSize);

        std::vector<unsigned char> encryptedData(dataSize);
        memcpy(encryptedData.data(), packData.data() + offset, dataSize);
        offset += dataSize;

        const std::string normalizedTarget = normalizeAssetPath(targetPath);
        std::string packedTarget = normalizedTarget;
        if (packedTarget.rfind("images/", 0) == 0 || packedTarget.rfind("audios/", 0) == 0)
            packedTarget = packedTarget.substr(packedTarget.find('/') + 1);
        if (path == normalizedTarget || path == packedTarget || path == searchPath)
            return decrypt(encryptedData);
    }
    return {};
}

std::vector<unsigned char> AssetManager::load(const std::string& path) {
    const std::string normalized = normalizeAssetPath(path);
    {
        std::lock_guard<std::mutex> lk(cacheMutex);
        auto cacheIt = cache.find(normalized);
        if (cacheIt != cache.end()) return cacheIt->second;
    }

    if (isRemoteUrl(normalized)) {
        std::string fixed = normalized;
        size_t pos = 0;
        while ((pos = fixed.find("u003d", pos)) != std::string::npos) {
            fixed.replace(pos, 5, "=");
            pos += 1;
        }
        auto data = ImageLoader::fetchUrl(fixed);
        if (!data.empty()) {
            std::lock_guard<std::mutex> lk(cacheMutex);
            cache[normalized] = data;
        }
        return data;
    }

    std::string packFile;
    if (normalized.find("images/") == 0 ||
        normalized.find(".png") != std::string::npos ||
        normalized.find(".jpg") != std::string::npos) {
        packFile = "data1";
    } else if (normalized.find("audios/") == 0 ||
               normalized.find(".mp3") != std::string::npos ||
               normalized.find(".wav") != std::string::npos ||
               normalized.find(".ogg") != std::string::npos) {
        packFile = "data2";
    } else {
        return {};
    }

    auto data = readFromPack(packFile, normalized);
    if (!data.empty()) {
        std::lock_guard<std::mutex> lk(cacheMutex);
        cache[normalized] = data;
    }
    return data;
}

uint32_t AssetManager::packCount(const std::string& packFile) {
    if (!assetManager) return 0;
    AAsset* asset = AAssetManager_open(assetManager, packFile.c_str(), AASSET_MODE_STREAMING);
    if (!asset) return 0;
    uint32_t count = 0;
    AAsset_read(asset, &count, sizeof(count));
    AAsset_close(asset);
    return count;
}

void AssetManager::preloadPack(const std::string& packFile) {
    if (!assetManager) return;

    AAsset* asset = AAssetManager_open(assetManager, packFile.c_str(), AASSET_MODE_BUFFER);
    if (!asset) return;

    off_t fileSize = AAsset_getLength(asset);
    std::vector<unsigned char> packData(fileSize);
    int bytesRead = AAsset_read(asset, packData.data(), fileSize);
    AAsset_close(asset);
    if (bytesRead != fileSize) return;

    size_t offset = 0;
    uint32_t count = 0;
    memcpy(&count, packData.data() + offset, sizeof(count));
    offset += sizeof(count);

    for (uint32_t i = 0; i < count; i++) {
        uint32_t pathSize = 0;
        memcpy(&pathSize, packData.data() + offset, sizeof(pathSize));
        offset += sizeof(pathSize);

        std::string path(pathSize, ' ');
        memcpy(&path[0], packData.data() + offset, pathSize);
        offset += pathSize;
        path = normalizeAssetPath(path);

        uint32_t dataSize = 0;
        memcpy(&dataSize, packData.data() + offset, sizeof(dataSize));
        offset += sizeof(dataSize);

        std::vector<unsigned char> encryptedData(dataSize);
        memcpy(encryptedData.data(), packData.data() + offset, dataSize);
        offset += dataSize;

        auto decrypted = decrypt(std::move(encryptedData));
        {
            std::lock_guard<std::mutex> lk(cacheMutex);
            // Don't clobber an entry a lazy load() may have already inserted.
            if (cache.find(path) == cache.end())
                cache[path] = std::move(decrypted);
        }
        s_preloadDone.fetch_add(1, std::memory_order_relaxed);
    }
}

void AssetManager::startPreload() {
    bool expected = false;
    if (!s_preloadStarted.compare_exchange_strong(expected, true)) return; // already started

    std::thread([]() {
        int total = (int)packCount("data1") + (int)packCount("data2");
        s_preloadTotal.store(total, std::memory_order_relaxed);

        preloadPack("data1");
        preloadPack("data2");

        s_preloadComplete.store(true, std::memory_order_release);
        LOGI("preload complete: %d/%d assets cached",
             s_preloadDone.load(), s_preloadTotal.load());
    }).detach();
}

int  AssetManager::preloadTotal()    { return s_preloadTotal.load(std::memory_order_relaxed); }
int  AssetManager::preloadDone()     { return s_preloadDone.load(std::memory_order_relaxed); }
bool AssetManager::preloadComplete() { return s_preloadComplete.load(std::memory_order_acquire); }

std::string AssetManager::getAudioPath(const std::string& path) {
    const std::string normalized = normalizeAssetPath(path);
    auto it = pathCache.find(normalized);
    if (it != pathCache.end()) return it->second;

    // Keep existing UI call sites intact while using the supplied Kenney click.
    std::string sourcePath = normalized == "audios/click.mp3"
                             ? "audios/kennyl/click-a.ogg" : normalized;
    auto data = load(sourcePath);
    if (data.empty() && sourcePath != normalized) {
        sourcePath = normalized;
        data = load(sourcePath);
    }
    if (data.empty()) {
        LOGE("getAudioPath: pack lookup failed for %s", normalized.c_str());
        return "";
    }

    static int counter = 0;
    std::string ext = ".mp3";
    if (sourcePath.find(".ogg") != std::string::npos) ext = ".ogg";
    else if (sourcePath.find(".wav") != std::string::npos) ext = ".wav";
    else if (sourcePath.find(".mp3") != std::string::npos) ext = ".mp3";
    std::string cachePath = "/data/data/com.linbytestudios.trivia/cache/audio_" +
                            std::to_string(counter++) + ext;

    FILE* file = fopen(cachePath.c_str(), "wb");
    if (file) {
        fwrite(data.data(), 1, data.size(), file);
        fclose(file);
        pathCache[normalized] = cachePath;
        LOGD("getAudioPath: %s -> %s (%zu bytes)", normalized.c_str(), cachePath.c_str(), data.size());
        return cachePath;
    }
    LOGE("getAudioPath: failed to write cache file %s", cachePath.c_str());
    return "";
}

std::string AssetManager::getImagePath(const std::string& path) {
    const std::string normalized = normalizeAssetPath(path);
    auto it = pathCache.find(normalized);
    if (it != pathCache.end()) return it->second;

    auto data = load(normalized);
    if (data.empty()) return "";

    static int counter = 0;
    std::string ext = ".png";
    if (isRemoteUrl(normalized)) {
        if (normalized.find(".jpg") != std::string::npos ||
            normalized.find(".jpeg") != std::string::npos) ext = ".jpg";
    } else if (normalized.find(".jpg") != std::string::npos ||
               normalized.find(".jpeg") != std::string::npos) {
        ext = ".jpg";
    }
    std::string cachePath = "/data/data/com.linbytestudios.trivia/cache/img_" +
                            std::to_string(counter++) + ext;

    FILE* file = fopen(cachePath.c_str(), "wb");
    if (file) {
        fwrite(data.data(), 1, data.size(), file);
        fclose(file);
        pathCache[normalized] = cachePath;
        return cachePath;
    }
    return "";
}

void AssetManager::clearCache() {
    cache.clear();
    pathCache.clear();
}

std::string AssetManager::loadTextFile(std::string path) {
    return std::string();
}
