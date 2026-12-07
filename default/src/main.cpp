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
    ccColor3B primary;
    ccColor3B secondary;
    ccColor3B detail;
    bool blending;
};

static std::vector<SampleItem> g_capturedSample;
static float g_sampleSpanX = 30.0f;

static const StylePalette g_palettes[11] = {
    {"", {255,255,255}, {255,255,255}, {255,255,255}, false},
    {"1. Dia Nguc",     {12, 8, 10},     {255, 25, 25},   {255, 110, 40},  true},
    {"2. Cong Nghe",    {10, 20, 36},    {0, 230, 255},   {140, 255, 255}, true},
    {"3. Mau Chu Dao",  {255, 95, 130},  {55, 215, 245},  {255, 245, 120}, false},
    {"4. Thuy Trieu",   {18, 165, 160},  {245, 215, 130}, {160, 255, 245}, true},
    {"5. Bloom Mode",   {55, 225, 120},  {180, 255, 210}, {255, 255, 255}, true},
    {"6. Lua (Flame)",  {30, 10, 5},     {255, 120, 15},  {255, 235, 60},  true},
    {"7. Bang Gia",     {115, 200, 245}, {225, 248, 255}, {255, 255, 255}, true},
    {"8. Giac Mo",      {155, 105, 235}, {255, 165, 225}, {240, 225, 255}, true},
    {"9. Co Dien 1.9",  {40, 40, 48},    {255, 255, 255}, {175, 175, 190}, false},
    {"10. Vu Tru",      {16, 10, 34},    {155, 85, 255},  {255, 240, 180}, true}
};

class AutoDecoPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    int m_selectedStyle = 1;
    int m_activeGamemode = 0;

    bool m_allowBlocks = true;
    bool m_allowSlopes = true;
    bool m_allowSpikes = false;
    bool m_innerDetails = true;
    bool m_addPulseTrigger = true;

    std::vector<CCMenuItemSpriteExtra*> m_styleButtons;
    CCMenuItemSpriteExtra* m_btnCustom = nullptr;
    CCMenuItemSpriteExtra* m_btnBlocks = nullptr;
    CCMenuItemSpriteExtra* m_btnSlopes = nullptr;
    CCMenuItemSpriteExtra* m_btnSpikes = nullptr;
    CCMenuItemSpriteExtra* m_btnDetails = nullptr;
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
        this->setTitle("AUTO DECO v6.0 - SMART EDGE & CORE");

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

        auto lblPreview = CCLabelBMFont::create("XEM TRUOC LIEN KHOI (EDGE & CORE)", "bigFont.fnt");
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

        m_btnDetails = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Ruot: BAT", true, 66.f), this, menu_selector(AutoDecoPopup::onToggleDetails)
        );
        m_btnDetails->setPosition({278.f, 78.f});
        menu->addChild(m_btnDetails);

        m_btnTrigger = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Trig: BAT", true, 66.f), this, menu_selector(AutoDecoPopup::onToggleTrigger)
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
                    p.primary = {45, 220, 115}; p.secondary = {170, 255, 200};
                } else if (m_activeGamemode == 1) {
                    p.primary = {40, 185, 255}; p.secondary = {175, 235, 255};
                } else if (m_activeGamemode == 2) {
                    p.primary = {255, 75, 130}; p.secondary = {255, 180, 210};
                } else {
                    p.primary = {255, 165, 45}; p.secondary = {255, 230, 165};
                }
            }
            return p;
        }
        return g_palettes[1];
    }

    // Hàm tạo giá trị ngẫu nhiên ổn định theo tọa độ lưới để rải chi tiết 70/20/10 tự nhiên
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
            if (m_previewInfoLabel) m_previewInfoLabel->setString("Boi den gameplay de xem mau truc tiep!");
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
        ccColor4F cPrim = {pal.primary.r / 255.f, pal.primary.g / 255.f, pal.primary.b / 255.f, 0.94f};
        ccColor4F cSec  = {pal.secondary.r / 255.f, pal.secondary.g / 255.f, pal.secondary.b / 255.f, 0.90f};
        ccColor4F cDet  = {pal.detail.r / 255.f, pal.detail.g / 255.f, pal.detail.b / 255.f, 0.95f};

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
                drawSlopePreview(m_previewCanvas, px, py, halfW, half, rot, obj->isFlipX(), obj->isFlipY(), cPrim, 1.3f, cSec);
            } else if (isCore) {
                // Ô ruột bên trong: Nối liền nền tối sạch + rải chi tiết 70/20/10
                drawRotatedQuad(m_previewCanvas, px, py, half, half, rot, cPrim, 0.f, {0,0,0,0});
                int hash = getSpatialHash(gx, gy);
                if (m_innerDetails && hash >= 70) {
                    float detSize = (hash >= 90) ? (half * 0.45f) : (half * 0.28f);
                    ccColor4F detCol = (hash >= 90) ? cSec : cDet;
                    drawRotatedQuad(m_previewCanvas, px, py, detSize, detSize, rot + 45.f, detCol, 0.f, {0,0,0,0});
                }
            } else {
                // Ô biên ngoài cùng: Phủ hào quang + viền sáng nổi bật
                drawRotatedQuad(m_previewCanvas, px, py, half * 1.15f, half * 1.15f, rot, {cSec.r, cSec.g, cSec.b, 0.30f}, 0.f, {0,0,0,0});
                drawRotatedQuad(m_previewCanvas, px, py, half, half, rot, cPrim, 1.1f, cSec);
            }
        }

        if (m_previewInfoLabel) {
            m_previewInfoLabel->setString(
                fmt::format("{} | {} khoi (Smart Edge & Core)", pal.name, validBlocks.size()).c_str()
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
        m_btnDetails->setNormalImage(makeChoiceSprite(m_innerDetails ? "Ruot: BAT" : "Ruot: TAT", m_innerDetails, 66.f));
        m_btnTrigger->setNormalImage(makeChoiceSprite(m_addPulseTrigger ? "Trig: BAT" : "Trig: TAT", m_addPulseTrigger, 66.f));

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
    void onToggleDetails(CCObject*) { m_innerDetails = !m_innerDetails; refreshUI(); }
    void onToggleTrigger(CCObject*) { m_addPulseTrigger = !m_addPulseTrigger; refreshUI(); }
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
            c10->m_fromColor = pal.primary;
            c10->m_toColor = pal.primary;
            c10->m_blending = false;
        }
        if (auto c11 = effMgr->getColorAction(11)) {
            c11->m_fromColor = pal.secondary;
            c11->m_toColor = pal.secondary;
            c11->m_blending = pal.blending;
        }
        if (auto c12 = effMgr->getColorAction(12)) {
            c12->m_fromColor = pal.detail;
            c12->m_toColor = pal.detail;
            c12->m_blending = pal.blending;
        }
    }

    void onDecorate(CCObject*) {
        if (!m_editorUI) return;
        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("AutoDeco v6.0", "Hay boi den gameplay can trang tri truoc!", "OK")->show();
            return;
        }

        if (m_selectedStyle == 11 && g_capturedSample.empty()) {
            FLAlertLayer::create("AutoDeco v6.0", "Chua co mau nao! Hay bam LUU MAU truoc.", "OK")->show();
            return;
        }

        auto editorLayer = LevelEditorLayer::get();
        if (!editorLayer) return;

        std::vector<GameObject*> validBlocks;
        std::set<std::pair<int, int>> occupiedCoords;

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (!isTargetObjectValid(obj)) continue;

            int gridX = static_cast<int>(std::round(obj->getPositionX()));
            int gridY = static_cast<int>(std::round(obj->getPositionY()));

            if (occupiedCoords.insert({gridX, gridY}).second) {
                validBlocks.push_back(obj);
            }
        }

        if (validBlocks.empty()) {
            FLAlertLayer::create("AutoDeco v6.0", "Khong tim thay khoi hop le nao!", "OK")->show();
            return;
        }

        std::sort(validBlocks.begin(), validBlocks.end(), [](GameObject* a, GameObject* b) {
            return a->getPositionX() < b->getPositionX();
        });

        StylePalette pal = getActivePalette();
        applyPaletteToEditor(editorLayer, pal);

        std::stringstream objStream;
        float minX = validBlocks.front()->getPositionX();
        float avgY = validBlocks.front()->getPositionY();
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

                if (isSlopeID(id)) {
                    objStream << "1,211,2," << x << ",3," << y
                              << ",6," << rot << ",32," << scale
                              << ",21,10,24,1;"
                              << "1,503,2," << x << ",3," << y
                              << ",6," << rot << ",32," << (scale * 1.15f)
                              << ",21,11,24,-1;";
                } else if (isCore) {
                    objStream << "1,211,2," << x << ",3," << y
                              << ",6," << rot << ",32," << scale
                              << ",21,10,24,1;";

                    int hash = getSpatialHash(gx, gy);
                    if (m_innerDetails && hash >= 70) {
                        if (hash >= 90) {
                            objStream << "1,1011,2," << x << ",3," << y
                                      << ",6," << rot << ",32," << (scale * 0.65f)
                                      << ",21,11,24,2;";
                        } else {
                            objStream << "1,1753,2," << x << ",3," << y
                                      << ",6," << (rot + 45.f) << ",32," << (scale * 0.45f)
                                      << ",21,12,24,2;";
                        }
                    }
                } else {
                    objStream << "1,211,2," << x << ",3," << y
                              << ",6," << rot << ",32," << scale
                              << ",21,10,24,1;"
                              << "1,1753,2," << x << ",3," << y
                              << ",6," << rot << ",32," << scale
                              << ",21,11,24,2;";

                    if (i % 3 == 0) {
                        objStream << "1,503,2," << x << ",3," << y
                                  << ",6," << rot << ",32," << (scale * 1.80f)
                                  << ",21,11,24,-2;";
                    }
                }
            }
        }

        if (m_addPulseTrigger) {
            objStream << "1,1006,2," << (minX - 30.f) << ",3," << (avgY + 60.f)
                      << ",51,11,7," << pal.secondary.r << ",8," << pal.secondary.g << ",9," << pal.secondary.b
                      << ",10,0.22,45,0.05;";
        }

        std::string finalStr = objStream.str();
        if (!finalStr.empty()) {
            editorLayer->createObjectsFromString(finalStr, false, false);
        }

        this->onClose(nullptr);
        Notification::create(
            fmt::format("Hoan tat {} ({} khoi Edge & Core)!", pal.name, validBlocks.size()),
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
