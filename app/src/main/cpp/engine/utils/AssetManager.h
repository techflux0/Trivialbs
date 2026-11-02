#pragma once
#include <string>
#include <vector>
#include <unordered_map>
#include <atomic>
#include <mutex>
#include <cstdint>
#include <android/asset_manager.h>

class AssetManager {
public:
    static void init(AAssetManager* mgr);
    static std::vector<unsigned char> load(const std::string& path);
    static std::string getImagePath(const std::string& path);  // ADD THIS
    static std::string getAudioPath(const std::string& path);
    static void clearCache();

    static std::string loadTextFile(std::string basicString);

    // ── Splash preloading ──────────────────────────────────────────────
    // Decrypts and caches every entry in the data1/data2 packs on a
    // background thread so the splash screen can show real load progress.
    static void startPreload();
    static int  preloadTotal();     // total assets to load (0 until known)
    static int  preloadDone();      // assets decrypted+cached so far
    static bool preloadComplete();  // true once the background pass finishes

private:
    static AAssetManager* assetManager;
    static std::unordered_map<std::string, std::vector<unsigned char>> cache;
    static std::unordered_map<std::string, std::string> pathCache;
    static std::mutex cacheMutex;   // guards `cache` (shared with preload thread)

    static std::vector<unsigned char> readFromPack(const std::string& packFile, const std::string& targetPath);
    static std::vector<unsigned char> decrypt(std::vector<unsigned char> data);

    static uint32_t packCount(const std::string& packFile);
    static void     preloadPack(const std::string& packFile);

    static std::atomic<int>  s_preloadTotal;
    static std::atomic<int>  s_preloadDone;
    static std::atomic<bool> s_preloadStarted;
    static std::atomic<bool> s_preloadComplete;
};