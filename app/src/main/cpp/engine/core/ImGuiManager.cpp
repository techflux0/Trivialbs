//
// Created by Flux on 07/06/2026.
//
#include "ImGuiManager.h"
#include "../imgui/backends/imgui_impl_opengl3.h"
#include "engine/ui/UIFonts.h"
#include "engine/utils/AssetManager.h"
#include "jni/image_loader.h"
#include <GLES3/gl3.h>
#include <android/log.h>
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <thread>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_STDIO
#define STBI_ONLY_PNG
#define STBI_ONLY_JPEG
#define STBI_ONLY_BMP
#define STBI_ONLY_GIF
#include "stb_image.h"


#define LOG_TAG "ImGuiManager"
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)

ImGuiManager& ImGuiManager::getInstance() {
    static ImGuiManager inst;
    return inst;
}

void ImGuiManager::init(float screenW, float screenH) {
    _W = screenW;
    _H = screenH;

    IMGUI_CHECKVERSION();
    if (_initialized && ImGui::GetCurrentContext() != nullptr) {
        // Surface resized / rotated: only the size and the single UI scale change.
        ImGui::GetIO().DisplaySize = ImVec2(_W, _H);
        ImGui::GetIO().DisplayFramebufferScale = ImVec2(1.f, 1.f);
        UIFonts::setScreen(_W, _H);
        return;
    }
    if (ImGui::GetCurrentContext() != nullptr) {
        shutdown();
    }

    ImGui::CreateContext();

    ImGuiIO& io        = ImGui::GetIO();
    io.ConfigFlags    |= ImGuiConfigFlags_NoMouseCursorChange;
    io.IniFilename     = nullptr;
    io.LogFilename     = nullptr;
    io.DisplaySize     = ImVec2(_W, _H);
    io.DisplayFramebufferScale = ImVec2(1.f, 1.f);

    ImGuiStyle& s      = ImGui::GetStyle();
    s.WindowRounding   = 12.f;
    s.ChildRounding    =  8.f;
    s.FrameRounding    =  6.f;
    s.ScrollbarRounding=  4.f;
    s.ScrollbarSize    = 14.f;
    s.WindowBorderSize =  2.f;
    s.ChildBorderSize  =  0.f;
    s.ItemSpacing      = ImVec2(8.f, 8.f);
    s.TouchExtraPadding= ImVec2(6.f, 6.f);
    // Smoother edges for the rounded panels / pills this UI is built from.
    s.AntiAliasedLines = true;
    s.AntiAliasedLinesUseTex = true;
    s.AntiAliasedFill  = true;
    s.CircleTessellationMaxError = 0.25f;
    s.CurveTessellationTol       = 0.8f;

    // Fonts are created here, once, before the first frame, in a fixed order.
    // Every popup asks UIFonts for what it needs; nobody calls AddFont*() itself.
    UIFonts::build();
    UIFonts::setScreen(_W, _H);

    ImGui_ImplOpenGL3_Init("#version 300 es");

    _initialized = true;
}

void ImGuiManager::shutdown() {
    ImGuiContext* ctx = ImGui::GetCurrentContext();
    if (!_initialized && ctx == nullptr) return;

    for (auto& [key, tex] : _textureCache) {
        GLuint id = static_cast<GLuint>(static_cast<uint64_t>(tex));
        if (id) glDeleteTextures(1, &id);
    }
    _textureCache.clear();

    if (ctx != nullptr) {
        ImGuiIO& io = ImGui::GetIO();
        if (io.BackendRendererUserData != nullptr) {
            ImGui_ImplOpenGL3_Shutdown();
        }
        UIFonts::release();     // font pointers die with the context
        ImGui::DestroyContext();
    }
    _initialized = false;
}

void ImGuiManager::newFrame(float dt) {
    if (!_initialized) return;

    ImGuiIO& io   = ImGui::GetIO();
    io.DisplaySize = ImVec2(_W, _H);
    io.DeltaTime   = (dt > 0.0001f) ? dt : (1.f / 60.f);

    ImGui_ImplOpenGL3_NewFrame();
    ImGui::NewFrame();
}

void ImGuiManager::render() {
    if (!_initialized) return;
    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
}

