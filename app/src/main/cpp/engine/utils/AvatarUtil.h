#pragma once

#include "data/profile.h"
#include "engine/utils/AssetManager.h"
#include "engine/core/Types.h"
#include <string>

namespace AvatarUtil {

inline bool isRemoteUrl(const std::string& path) {
    return path.rfind("http://", 0) == 0 || path.rfind("https://", 0) == 0 ||
           path.rfind("content://", 0) == 0 || path.rfind("data:image/", 0) == 0;
}

inline std::string defaultAvatarKey() {
    return "images/ic_avatar.png";
}

inline std::string normalizePhotoUrl(std::string url) {
    size_t pos = 0;
    while ((pos = url.find("u003d", pos)) != std::string::npos) {
        url.replace(pos, 5, "=");
        pos += 1;
    }
    pos = 0;
    while ((pos = url.find("u0026", pos)) != std::string::npos) {
        url.replace(pos, 5, "&");
        pos += 1;
    }
    return url;
}

inline std::string resolvePlayerSource(const std::string& avatarUrl, bool isLocalPlayer) {
    if (!avatarUrl.empty()) return normalizePhotoUrl(avatarUrl);
    if (isLocalPlayer) {
        const ProfileManager& pm = ProfileManager::getInstance();
        if (pm.isLoggedIn() && !pm.getPhotoUrl().empty())
            return normalizePhotoUrl(pm.getPhotoUrl());
    }
    return defaultAvatarKey();
}

inline std::string resolveLocalSource() {
    return resolvePlayerSource("", true);
}

inline std::string toDisplayPath(const std::string& source) {
    if (source.empty()) return AssetManager::getImagePath(defaultAvatarKey());
    // Android loads network URLs, Play Games URIs, and shared image data asynchronously.
    if (isRemoteUrl(source)) return normalizePhotoUrl(source);
    std::string path = AssetManager::getImagePath(source);
    if (!path.empty()) return path;
    return AssetManager::getImagePath(defaultAvatarKey());
}

inline void fillAvatarImage(RenderCommand& cmd, const std::string& source,
                            float x, float y, float size) {
    cmd.type = RenderCommand::IMAGE;
    cmd.name = source;
    cmd.x = x;
    cmd.y = y;
    cmd.w = size;
    cmd.h = size;
    cmd.cornerRadius = static_cast<int>(size * 0.5f);
    cmd.imagePath = toDisplayPath(source);
}

} // namespace AvatarUtil
