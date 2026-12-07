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
    ccColor3B c10_base;    // Layer 2: Ruột tối sâu
    ccColor3B c11_edge;    // Layer 3: Viền trắng/sáng cạnh hở
    ccColor3B c12_detail;  // Layer 2 & 5: Đại kết cấu & Chi tiết ruột
    ccColor3B c13_grad;    // Layer 1 & 4: Chuyển sắc dính viền & Hào quang
    ccColor3B c14_fx;      // Layer 5 & 6: Hạt sáng & Hiệu ứng Trigger
    bool blending;
};

static std::vector<SampleItem> g_capturedSample;
static float g_sampleSpanX = 30.0f;

static const StylePalette g_palettes[11] = {
    {"", {255,255,255}, {255,255,255}, {255,255,255}, {255,255,255}, {255,255,255}, false},
    {"1. Dia Nguc",     {12, 5, 7},    {255, 235, 235}, {255, 45, 35},   {220, 15, 20},   {255, 130, 40},  true},
    {"2. Cong Nghe",    {7, 16, 30},   {210, 252, 255}, {0, 225, 255},   {15, 95, 240},   {140, 255, 255}, true},
    {"3. Mau Chu Dao",  {240, 80, 120},{255, 255, 255}, {50, 215, 245},  {155, 65, 220},  {255, 240, 110}, false},
    {"4. Thuy Trieu",   {14, 135, 145},{255, 250, 230}, {245, 210, 115}, {20, 185, 200},  {150, 255, 240}, true},
    {"5. Bloom Mode",   {35, 175, 95}, {240, 255, 245}, {150, 255, 195}, {20, 130, 65},   {210, 255, 225}, true},
    {"6. Lua (Flame)",  {24, 7, 3},    {255, 245, 200}, {255, 110, 15},  {215, 35, 10},   {255, 225, 60},  true},
    {"7. Bang Gia",     {85, 170, 225},{255, 255, 255}, {195, 242, 255}, {55, 125, 205},  {235, 250, 255}, true},
    {"8. Giac Mo",      {125, 75, 205},{255, 235, 250}, {255, 155, 220}, {85, 45, 170},   {235, 215, 255}, true},
    {"9. Co Dien 1.9",  {35, 35, 42},  {255, 255, 255}, {165, 165, 180}, {10, 10, 14},    {220, 220, 235}, false},
    {"10. Vu Tru",      {12, 7, 28},   {245, 235, 255}, {155, 80, 255},  {65, 25, 155},   {255, 235, 160}, true}
};

class AutoDecoPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    int m_selectedStyle = 1;
    int m_activeGamemode = 0;

    bool m_allowBlocks = true;
    bool m_allowSlopes = true;
    bool m_allowSpikes = false;
    bool m_macroCore = true;      // Đại kết cấu khi ruột khối lớn
    bool m_musicTriggers = true;  // Lớp 6: Trigger & Hiệu ứng riêng biệt

    std::vector<CCMenuItemSpriteExtra*> m_styleButtons;
    CCMenuItemSpriteExtra* m_btnCustom = nullptr;
    CCMenuItemSpriteExtra* m_btnBlocks = nullptr;
    CCMenuItemSpriteExtra* m_btnSlopes = nullptr;
    CCMenuItemSpriteExtra* m_btnSpikes = nullptr;
    CCMenuItemSpriteExtra* m_btnMacro = nullptr;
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
        this->setTitle("AUTO DECO v8.0 - 6 LAYERS & ALL BLOCKS");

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

        auto lblStyle = CCLabelBMFont::create("10 HE THONG DECO KHAC BIET", "bigFont.fnt");
        lblStyle->setScale(0.27f);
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

        auto lblPreview = CCLabelBMFont::create("XEM TRUOC VIEN LIEN & DAI KET CAU", "bigFont.fnt");
        lblPreview->setScale(0.24f);
        lblPreview->setColor({120, 255, 160});
        lblPreview->setPosition({350.f, 263.f});
        m_mainLayer->addChild(lblPreview);

        m_previewCanvas = CCDrawNode::create();
        m_previewCanvas->setPosition({350.f, 200.f});
        m_mainLayer->addChild(m_previewCanvas, 5);

        m_previewInfoLabel = CCLabelBMFont::create("", "chatFont.fnt");
        m_previewInfoLabel->setScale(0.50f);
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

        m_btnMacro = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Ruot Lon: BAT", true, 66.f), this, menu_selector(AutoDecoPopup::onToggleMacro)
        );
        m_btnMacro->setPosition({278.f, 78.f});
        menu->addChild(m_btnMacro);

        m_btnTrigger = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Lop FX: BAT", true, 66.f), this, menu_selector(AutoDecoPopup::onToggleTrigger)
        );
        m_btnTrigger->setPosition({350.f, 78.f});
        menu->addChild(m_btnTrigger);

        m_btnMode = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Mode: Cube", true, 66.f), this, menu_selector(AutoDecoPopup::onCycleGamemode)
        );
        m_btnMode->setPosition({422.f, 78.f});
        menu->addChild(m_btnMode);

        auto decoSpr = ButtonSprite::create("DECORATE 6 LOP", "goldFont.fnt", "GJ_button_01.png", 0.85f);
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
                    p.c10_base = {35, 180, 95}; p.c11_edge = {230, 255, 240}; p.c12_detail = {140, 255, 185};
                } else if (m_activeGamemode == 1) {
                    p.c10_base = {30, 155, 235}; p.c11_edge = {225, 248, 255}; p.c12_detail = {135, 225, 255};
                } else if (m_activeGamemode == 2) {
                    p.c10_base = {225, 55, 110}; p.c11_edge = {255, 230, 240}; p.c12_detail = {255, 145, 185};
                } else {
                    p.c10_base = {230, 140, 35}; p.c11_edge = {255, 245, 220}; p.c12_detail = {255, 200, 110};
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

    bool isRealSpikeID(int id) {
        return (id == 8 || id == 39 || id == 103 || id == 135 || id == 177 || id == 178 || id == 179);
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
        if (isRealSpikeID(id)) return false;
        if ((id >= 1 && id <= 7) || id == 83) return false;
        return true;
    }

    bool isTargetObjectValid(GameObject* obj) {
        if (!obj) return false;
        if (typeinfo_cast<EffectGameObject*>(obj) != nullptr) return false;

        int id = obj->m_objectID;
        if (isRealSpikeID(id)) return m_allowSpikes;
        if (isSlopeID(id)) return m_allowSlopes;

        bool isAlreadyDeco = (id == 211 || id == 503 || id == 506 || id == 1011 || id == 1889);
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

    void drawFakeSpikePreview(CCDrawNode* node, float cx, float cy, float halfW, float halfH, float rotDeg, ccColor4F fill, ccColor4F border) {
        float rad = -rotDeg * (3.14159265f / 180.0f);
        float c = std::cos(rad);
        float s = std::sin(rad);

        CCPoint local[3] = {
            {-halfW, -halfH},
            { halfW, -halfH},
            { 0.0f,   halfH}
        };
        CCPoint world[3];
        for (int k = 0; k < 3; ++k) {
            world[k].x = cx + (local[k].x * c - local[k].y * s);
            world[k].y = cy + (local[k].x * s + local[k].y * c);
        }
        node->drawPolygon(world, 3, fill, 0.9f, border);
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
            if (m_previewInfoLabel) m_previewInfoLabel->setString("Boi den gameplay de xem 6 lop truc tiep!");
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
        ccColor4F cBase = {pal.c10_base.r / 255.f, pal.c10_base.g / 255.f, pal.c10_base.b / 255.f, 0.95f};
        ccColor4F cEdge = {pal.c11_edge.r / 255.f, pal.c11_edge.g / 255.f, pal.c11_edge.b / 255.f, 0.95f};
        ccColor4F cDet  = {pal.c12_detail.r / 255.f, pal.c12_detail.g / 255.f, pal.c12_detail.b / 255.f, 0.92f};
        ccColor4F cGrad = {pal.c13_grad.r / 255.f, pal.c13_grad.g / 255.f, pal.c13_grad.b / 255.f, 0.40f};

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
            } else {
                // Layer 2: Nền khối liền mạch (không vẽ đường kẻ giữa các khối liền kề)
                drawRotatedQuad(m_previewCanvas, px, py, half, half, rot, cBase, 0.f, {0,0,0,0});

                // Layer 3: Chỉ vẽ đường viền sáng ở đúng các cạnh hở (Top, Bot, Left, Right)
                if (!hasTop) {
                    m_previewCanvas->drawSegment({px - half, py + half}, {px + half, py + half}, 1.0f, cEdge);
                    drawRotatedQuad(m_previewCanvas, px, py + half * 0.65f, half, half * 0.35f, 0.f, cGrad, 0.f, {0,0,0,0});
                }
                if (!hasBot) {
                    m_previewCanvas->drawSegment({px - half, py - half}, {px + half, py - half}, 1.0f, cEdge);
                }
                if (!hasLeft) {
                    m_previewCanvas->drawSegment({px - half, py - half}, {px - half, py + half}, 1.0f, cEdge);
                }
                if (!hasRight) {
                    m_previewCanvas->drawSegment({px + half, py - half}, {px + half, py + half}, 1.0f, cEdge);
                }

                // Đại kết cấu cụm lớn khi ruột rộng >= 2x2
                if (m_macroCore && isCore && getSpatialHash(gx, gy) >= 75) {
                    drawRotatedQuad(m_previewCanvas, px, py, half * 1.15f, half * 1.15f, rot + 45.f, cDet, 0.8f, cEdge);
                }

                // Layer 5: Cụm gai giả trang trí viền trắng (Lớn - Vừa - Nhỏ) trên mặt hở
                if (!hasTop && getSpatialHash(gx, gy) % 3 == 0) {
                    drawFakeSpikePreview(m_previewCanvas, px - half * 0.45f, py + half * 1.35f, half * 0.28f, half * 0.35f, 0.f, cBase, cEdge);
                    drawFakeSpikePreview(m_previewCanvas, px + half * 0.15f, py + half * 1.25f, half * 0.20f, half * 0.25f, 0.f, cBase, cEdge);
                    drawFakeSpikePreview(m_previewCanvas, px + half * 0.60f, py + half * 1.18f, half * 0.14f, half * 0.18f, 0.f, cBase, cEdge);
                }
            }
        }

        if (m_previewInfoLabel) {
            m_previewInfoLabel->setString(
                fmt::format("{} | {} khoi (6-Layer & Fake Spikes)", pal.name, validBlocks.size()).c_str()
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
        m_btnMacro->setNormalImage(makeChoiceSprite(m_macroCore ? "Ruot Lon: BAT" : "Ruot Lon: TAT", m_macroCore, 66.f));
        m_btnTrigger->setNormalImage(makeChoiceSprite(m_musicTriggers ? "Lop FX: BAT" : "Lop FX: TAT", m_musicTriggers, 66.f));

        const char* modeNames[4] = {"Mode: Cube", "Mode: Wave", "Mode: Ball", "Mode: Ship"};
        m_btnMode->setNormalImage(makeChoiceSprite(modeNames[m_activeGamemode], m_selectedStyle == 5, 66.f));

        updateLivePreview();
    }

    void onSelectStyle(CCObject* sender) { m_selectedStyle = sender->getTag(); refreshUI(); }
    void onToggleBlocks(CCObject*) { m_allowBlocks = !m_allowBlocks; refreshUI(); }
    void onToggleSlopes(CCObject*) { m_allowSlopes = !m_allowSlopes; refreshUI(); }
    void onToggleSpikes(CCObject*) { m_allowSpikes = !m_allowSpikes; refreshUI(); }
    void onToggleMacro(CCObject*) { m_macroCore = !m_macroCore; refreshUI(); }
    void onToggleTrigger(CCObject*) { m_musicTriggers = !m_musicTriggers; refreshUI(); }
    void onCycleGamemode(CCObject*) { m_activeGamemode = (m_activeGamemode + 1) % 4; m_selectedStyle = 5; refreshUI(); }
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

    void setEditorColorSafe(GJEffectManager* effMgr, int channel, ccColor3B col, bool blending) {
        if (!effMgr) return;
        auto action = effMgr->getColorAction(channel);
        if (!action) {
            action = ColorAction::create();
            effMgr->setColorAction(action, channel);
        }
        action->m_fromColor = col;
        action->m_toColor = col;
        action->m_colorID = channel;
        action->m_blending = blending;
    }

    void applyPaletteToEditor(LevelEditorLayer* editorLayer, const StylePalette& pal) {
        if (!editorLayer || !editorLayer->m_levelSettings || !editorLayer->m_levelSettings->m_effectManager) return;
        auto effMgr = editorLayer->m_levelSettings->m_effectManager;

        setEditorColorSafe(effMgr, 10, pal.c10_base, false);
        setEditorColorSafe(effMgr, 11, pal.c11_edge, pal.blending);
        setEditorColorSafe(effMgr, 12, pal.c12_detail, pal.blending);
        setEditorColorSafe(effMgr, 13, pal.c13_grad, true);
        setEditorColorSafe(effMgr, 14, pal.c14_fx, true);
    }

    // Đặt toàn bộ chuỗi Trigger (Color + Pulse + Alpha) trên Layer 6 riêng biệt (mã thuộc tính 20,6)
    void generateMusicSyncTriggers(std::stringstream& objStream, float minX, float maxX, float topY, const StylePalette& pal) {
        float beatStep = 120.0f;
        int beatIdx = 0;

        for (float tx = minX; tx <= maxX; tx += beatStep) {
            float ty = topY + 85.0f;

            // Pulse Trigger (ID 1006) trên Layer 6
            objStream << "1,1006,2," << tx << ",3," << ty
                      << ",20,6,51,11,7," << pal.c11_edge.r << ",8," << pal.c11_edge.g << ",9," << pal.c11_edge.b
                      << ",10,0.22,45,0.04;";

            // Color Trigger (ID 899) luân phiên đổi màu Hào quang & Chuyển sắc (Ch 13) trên Layer 6
            if (beatIdx % 2 == 0) {
                ccColor3B altCol = (beatIdx % 4 == 0) ? pal.c13_grad : pal.c12_detail;
                objStream << "1,899,2," << tx << ",3," << (ty + 30.0f)
                          << ",20,6,23,13,7," << altCol.r << ",8," << altCol.g << ",9," << altCol.b
                          << ",10,0.35,36,1;";
            }

            // Alpha Trigger (ID 1007) nhấp nháy lớp chi tiết/hạt sáng (Ch 14) trên Layer 6
            float targetAlpha = (beatIdx % 2 == 0) ? 0.90f : 0.30f;
            objStream << "1,1007,2," << tx << ",3," << (ty + 60.0f)
                      << ",20,6,51,14,35," << targetAlpha << ",10,0.30;";

            beatIdx++;
        }
    }
    void onDecorate(CCObject*) {
        if (!m_editorUI) return;
        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("AutoDeco v8.0", "Hay boi den gameplay can trang tri truoc!", "OK")->show();
            return;
        }

        if (m_selectedStyle == 11 && g_capturedSample.empty()) {
            FLAlertLayer::create("AutoDeco v8.0", "Chua co mau nao! Hay bam LUU MAU truoc.", "OK")->show();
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
            FLAlertLayer::create("AutoDeco v8.0", "Khong tim thay khoi hop le nao!", "OK")->show();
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
                                  << ",20,2,21," << item.colorID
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
                int hash = getSpatialHash(gx, gy);

                // Layer 1 (20,1): Hào quang môi trường khổ lớn
                if (!isCore && i % 3 == 0) {
                    objStream << "1,503,2," << x << ",3," << y << ",6," << rot
                              << ",32," << (scale * 1.9f) << ",20,1,21,13,24,-3;";
                }

                // Layer 2 (20,2): Nền khối chính + Đại kết cấu cụm lớn khi ruột rộng
                int coreBlockID = (m_selectedStyle == 2 || m_selectedStyle == 7 || m_selectedStyle == 8) ? 467 : 211;
                objStream << "1," << coreBlockID << ",2," << x << ",3," << y << ",6," << rot
                          << ",32," << scale << ",20,2,21,10,24,1;";

                if (m_macroCore && isCore && hash >= 72) {
                    // Đại kết cấu xuyên ô cho ruột rộng (>= 2x2): dùng bộ khối riêng theo từng phong cách
                    int macroID = (m_selectedStyle == 2) ? 1831 : ((m_selectedStyle == 8 || m_selectedStyle == 10) ? 1011 : 731);
                    objStream << "1," << macroID << ",2," << x << ",3," << y << ",6," << (rot + 45.f)
                              << ",32," << (scale * 1.45f) << ",20,2,21,12,24,2;";
                }

                // Layer 3 (20,3) & Layer 4 (20,4): Viền cạnh hở liền nét + Dải chuyển sắc dính viền ngoài
                if (!isSlopeID(id) && !isCore) {
                    int edgeID = (m_selectedStyle == 9 || m_selectedStyle == 1 || m_selectedStyle == 6) ? 506 : 507;
                    if (!hasTop) {
                        objStream << "1," << edgeID << ",2," << x << ",3," << y << ",6,0,32," << scale << ",20,3,21,13,22,11,24,3;";
                    }
                    if (!hasBot) {
                        objStream << "1," << edgeID << ",2," << x << ",3," << y << ",6,180,32," << scale << ",20,3,21,13,22,11,24,3;";
                    }
                    if (!hasLeft) {
                        objStream << "1," << edgeID << ",2," << x << ",3," << y << ",6,-90,32," << scale << ",20,4,21,13,22,11,24,3;";
                    }
                    if (!hasRight) {
                        objStream << "1," << edgeID << ",2," << x << ",3," << y << ",6,90,32," << scale << ",20,4,21,13,22,11,24,3;";
                    }
                } else if (isSlopeID(id)) {
                    int slopeDecoID = (m_selectedStyle == 9) ? (isWideSlope2x1(id) ? 331 : 330) : 503;
                    objStream << "1," << slopeDecoID << ",2," << x << ",3," << y << ",4," << flipX << ",5," << flipY
                              << ",6," << rot << ",32," << scale << ",20,3,21,13,22,11,24,3;";
                }
                // Layer 5 (20,5): 10 hệ thống chi tiết riêng biệt + Bộ 3 Gai Giả viền trắng không hitbox
                if (m_selectedStyle != 9) {
                    if (isCore && hash >= 58) {
                        // Phân bổ ID chi tiết ruột khác nhau hoàn toàn cho từng phong cách
                        int innerID = 1754;
                        float innerRot = rot;
                        float innerScale = scale * 0.45f;

                        if (m_selectedStyle == 1 || m_selectedStyle == 6) {
                            innerID = 508; innerRot = (hash % 4) * 90.f; innerScale = scale * 0.65f;
                        } else if (m_selectedStyle == 2) {
                            innerID = 731; innerRot = 0.f; innerScale = scale * 0.70f;
                        } else if (m_selectedStyle == 3) {
                            innerID = 211; innerRot = 45.f; innerScale = scale * 0.35f;
                        } else if (m_selectedStyle == 4 || m_selectedStyle == 5) {
                            innerID = 1011; innerRot = 0.f; innerScale = scale * 0.55f;
                        } else if (m_selectedStyle == 7) {
                            innerID = 468; innerRot = 45.f; innerScale = scale * 0.50f;
                        } else if (m_selectedStyle == 8 || m_selectedStyle == 10) {
                            innerID = 1754; innerRot = (hash % 8) * 45.f; innerScale = scale * 0.60f;
                        }

                        objStream << "1," << innerID << ",2," << x << ",3," << y
                                  << ",6," << innerRot << ",32," << innerScale
                                  << ",20,5,21,12,24,4;";
                    }

                    // Mặt trên hở & không có gai gameplay: Mọc bộ 3 Gai Giả viền trắng (Lớn - Vừa - Nhỏ) & hạt sáng
                    if (!hasTop && allGameplayCoords.count({gx, gy + 30}) == 0) {
                        if ((m_selectedStyle == 1 || m_selectedStyle == 6 || m_selectedStyle == 7) && hash % 3 == 0) {
                            // Bộ 3 gai giả viền trắng không hitbox (ID 1889 lớn, 1890 vừa, 1891 nhỏ)
                            objStream << "1,1889,2," << (x - 8.f * scale) << ",3," << (y + 21.f * scale)
                                      << ",6,0,32," << (scale * 0.85f) << ",20,5,21,10,22,11,24,4;"
                                      << "1,1890,2," << (x + 3.f * scale) << ",3," << (y + 19.f * scale)
                                      << ",6,0,32," << (scale * 0.75f) << ",20,5,21,10,22,11,24,4;"
                                      << "1,1891,2," << (x + 11.f * scale) << ",3," << (y + 17.f * scale)
                                      << ",6,0,32," << (scale * 0.65f) << ",20,5,21,10,22,11,24,4;";
                        } else if (hash % 2 == 0) {
                            int surfID = (m_selectedStyle == 2) ? 731 : 1011;
                            objStream << "1," << surfID << ",2," << x << ",3," << (y + 20.f * scale)
                                      << ",6,0,32," << (scale * 0.35f) << ",20,5,21,12,24,4;";
                        }

                        // Hạt sáng khoảng không phía trên
                        if (hash % 4 == 1) {
                            objStream << "1,1754,2," << x << ",3," << (y + 52.f * scale)
                                      << ",6,45,32," << (scale * 0.45f) << ",20,5,21,14,24,5;";
                        }
                    }

                    // Mặt dưới trần hở: Rủ gai giả ngược hoặc tinh thể ánh sáng xuống dưới
                    if (!hasBot && allGameplayCoords.count({gx, gy - 30}) == 0 && hash % 3 == 1) {
                        int botID = (m_selectedStyle == 1 || m_selectedStyle == 7) ? 1890 : 1011;
                        objStream << "1," << botID << ",2," << x << ",3," << (y - 22.f * scale)
                                  << ",6,180,32," << (scale * 0.70f) << ",20,5,21,10,22,11,24,4;";
                    }
                }
            }
        }

        // Layer 6 (20,6): Toàn bộ cụm Trigger & Hiệu ứng đồng bộ nhịp nhạc nằm trên lớp riêng biệt
        if (m_musicTriggers) {
            generateMusicSyncTriggers(objStream, minX, maxX, topY, pal);
        }

        std::string finalStr = objStream.str();
        if (!finalStr.empty()) {
            editorLayer->createObjectsFromString(finalStr, false, false);
        }

        this->onClose(nullptr);
        Notification::create(
            fmt::format("Hoan tat 6 Lop {} ({} khoi)!", pal.name, validBlocks.size()),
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