ImTextureID ImGuiManager::loadTexture(const std::string& assetPath) {
    auto it = _textureCache.find(assetPath);
    if (it != _textureCache.end()) return it->second;

    std::vector<unsigned char> bytes;
    const bool remote = assetPath.rfind("http://", 0) == 0 ||
                        assetPath.rfind("https://", 0) == 0 ||
                        assetPath.rfind("content://", 0) == 0 ||
                        assetPath.rfind("data:image/", 0) == 0;
    if (remote) {
        std::lock_guard<std::mutex> lock(_remoteTextureMutex);
        auto ready = _remoteTextureBytes.find(assetPath);
        if (ready != _remoteTextureBytes.end()) {
            bytes = std::move(ready->second);
            _remoteTextureBytes.erase(ready);
        } else {
            const auto now = std::chrono::steady_clock::now();
            const auto retry = _remoteRetryAfter.find(assetPath);
            if (_remoteTexturePending.find(assetPath) == _remoteTexturePending.end() &&
                (retry == _remoteRetryAfter.end() || now >= retry->second)) {
                ImageLoader::prepare();
                _remoteTexturePending.insert(assetPath);
                std::thread([this, assetPath]() {
                    auto downloaded = ImageLoader::fetchUrl(assetPath);
                    std::lock_guard<std::mutex> taskLock(_remoteTextureMutex);
                    _remoteTexturePending.erase(assetPath);
                    if (!downloaded.empty()) {
                        _remoteTextureBytes[assetPath] = std::move(downloaded);
                        _remoteRetryAfter.erase(assetPath);
                    } else {
                        _remoteRetryAfter[assetPath] = std::chrono::steady_clock::now() +
                                                      std::chrono::seconds(30);
                    }
                }).detach();
            }
            return (ImTextureID)0;
        }
    } else {
        bytes = AssetManager::load(assetPath);
    }
    if (bytes.empty()) {
        if (!remote) _textureCache[assetPath] = (ImTextureID)0;
        return (ImTextureID)0;
    }

    int w = 0, h = 0, channels = 0;
    unsigned char* pixels = stbi_load_from_memory(
            bytes.data(),
            static_cast<int>(bytes.size()),
            &w, &h, &channels,
            4);          // force RGBA output

    if (!pixels) {
        assetPath.c_str(), stbi_failure_reason();
        if (!remote) _textureCache[assetPath] = static_cast<ImTextureID>(0);
        else {
            std::lock_guard<std::mutex> lock(_remoteTextureMutex);
            _remoteRetryAfter[assetPath] = std::chrono::steady_clock::now() +
                                          std::chrono::seconds(30);
        }
        return static_cast<ImTextureID>(0);
    }

    GLuint texId = 0;
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S,     GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T,     GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0,
                 GL_RGBA, GL_UNSIGNED_BYTE, pixels);
    glGenerateMipmap(GL_TEXTURE_2D);   // downscaled icons no longer shimmer
    glBindTexture(GL_TEXTURE_2D, 0);

    stbi_image_free(pixels);

    ImTextureID tid = static_cast<ImTextureID>(static_cast<uint64_t>(texId));
    _textureCache[assetPath] = tid;
    return tid;
}

void ImGuiManager::freeTexture(const std::string& assetPath) {
    auto it = _textureCache.find(assetPath);
    if (it == _textureCache.end()) return;

    GLuint id = static_cast<GLuint>(static_cast<uint64_t>(it->second));
    if (id) glDeleteTextures(1, &id);
    _textureCache.erase(it);
}

void ImGuiManager::onTouchDown(float x, float y) {
    if (!_initialized) return;
    ImGuiIO& io = ImGui::GetIO();
    io.AddMousePosEvent(x, y);
    io.AddMouseButtonEvent(0, true);
}

void ImGuiManager::onTouchUp(float x, float y) {
    if (!_initialized) return;
    ImGuiIO& io = ImGui::GetIO();
    io.AddMousePosEvent(x, y);
    io.AddMouseButtonEvent(0, false);
}

void ImGuiManager::onTouchMove(float x, float y) {
    if (!_initialized) return;
    ImGui::GetIO().AddMousePosEvent(x, y);
}
