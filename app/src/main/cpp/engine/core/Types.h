#pragma once
#include <string>
#include <vector>
#include <cstdio>

struct Rect {
    float x, y, w, h;
    bool contains(float px, float py) const {
        return px >= x && px <= x + w && py >= y && py <= y + h;
    }
};

struct RenderCommand {

    enum Type {
        IMAGE,
        RECT,
        TEXT,
        SCISSOR
    };

    Type type;

    float x = 0, y = 0, w = 0, h = 0;

    std::string name;

    std::string imagePath;

    std::vector<unsigned char> imageData;

    std::vector<uint8_t> pixelData;

    unsigned int color = 0xFF000000;

    int textSize = 16;
    bool bold = false;
    char align = 'L';

    int cornerRadius = 0;

    bool shadow = false;
    float shadowDx = 6.f;
    float shadowDy = 8.f;
    float shadowBlur = 18.f;
    unsigned int shadowColor = 0x66000000;
    std::string imageName;

    bool enable = true;
};


namespace Json {

    static inline std::string str(const std::string& s) {
        std::string r = "\"";
        for (char c : s) {
            if      (c == '"')  r += "\\\"";
            else if (c == '\\') r += "\\\\";
            else if (c == '\n') r += "\\n";
            else                r += c;
        }
        return r + "\"";
    }

    static inline std::string color(unsigned int c) {
        char buf[12];
        snprintf(buf, sizeof(buf), "\"#%08X\"", c);
        return buf;
    }

    static inline std::string commandToJson(const RenderCommand& cmd) {
        char buf[640];
        switch (cmd.type) {
            case RenderCommand::IMAGE: {
                // Image paths can contain a compact inline avatar, so build
                // this command dynamically instead of truncating it to buf.
                // The Android renderer prefers `p`; omit the duplicate `n`
                // when a path is present to keep each frame payload smaller.
                std::string out = "{\"t\":\"img\",\"n\":";
                out += str(cmd.imagePath.empty() ? cmd.name : std::string());
                snprintf(buf, sizeof(buf),
                         ",\"x\":%.1f,\"y\":%.1f,\"w\":%.1f,\"h\":%.1f,\"p\":",
                         cmd.x, cmd.y, cmd.w, cmd.h);
                out += buf;
                out += str(cmd.imagePath);
                snprintf(buf, sizeof(buf), ",\"r\":%d}", cmd.cornerRadius);
                out += buf;
                return out;
            }
            case RenderCommand::RECT:
                snprintf(buf, sizeof(buf),
                         "{\"t\":\"rct\",\"x\":%.1f,\"y\":%.1f,\"w\":%.1f,\"h\":%.1f,"
                         "\"c\":%s,\"r\":%d,"
                         "\"sh\":%d,\"sdx\":%.1f,\"sdy\":%.1f,\"sbl\":%.1f,\"sc\":%s}",
                         cmd.x, cmd.y, cmd.w, cmd.h,
                         color(cmd.color).c_str(), cmd.cornerRadius,
                         cmd.shadow ? 1 : 0,
                         cmd.shadowDx, cmd.shadowDy, cmd.shadowBlur,
                         color(cmd.shadowColor).c_str());
                break;
            case RenderCommand::TEXT:
                snprintf(buf, sizeof(buf),
                         "{\"t\":\"txt\",\"s\":%s,\"x\":%.1f,\"y\":%.1f,\"w\":%.1f,\"h\":%.1f,"
                         "\"sz\":%d,\"c\":%s,\"b\":%d,\"a\":\"%c\"}",
                         str(cmd.name).c_str(), cmd.x, cmd.y, cmd.w, cmd.h,
                         cmd.textSize, color(cmd.color).c_str(),
                         cmd.bold ? 1 : 0, cmd.align);
                break;
            case RenderCommand::SCISSOR:
                snprintf(buf, sizeof(buf),
                         "{\"t\":\"scp\",\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d,\"e\":%d}",
                         static_cast<int>(cmd.x), static_cast<int>(cmd.y),
                         static_cast<int>(cmd.w), static_cast<int>(cmd.h),
                         cmd.enable ? 1 : 0);
                break;
        }
        return buf;
    }

    static inline std::string arrayToJson(const std::vector<RenderCommand>& cmds) {
        std::string out = "[";
        for (size_t i = 0; i < cmds.size(); i++) {
            if (i > 0) out += ",";
            out += commandToJson(cmds[i]);
        }
        return out + "]";
    }

}
