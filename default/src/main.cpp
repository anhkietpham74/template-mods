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
