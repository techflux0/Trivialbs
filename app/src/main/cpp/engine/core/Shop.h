#pragma once
#include "Types.h"
#include "imgui.h"
#include <functional>
#include <string>
#include <unordered_map>
#include <vector>

struct ShopItem {
    std::string id;
    std::string iconName;
    int         price;          // currency cost (gems for converts/boosts); 0 for IAP
    std::string description;
    std::string rewardType;     // "coins" | "gems" | "boost" | "hint" | "feature"
    int         rewardAmount;
    bool        iap = false;        // true => real-money Google Play purchase
    std::string productId = "";     // Play product id when iap == true
    std::string defaultPrice = ""; // fallback price label until Play prices load
};

class ImGuiShopPopup {
public:
    bool isVisible = false;
    std::vector<ShopItem> items;

    std::function<void(const ShopItem&)> onPurchase;
    std::function<void()>                onClose;

    void        init(float screenW, float screenH);
    void        show();
    void        hide();
    void        update(float dt);

    std::string                onTouch(float tx, float ty);
    void                       onTouchMoved(float tx, float ty, float dt);
    void                       onDragEnded();
    std::vector<RenderCommand> getRenderCommands() const;

    std::string renderImGui();

private:
    float _W                = 0.f;
    float _H                = 0.f;
    float _animProgress     = 0.f;
    float _bgAlpha          = 0.f;
    float _currentScale     = 0.9f;
    bool  _isClosing        = false;
    float _scrollY          = 0.f;
    float _dragStartY       = 0.f;
    float _dragStartScrollY = 0.f;
    bool  _isDragging       = false;

    ImFont* _titleFont = nullptr; // Font for "SHOP"
    ImFont* _descFont  = nullptr; // Font for "50 COINS", "+30 SECONDS"
    ImFont* _btnFont   = nullptr; // Font for "$100", "5 GEMS"

    bool        _texturesLoaded = false;
    ImTextureID _closeTex       = (ImTextureID)0;
    std::unordered_map<std::string, ImTextureID> _textures;

    void        setupItems();
    void        ensureTextures();
    std::string renderItemCard(const ShopItem& item, float itemW, float itemH);
};
