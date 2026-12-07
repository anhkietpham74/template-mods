#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <sstream>
#include <vector>
#include <cmath>
#include <set>
#include <algorithm>
#include <utility>

using namespace geode::prelude;

struct SampleItem {
    int id;
    float dx;
    float dy;
    float rot;
    float scale;
    int colorID;
    int zOrder;
};

struct StylePalette {
    const char* name;
    ccColor3B c10_base;    // Nền tối sâu trong ruột
    ccColor3B c11_edge;    // Viền sáng cạnh hở (Blending)
    ccColor3B c12_detail;  // Chi tiết đa dạng trong ruột
    ccColor3B c13_atmos;   // Hào quang môi trường & Surface
    ccColor3B c14_air;     // Hạt sáng khoảng không (Air Deco)
    bool blending;
};

static std::vector<SampleItem> g_capturedSample;
static float g_sampleSpanX = 30.0f;

static const StylePalette g_palettes[11] = {
    {"", {255,255,255}, {255,255,255}, {255,255,255}, {255,255,255}, {255,255,255}, false},
    {"1. Dia Nguc",     {14, 6, 8},    {255, 30, 30},   {255, 115, 35},  {200, 15, 25},   {255, 180, 90},  true},
    {"2. Cong Nghe",    {8, 18, 34},   {0, 235, 255},   {110, 255, 255}, {20, 110, 255},  {180, 250, 255}, true},
    {"3. Mau Chu Dao",  {245, 85, 125},{50, 220, 250},  {255, 240, 110}, {140, 75, 235},  {255, 255, 255}, false},
    {"4. Thuy Trieu",   {15, 145, 150},{245, 215, 125}, {140, 255, 240}, {25, 195, 210},  {255, 245, 190}, true},
    {"5. Bloom Mode",   {45, 210, 110},{170, 255, 205}, {255, 255, 255}, {30, 160, 85},   {220, 255, 235}, true},
    {"6. Lua (Flame)",  {28, 8, 4},    {255, 115, 15},  {255, 235, 65},  {230, 45, 10},   {255, 210, 110}, true},
    {"7. Bang Gia",     {95, 185, 235},{225, 248, 255}, {255, 255, 255}, {65, 140, 215},  {240, 252, 255}, true},
    {"8. Giac Mo",      {135, 85, 215},{255, 160, 225}, {240, 225, 255}, {95, 55, 180},   {255, 215, 245}, true},
    {"9. Co Dien 1.9",  {38, 38, 46},  {255, 255, 255}, {175, 175, 190}, {90, 90, 105},   {230, 230, 240}, false},
    {"10. Vu Tru",      {14, 8, 30},   {160, 85, 255},  {255, 235, 165}, {75, 30, 165},   {210, 185, 255}, true}
};

class AutoDecoPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    int m_selectedStyle = 1;
    int m_activeGamemode = 0;

    bool m_allowBlocks = true;
    bool m_allowSlopes = true;
    bool m_allowSpikes = false;
    bool m_fullLayers = true;     // Bật đủ 5 lớp (Ruột + Bề mặt + Khoảng không)
    bool m_musicTriggers = true;  // Rải chuỗi Trigger theo nhịp nhạc

    std::vector<CCMenuItemSpriteExtra*> m_styleButtons;
    CCMenuItemSpriteExtra* m_btnCustom = nullptr;
    CCMenuItemSpriteExtra* m_btnBlocks = nullptr;
    CCMenuItemSpriteExtra* m_btnSlopes = nullptr;
    CCMenuItemSpriteExtra* m_btnSpikes = nullptr;
    CCMenuItemSpriteExtra* m_btnLayers = nullptr;
    CCMenuItemSpriteExtra* m_btnTrigger = nullptr;
    CCMenuItemSpriteExtra* m_btnMode = nullptr;

    CCDrawNode* m_previewCanvas = nullptr;
    CCLabelBMFont* m_previewInfoLabel = nullptr;

    ButtonSprite* makeChoiceSprite(const char* text, bool active, float width = 104.f) {
        return ButtonSprite::create(
            text, width, true, "goldFont.fnt",
            active ? "GJ_button_01.png" : "GJ_button_04.png",
            20.f, 0.45f
        );
    }

    bool init(EditorUI* editorUI) {
        if (!Popup::init(470.f, 315.f)) return false;

        m_editorUI = editorUI;
        this->setTitle("AUTO DECO v7.0 - 5 LAYERS & MUSIC SYNC");

        auto winSize = m_mainLayer->getContentSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        auto leftPanel = CCScale9Sprite::create("square02b_001.png");
        leftPanel->setColor({0, 0, 0});
        leftPanel->setOpacity(85);
        leftPanel->setContentSize({224.f, 215.f});
        leftPanel->setPosition({122.f, 165.f});
        m_mainLayer->addChild(leftPanel);

        auto lblStyle = CCLabelBMFont::create("BANG CHON 10 PHONG CACH", "bigFont.fnt");
        lblStyle->setScale(0.28f);
        lblStyle->setColor({255, 220, 100});
        lblStyle->setPosition({122.f, 263.f});
        m_mainLayer->addChild(lblStyle);

        m_styleButtons.clear();
        for (int i = 1; i <= 10; ++i) {
            int col = (i - 1) % 2;
            int row = (i - 1) / 2;
            float bx = 68.f + col * 108.f;
            float by = 240.f - row * 26.f;

            auto btn = CCMenuItemSpriteExtra::create(
                makeChoiceSprite(g_palettes[i].name, i == m_selectedStyle, 102.f),
                this, menu_selector(AutoDecoPopup::onSelectStyle)
            );
            btn->setTag(i);
            btn->setPosition({bx, by});
            menu->addChild(btn);
            m_styleButtons.push_back(btn);
        }

        std::string customTitle = fmt::format("Mau Map ({})", g_capturedSample.size());
        m_btnCustom = CCMenuItemSpriteExtra::create(
            makeChoiceSprite(customTitle.c_str(), false, 102.f),
            this, menu_selector(AutoDecoPopup::onSelectStyle)
        );
        m_btnCustom->setTag(11);
        m_btnCustom->setPosition({68.f, 80.f});
        menu->addChild(m_btnCustom);

        auto saveSpr = ButtonSprite::create("LUU MAU", 102.f, true, "goldFont.fnt", "GJ_button_02.png", 20.f, 0.45f);
        auto saveBtn = CCMenuItemSpriteExtra::create(
            saveSpr, this, menu_selector(AutoDecoPopup::onCaptureSample)
        );
        saveBtn->setPosition({176.f, 80.f});
        menu->addChild(saveBtn);

        auto previewBox = CCScale9Sprite::create("square02b_001.png");
        previewBox->setColor({10, 12, 18});
        previewBox->setOpacity(235);
        previewBox->setContentSize({215.f, 145.f});
        previewBox->setPosition({350.f, 200.f});
        m_mainLayer->addChild(previewBox);

        auto lblPreview = CCLabelBMFont::create("XEM TRUOC 5 LOP & NHIP NHAC", "bigFont.fnt");
        lblPreview->setScale(0.25f);
        lblPreview->setColor({120, 255, 160});
        lblPreview->setPosition({350.f, 263.f});
        m_mainLayer->addChild(lblPreview);

        m_previewCanvas = CCDrawNode::create();
        m_previewCanvas->setPosition({350.f, 200.f});
        m_mainLayer->addChild(m_previewCanvas, 5);

        m_previewInfoLabel = CCLabelBMFont::create("", "chatFont.fnt");
        m_previewInfoLabel->setScale(0.52f);
        m_previewInfoLabel->setColor({210, 210, 210});
        m_previewInfoLabel->setPosition({350.f, 136.f});
        m_mainLayer->addChild(m_previewInfoLabel, 6);

        m_btnBlocks = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Khoi: BAT", true, 66.f), this, menu_selector(AutoDecoPopup::onToggleBlocks)
        );
        m_btnBlocks->setPosition({278.f, 106.f});
        menu->addChild(m_btnBlocks);

        m_btnSlopes = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Doc: BAT", true, 66.f), this, menu_selector(AutoDecoPopup::onToggleSlopes)
        );
        m_btnSlopes->setPosition({350.f, 106.f});
        menu->addChild(m_btnSlopes);

        m_btnSpikes = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Gai: TAT", false, 66.f), this, menu_selector(AutoDecoPopup::onToggleSpikes)
        );
        m_btnSpikes->setPosition({422.f, 106.f});
        menu->addChild(m_btnSpikes);

        m_btnLayers = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("5 Lop: BAT", true, 66.f), this, menu_selector(AutoDecoPopup::onToggleLayers)
        );
        m_btnLayers->setPosition({278.f, 78.f});
        menu->addChild(m_btnLayers);

        m_btnTrigger = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Nhac: BAT", true, 66.f), this, menu_selector(AutoDecoPopup::onToggleTrigger)
        );
        m_btnTrigger->setPosition({350.f, 78.f});
        menu->addChild(m_btnTrigger);

        m_btnMode = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Mode: Cube", true, 66.f), this, menu_selector(AutoDecoPopup::onCycleGamemode)
        );
        m_btnMode->setPosition({422.f, 78.f});
        menu->addChild(m_btnMode);

        auto decoSpr = ButtonSprite::create("DECORATE NGAY", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        auto decoBtn = CCMenuItemSpriteExtra::create(
            decoSpr, this, menu_selector(AutoDecoPopup::onDecorate)
        );
        decoBtn->setPosition({winSize.width * 0.5f, 32.f});
        menu->addChild(decoBtn);

        refreshUI();
        return true;
    }
    StylePalette getActivePalette() {
        if (m_selectedStyle >= 1 && m_selectedStyle <= 10) {
            StylePalette p = g_palettes[m_selectedStyle];
            if (m_selectedStyle == 5) {
                if (m_activeGamemode == 0) {
                    p.c10_base = {35, 180, 95}; p.c11_edge = {160, 255, 195}; p.c13_atmos = {20, 140, 70};
                } else if (m_activeGamemode == 1) {
                    p.c10_base = {30, 155, 235}; p.c11_edge = {165, 230, 255}; p.c13_atmos = {20, 115, 200};
                } else if (m_activeGamemode == 2) {
                    p.c10_base = {225, 55, 110}; p.c11_edge = {255, 175, 205}; p.c13_atmos = {180, 35, 85};
                } else {
                    p.c10_base = {230, 140, 35}; p.c11_edge = {255, 225, 155}; p.c13_atmos = {190, 105, 20};
                }
            }
            return p;
        }
        return g_palettes[1];
    }

    int getSpatialHash(int gx, int gy) {
        int h = gx * 374761393 + gy * 668265263;
        h = (h ^ (h >> 13)) * 1274126177;
        return std::abs(h ^ (h >> 16)) % 100;
    }

    bool isSpikeID(int id) {
        return (id == 8 || id == 39 || id == 103 || id == 135 || id == 177 || id == 178 || id == 179 || id == 1889);
    }

    bool isSlopeID(int id) {
        return (id >= 289 && id <= 336) || (id >= 665 && id <= 674) || (id >= 1338 && id <= 1345);
    }

    bool isWideSlope2x1(int id) {
        return (id == 291 || id == 299 || id == 307 || id == 315 || id == 323 || id == 331 || (id >= 667 && id <= 674));
    }

    bool isPureDecoObject(GameObject* obj) {
        if (!obj) return false;
        if (typeinfo_cast<EffectGameObject*>(obj) != nullptr) return false;
        int id = obj->m_objectID;
        if (isSpikeID(id)) return false;
        if ((id >= 1 && id <= 7) || id == 83) return false;
        return true;
    }

    bool isTargetObjectValid(GameObject* obj) {
        if (!obj) return false;
        if (typeinfo_cast<EffectGameObject*>(obj) != nullptr) return false;

        int id = obj->m_objectID;
        if (isSpikeID(id)) return m_allowSpikes;
        if (isSlopeID(id)) return m_allowSlopes;

        bool isAlreadyDeco = (id == 211 || id == 503 || id == 1011 || id == 1753 || id == 506);
        if (isAlreadyDeco) return false;

        return m_allowBlocks;
    }

    void drawRotatedQuad(CCDrawNode* node, float cx, float cy, float halfW, float halfH, float rotDeg, ccColor4F fill, float borderW, ccColor4F border) {
        float rad = -rotDeg * (3.14159265f / 180.0f);
        float c = std::cos(rad);
        float s = std::sin(rad);

        CCPoint local[4] = {
            {-halfW, -halfH},
            { halfW, -halfH},
            { halfW,  halfH},
            {-halfW,  halfH}
        };
        CCPoint world[4];
        for (int k = 0; k < 4; ++k) {
            world[k].x = cx + (local[k].x * c - local[k].y * s);
            world[k].y = cy + (local[k].x * s + local[k].y * c);
        }
        node->drawPolygon(world, 4, fill, borderW, border);
    }

    void drawSlopePreview(CCDrawNode* node, float cx, float cy, float halfW, float halfH, float rotDeg, bool flipX, bool flipY, ccColor4F fill, float borderW, ccColor4F border) {
        float rad = -rotDeg * (3.14159265f / 180.0f);
        float c = std::cos(rad);
        float s = std::sin(rad);
        float sx = flipX ? -1.0f : 1.0f;
        float sy = flipY ? -1.0f : 1.0f;

        CCPoint local[3] = {
            {-halfW * sx, -halfH * sy},
            { halfW * sx, -halfH * sy},
            { halfW * sx,  halfH * sy}
        };
        CCPoint world[3];
        for (int k = 0; k < 3; ++k) {
            world[k].x = cx + (local[k].x * c - local[k].y * s);
            world[k].y = cy + (local[k].x * s + local[k].y * c);
        }
        node->drawPolygon(world, 3, fill, borderW, border);
}
    void updateLivePreview() {
        if (!m_previewCanvas || !m_editorUI) return;
        m_previewCanvas->clear();

        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            if (m_previewInfoLabel) m_previewInfoLabel->setString("Boi den gameplay de xem 5 lop truc tiep!");
            return;
        }

        std::vector<GameObject*> allGameplay;
        float minX = 999999.f, maxX = -999999.f;
        float minY = 999999.f, maxY = -999999.f;

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (!obj || typeinfo_cast<EffectGameObject*>(obj) != nullptr) continue;

            float x = obj->getPositionX();
            float y = obj->getPositionY();
            if (x < minX) minX = x;
            if (x > maxX) maxX = x;
            if (y < minY) minY = y;
            if (y > maxY) maxY = y;
            allGameplay.push_back(obj);
        }

        if (allGameplay.empty()) return;

        float spanX = std::max(30.f, (maxX - minX) + 30.f);
        float spanY = std::max(30.f, (maxY - minY) + 30.f);
        float fitScale = std::min(195.f / spanX, 115.f / spanY);
        fitScale = std::min(fitScale, 0.85f);

        float centerX = (minX + maxX) * 0.5f;
        float centerY = (minY + maxY) * 0.5f;

        for (auto obj : allGameplay) {
            float px = (obj->getPositionX() - centerX) * fitScale;
            float py = (obj->getPositionY() - centerY) * fitScale;
            float half = 15.0f * obj->getScale() * fitScale;
            drawRotatedQuad(
                m_previewCanvas, px, py, half, half, obj->getRotation(),
                {0.12f, 0.12f, 0.16f, 0.45f}, 0.6f, {0.45f, 0.45f, 0.52f, 0.6f}
            );
        }

        std::vector<GameObject*> validBlocks;
        std::set<std::pair<int, int>> occupied;
        for (auto obj : allGameplay) {
            if (!isTargetObjectValid(obj)) continue;
            int gx = static_cast<int>(std::round(obj->getPositionX()));
            int gy = static_cast<int>(std::round(obj->getPositionY()));
            if (occupied.insert({gx, gy}).second) {
                validBlocks.push_back(obj);
            }
        }

        StylePalette pal = getActivePalette();
        ccColor4F cBase = {pal.c10_base.r / 255.f, pal.c10_base.g / 255.f, pal.c10_base.b / 255.f, 0.94f};
        ccColor4F cEdge = {pal.c11_edge.r / 255.f, pal.c11_edge.g / 255.f, pal.c11_edge.b / 255.f, 0.92f};
        ccColor4F cDet  = {pal.c12_detail.r / 255.f, pal.c12_detail.g / 255.f, pal.c12_detail.b / 255.f, 0.95f};
        ccColor4F cAtm  = {pal.c13_atmos.r / 255.f, pal.c13_atmos.g / 255.f, pal.c13_atmos.b / 255.f, 0.35f};
        ccColor4F cAir  = {pal.c14_air.r / 255.f, pal.c14_air.g / 255.f, pal.c14_air.b / 255.f, 0.85f};

        for (auto obj : validBlocks) {
            float x = obj->getPositionX();
            float y = obj->getPositionY();
            int gx = static_cast<int>(std::round(x));
            int gy = static_cast<int>(std::round(y));

            float px = (x - centerX) * fitScale;
            float py = (y - centerY) * fitScale;
            float half = 15.0f * obj->getScale() * fitScale;
            float rot = obj->getRotation();
            int id = obj->m_objectID;

            bool hasTop = occupied.count({gx, gy + 30}) > 0;
            bool hasBot = occupied.count({gx, gy - 30}) > 0;
            bool hasLeft = occupied.count({gx - 30, gy}) > 0;
            bool hasRight = occupied.count({gx + 30, gy}) > 0;
            bool isCore = (hasTop && hasBot && hasLeft && hasRight);

            if (isSlopeID(id)) {
                float halfW = isWideSlope2x1(id) ? (half * 2.0f) : half;
                drawSlopePreview(m_previewCanvas, px, py, halfW, half, rot, obj->isFlipX(), obj->isFlipY(), cBase, 1.3f, cEdge);
            } else if (isCore) {
                drawRotatedQuad(m_previewCanvas, px, py, half, half, rot, cBase, 0.f, {0,0,0,0});
                int hash = getSpatialHash(gx, gy);
                if (m_fullLayers && hash >= 65) {
                    float detSize = (hash >= 88) ? (half * 0.48f) : (half * 0.30f);
                    ccColor4F detCol = (hash >= 88) ? cEdge : cDet;
                    drawRotatedQuad(m_previewCanvas, px, py, detSize, detSize, rot + 45.f, detCol, 0.f, {0,0,0,0});
                }
            } else {
                // Lớp 1: Hào quang môi trường
                drawRotatedQuad(m_previewCanvas, px, py, half * 1.35f, half * 1.35f, rot, cAtm, 0.f, {0,0,0,0});
                // Lớp 2: Nền & Viền cạnh hở
                drawRotatedQuad(m_previewCanvas, px, py, half, half, rot, cBase, 1.1f, cEdge);

                // Lớp 4 & 5: Chi tiết mọc trên mặt sàn & hạt sáng khoảng không
                if (m_fullLayers && !hasTop) {
                    drawRotatedQuad(m_previewCanvas, px, py + half * 1.25f, half * 0.25f, half * 0.35f, 0.f, cDet, 0.f, {0,0,0,0});
                    if (getSpatialHash(gx, gy) % 3 == 0) {
                        drawRotatedQuad(m_previewCanvas, px, py + half * 2.1f, half * 0.14f, half * 0.14f, 45.f, cAir, 0.f, {0,0,0,0});
                    }
                }
            }
        }

        if (m_previewInfoLabel) {
            m_previewInfoLabel->setString(
                fmt::format("{} | {} khoi (5-Layer Sync)", pal.name, validBlocks.size()).c_str()
            );
        }
    }

    void refreshUI() {
        for (int i = 1; i <= 10; ++i) {
            m_styleButtons[i - 1]->setNormalImage(
                makeChoiceSprite(g_palettes[i].name, m_selectedStyle == i, 102.f)
            );
        }

        std::string customTitle = fmt::format("Mau Map ({})", g_capturedSample.size());
        m_btnCustom->setNormalImage(makeChoiceSprite(customTitle.c_str(), m_selectedStyle == 11, 102.f));

        m_btnBlocks->setNormalImage(makeChoiceSprite(m_allowBlocks ? "Khoi: BAT" : "Khoi: TAT", m_allowBlocks, 66.f));
        m_btnSlopes->setNormalImage(makeChoiceSprite(m_allowSlopes ? "Doc: BAT" : "Doc: TAT", m_allowSlopes, 66.f));
        m_btnSpikes->setNormalImage(makeChoiceSprite(m_allowSpikes ? "Gai: BAT" : "Gai: TAT", m_allowSpikes, 66.f));
        m_btnLayers->setNormalImage(makeChoiceSprite(m_fullLayers ? "5 Lop: BAT" : "5 Lop: TAT", m_fullLayers, 66.f));
        m_btnTrigger->setNormalImage(makeChoiceSprite(m_musicTriggers ? "Nhac: BAT" : "Nhac: TAT", m_musicTriggers, 66.f));

        const char* modeNames[4] = {"Mode: Cube", "Mode: Wave", "Mode: Ball", "Mode: Ship"};
        m_btnMode->setNormalImage(makeChoiceSprite(modeNames[m_activeGamemode], m_selectedStyle == 5, 66.f));

        updateLivePreview();
    }

    void onSelectStyle(CCObject* sender) {
        m_selectedStyle = sender->getTag();
        refreshUI();
    }

    void onToggleBlocks(CCObject*) { m_allowBlocks = !m_allowBlocks; refreshUI(); }
    void onToggleSlopes(CCObject*) { m_allowSlopes = !m_allowSlopes; refreshUI(); }
    void onToggleSpikes(CCObject*) { m_allowSpikes = !m_allowSpikes; refreshUI(); }
    void onToggleLayers(CCObject*) { m_fullLayers = !m_fullLayers; refreshUI(); }
    void onToggleTrigger(CCObject*) { m_musicTriggers = !m_musicTriggers; refreshUI(); }
    void onCycleGamemode(CCObject*) {
        m_activeGamemode = (m_activeGamemode + 1) % 4;
        m_selectedStyle = 5;
        refreshUI();
    }

    void onCaptureSample(CCObject*) {
        if (!m_editorUI) return;
        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("Luu Mau Deco", "Hay boi den 1 cum deco dep trong map truoc!", "OK")->show();
            return;
        }

        float minX = 999999.f, maxX = -999999.f;
        float sumY = 0.f;
        std::vector<GameObject*> decoOnly;

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (!isPureDecoObject(obj)) continue;

            float px = obj->getPositionX();
            if (px < minX) minX = px;
            if (px > maxX) maxX = px;
            sumY += obj->getPositionY();
            decoOnly.push_back(obj);
        }

        if (decoOnly.empty()) {
            FLAlertLayer::create("Luu Mau Deco", "Khong tim thay chi tiet deco nao trong vung chon!", "OK")->show();
            return;
        }

        float rawWidth = (maxX - minX) + 30.0f;
        g_sampleSpanX = std::max(30.0f, std::round(rawWidth / 30.0f) * 30.0f);

        float anchorX = minX;
        float anchorY = sumY / decoOnly.size();

        g_capturedSample.clear();
        for (auto obj : decoOnly) {
            int col = obj->m_baseColor ? obj->m_baseColor->m_colorID : 1;
            g_capturedSample.push_back({
                obj->m_objectID,
                obj->getPositionX() - anchorX,
                obj->getPositionY() - anchorY,
                obj->getRotation(),
                obj->getScale(),
                col,
                obj->m_zOrder
            });
        }

        m_selectedStyle = 11;
        refreshUI();
        Notification::create(
            fmt::format("Da luu {} chi tiet deco!", g_capturedSample.size()),
            NotificationIcon::Success
        )->show();
}
    void applyPaletteToEditor(LevelEditorLayer* editorLayer, const StylePalette& pal) {
        if (!editorLayer || !editorLayer->m_levelSettings || !editorLayer->m_levelSettings->m_effectManager) return;
        auto effMgr = editorLayer->m_levelSettings->m_effectManager;

        if (auto c10 = effMgr->getColorAction(10)) {
            c10->m_fromColor = pal.c10_base; c10->m_toColor = pal.c10_base; c10->m_blending = false;
        }
        if (auto c11 = effMgr->getColorAction(11)) {
            c11->m_fromColor = pal.c11_edge; c11->m_toColor = pal.c11_edge; c11->m_blending = pal.blending;
        }
        if (auto c12 = effMgr->getColorAction(12)) {
            c12->m_fromColor = pal.c12_detail; c12->m_toColor = pal.c12_detail; c12->m_blending = pal.blending;
        }
        if (auto c13 = effMgr->getColorAction(13)) {
            c13->m_fromColor = pal.c13_atmos; c13->m_toColor = pal.c13_atmos; c13->m_blending = true;
        }
        if (auto c14 = effMgr->getColorAction(14)) {
            c14->m_fromColor = pal.c14_air; c14->m_toColor = pal.c14_air; c14->m_blending = true;
        }
    }

    // Tự động phân tích chiều dài nhạc của đoạn chọn & rải chuỗi Trigger đa dạng (Color + Pulse + Alpha)
    void generateMusicSyncTriggers(std::stringstream& objStream, float minX, float maxX, float topY, const StylePalette& pal) {
        float beatStep = 120.0f; // Mỗi 4 ô lưới = 1 nhịp phách chuẩn
        int beatIdx = 0;

        for (float tx = minX; tx <= maxX; tx += beatStep) {
            float ty = topY + 75.0f;

            // 1. Pulse Trigger (ID 1006) đánh sáng viền (Ch 11) mỗi nhịp phách
            objStream << "1,1006,2," << tx << ",3," << ty
                      << ",51,11,7," << pal.c11_edge.r << ",8," << pal.c11_edge.g << ",9," << pal.c11_edge.b
                      << ",10,0.22,45,0.04;";

            // 2. Color Trigger (ID 899) luân phiên đổi sắc thái cho Hào quang môi trường (Ch 13) mỗi 2 nhịp
            if (beatIdx % 2 == 0) {
                ccColor3B altCol = (beatIdx % 4 == 0) ? pal.c13_atmos : pal.c12_detail;
                objStream << "1,899,2," << tx << ",3," << (ty + 30.0f)
                          << ",23,13,7," << altCol.r << ",8," << altCol.g << ",9," << altCol.b
                          << ",10,0.35,36,1;";
            }

            // 3. Alpha Trigger (ID 1007) tạo hiệu ứng nhấp nháy mờ ảo cho Hạt sáng không gian (Ch 14)
            float targetAlpha = (beatIdx % 2 == 0) ? 0.85f : 0.25f;
            objStream << "1,1007,2," << tx << ",3," << (ty + 60.0f)
                      << ",51,14,35," << targetAlpha << ",10,0.30;";

            beatIdx++;
        }
    }

    void onDecorate(CCObject*) {
        if (!m_editorUI) return;
        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("AutoDeco v7.0", "Hay boi den gameplay can trang tri truoc!", "OK")->show();
            return;
        }

        if (m_selectedStyle == 11 && g_capturedSample.empty()) {
            FLAlertLayer::create("AutoDeco v7.0", "Chua co mau nao! Hay bam LUU MAU truoc.", "OK")->show();
            return;
        }

        auto editorLayer = LevelEditorLayer::get();
        if (!editorLayer) return;

        std::vector<GameObject*> validBlocks;
        std::set<std::pair<int, int>> occupiedCoords;
        std::set<std::pair<int, int>> allGameplayCoords;

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (!obj || typeinfo_cast<EffectGameObject*>(obj) != nullptr) continue;

            int gx = static_cast<int>(std::round(obj->getPositionX()));
            int gy = static_cast<int>(std::round(obj->getPositionY()));
            allGameplayCoords.insert({gx, gy});

            if (isTargetObjectValid(obj) && occupiedCoords.insert({gx, gy}).second) {
                validBlocks.push_back(obj);
            }
        }

        if (validBlocks.empty()) {
            FLAlertLayer::create("AutoDeco v7.0", "Khong tim thay khoi hop le nao!", "OK")->show();
            return;
        }

        std::sort(validBlocks.begin(), validBlocks.end(), [](GameObject* a, GameObject* b) {
            return a->getPositionX() < b->getPositionX();
        });

        StylePalette pal = getActivePalette();
        applyPaletteToEditor(editorLayer, pal);

        std::stringstream objStream;
        float minX = validBlocks.front()->getPositionX();
        float maxX = validBlocks.back()->getPositionX();
        float topY = validBlocks.front()->getPositionY();
        for (auto obj : validBlocks) {
            if (obj->getPositionY() > topY) topY = obj->getPositionY();
}
        if (m_selectedStyle == 11) {
            float lastTileAnchorX = -999999.f;
            for (auto obj : validBlocks) {
                float x = obj->getPositionX();
                float y = obj->getPositionY();
                if (x - lastTileAnchorX >= g_sampleSpanX - 5.0f) {
                    lastTileAnchorX = x;
                    float scale = obj->getScale();
                    for (const auto& item : g_capturedSample) {
                        objStream << "1," << item.id
                                  << ",2," << (x + item.dx * scale)
                                  << ",3," << (y + item.dy * scale)
                                  << ",6," << item.rot
                                  << ",32," << (item.scale * scale)
                                  << ",21," << item.colorID
                                  << ",24," << item.zOrder << ";";
                    }
                }
            }
        } else {
            for (size_t i = 0; i < validBlocks.size(); ++i) {
                auto obj = validBlocks[i];
                float x = obj->getPositionX();
                float y = obj->getPositionY();
                float rot = obj->getRotation();
                float scale = obj->getScale();
                int flipX = obj->isFlipX() ? 1 : 0;
                int flipY = obj->isFlipY() ? 1 : 0;
                int id = obj->m_objectID;

                int gx = static_cast<int>(std::round(x));
                int gy = static_cast<int>(std::round(y));

                bool hasTop = occupiedCoords.count({gx, gy + 30}) > 0;
                bool hasBot = occupiedCoords.count({gx, gy - 30}) > 0;
                bool hasLeft = occupiedCoords.count({gx - 30, gy}) > 0;
                bool hasRight = occupiedCoords.count({gx + 30, gy}) > 0;
                bool isCore = (hasTop && hasBot && hasLeft && hasRight);

                if (m_selectedStyle == 9) {
                    if (isSlopeID(id)) {
                        int mirrorSlopeID = isWideSlope2x1(id) ? 331 : 330;
                        objStream << "1," << mirrorSlopeID
                                  << ",2," << x << ",3," << y
                                  << ",4," << flipX << ",5," << flipY
                                  << ",6," << rot << ",32," << scale
                                  << ",21,10,22,11,24,1;";
                    } else if (isCore) {
                        objStream << "1,211,2," << x << ",3," << y
                                  << ",6," << rot << ",32," << scale
                                  << ",21,10,24,1;";
                    } else {
                        float edgeRot = 0.0f;
                        if (hasTop && !hasBot) edgeRot = 180.0f;
                        else if (hasLeft && !hasRight) edgeRot = 90.0f;
                        else if (hasRight && !hasLeft) edgeRot = -90.0f;

                        objStream << "1,506,2," << x << ",3," << y
                                  << ",6," << (rot + edgeRot) << ",32," << scale
                                  << ",21,10,22,11,24,1;";
                    }
                    continue;
                }
                // Kiến trúc 5 lớp chuẩn mực cho tất cả phong cách Top Demon
                if (isSlopeID(id)) {
                    objStream << "1,211,2," << x << ",3," << y
                              << ",6," << rot << ",32," << scale
                              << ",21,10,24,1;"
                              << "1,503,2," << x << ",3," << y
                              << ",6," << rot << ",32," << (scale * 1.15f)
                              << ",21,11,24,-1;";
                } else if (isCore) {
                    // Lớp 2 (Z 1): Ruột tối sâu hợp nhất liền một khối
                    objStream << "1,211,2," << x << ",3," << y
                              << ",6," << rot << ",32," << scale
                              << ",21,10,24,1;";

                    // Lớp 3 (Z 2): Đa dạng họa tiết bên trong ruột khối (tỷ lệ 65/25/10)
                    int hash = getSpatialHash(gx, gy);
                    if (m_fullLayers && hash >= 65) {
                        if (hash >= 90) {
                            // 10% điểm nhấn phát sáng tròn (ID 1011, Ch 11)
                            objStream << "1,1011,2," << x << ",3," << y
                                      << ",6," << rot << ",32," << (scale * 0.70f)
                                      << ",21,11,24,2;";
                        } else if (hash >= 78) {
                            // 12% khung mạch cơ khí xoay chéo (ID 1753, Ch 12)
                            objStream << "1,1753,2," << x << ",3," << y
                                      << ",6," << (rot + 45.f) << ",32," << (scale * 0.50f)
                                      << ",21,12,24,2;";
                        } else {
                            // 13% lõi khối phụ nhỏ tạo độ sâu (ID 211, Ch 12)
                            objStream << "1,211,2," << x << ",3," << y
                                      << ",6," << rot << ",32," << (scale * 0.38f)
                                      << ",21,12,24,2;";
                        }
                    }
                } else {
                    // Lớp 2 (Z 1): Khối biên tối + viền sáng sắc nét
                    objStream << "1,211,2," << x << ",3," << y
                              << ",6," << rot << ",32," << scale
                              << ",21,10,24,1;"
                              << "1,1753,2," << x << ",3," << y
                              << ",6," << rot << ",32," << scale
                              << ",21,11,24,2;";

                    // Lớp 1 (Z -3): Hào quang môi trường khổ lớn (1.9x)
                    if (i % 3 == 0) {
                        objStream << "1,503,2," << x << ",3," << y
                                  << ",6," << rot << ",32," << (scale * 1.90f)
                                  << ",21,13,24,-3;";
                    }

                    // Lớp 4 (Z 3) & Lớp 5 (Z 4): Chi tiết mọc trên mặt sàn + hạt sáng khoảng không
                    if (m_fullLayers) {
                        int hash = getSpatialHash(gx, gy);
                        // Nếu mặt trên hở và KHÔNG có gai gameplay chiếm chỗ -> mọc chi tiết bề mặt + hạt bay
                        if (!hasTop && allGameplayCoords.count({gx, gy + 30}) == 0) {
                            if (hash % 2 == 0) {
                                objStream << "1,1753,2," << x << ",3," << (y + 20.f * scale)
                                          << ",6,45,32," << (scale * 0.35f)
                                          << ",21,12,24,3;";
                            }
                            if (hash % 3 == 0) {
                                objStream << "1,1011,2," << x << ",3," << (y + 52.f * scale)
                                          << ",6,0,32," << (scale * 0.28f)
                                          << ",21,14,24,4;";
                            }
                        }
                        // Nếu mặt dưới trần hở -> rủ tinh thể/hạt sáng xuống dưới
                        if (!hasBot && allGameplayCoords.count({gx, gy - 30}) == 0 && hash % 3 == 1) {
                            objStream << "1,1011,2," << x << ",3," << (y - 38.f * scale)
                                      << ",6,0,32," << (scale * 0.30f)
                                      << ",21,14,24,4;";
                        }
                    }
                }
            }
        }

        // Gọi hàm tự động phân tích nhịp nhạc & đặt chuỗi Trigger đa dạng (Pulse + Color + Alpha)
        if (m_musicTriggers) {
            generateMusicSyncTriggers(objStream, minX, maxX, topY, pal);
        }

        std::string finalStr = objStream.str();
        if (!finalStr.empty()) {
            editorLayer->createObjectsFromString(finalStr, false, false);
        }

        this->onClose(nullptr);
        Notification::create(
            fmt::format("Hoan tat 5 Lop {} ({} khoi)!", pal.name, validBlocks.size()),
            NotificationIcon::Success
        )->show();
    }

public:
    static AutoDecoPopup* create(EditorUI* editorUI) {
        auto ret = new AutoDecoPopup();
        if (ret && ret->init(editorUI)) {
            ret->autorelease();
            return ret;
        }
        delete ret;
        return nullptr;
    }
};

class $modify(MyEditorUI, EditorUI) {
    bool init(LevelEditorLayer* editorLayer) {
        if (!EditorUI::init(editorLayer)) return false;

        auto winSize = CCDirector::sharedDirector()->getWinSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        this->addChild(menu, 100);

        auto spr = ButtonSprite::create("DECO", "goldFont.fnt", "GJ_button_01.png", 0.6f);
        auto btn = CCMenuItemSpriteExtra::create(
            spr, this, menu_selector(MyEditorUI::onOpenAutoDeco)
        );
        btn->setPosition({45.f, winSize.height - 135.f});
        menu->addChild(btn);

        return true;
    }

    void onOpenAutoDeco(CCObject*) {
        if (auto popup = AutoDecoPopup::create(this)) {
            popup->show();
        }
    }
};
