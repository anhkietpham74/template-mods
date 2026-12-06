#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <sstream>

using namespace geode::prelude;

enum class DecoStyle {
    Hell = 1,
    Modern = 2,
    NineCircles = 3
};

class AutoDecoPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    DecoStyle m_selectedStyle = DecoStyle::Hell;
    bool m_includeSpikes = false;

    CCMenuItemToggler* m_hellToggle = nullptr;
    CCMenuItemToggler* m_modernToggle = nullptr;
    CCMenuItemToggler* m_ncToggle = nullptr;

    bool init(EditorUI* editorUI) {
        if (!Popup::init(320.f, 220.f)) return false;

        m_editorUI = editorUI;
        this->setTitle("AUTO DECO");

        auto winSize = m_mainLayer->getContentSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        // Style 1: Sakupen / Hell
        m_hellToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(AutoDecoPopup::onSelectStyle), 0.75f
        );
        m_hellToggle->setTag(1);
        m_hellToggle->toggle(true);
        m_hellToggle->setPosition({winSize.width * 0.22f, winSize.height * 0.66f});
        menu->addChild(m_hellToggle);

        auto hellLabel = CCLabelBMFont::create("Sakupen / Hell", "bigFont.fnt");
        hellLabel->setScale(0.42f);
        hellLabel->setColor({255, 70, 70});
        hellLabel->setPosition({winSize.width * 0.56f, winSize.height * 0.66f});
        m_mainLayer->addChild(hellLabel);

        // Style 2: Modern Shadow
        m_modernToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(AutoDecoPopup::onSelectStyle), 0.75f
        );
        m_modernToggle->setTag(2);
        m_modernToggle->setPosition({winSize.width * 0.22f, winSize.height * 0.51f});
        menu->addChild(m_modernToggle);

        auto modernLabel = CCLabelBMFont::create("Modern Shadow", "bigFont.fnt");
        modernLabel->setScale(0.42f);
        modernLabel->setColor({100, 220, 255});
        modernLabel->setPosition({winSize.width * 0.56f, winSize.height * 0.51f});
        m_mainLayer->addChild(modernLabel);

        // Style 3: Nine Circles
        m_ncToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(AutoDecoPopup::onSelectStyle), 0.75f
        );
        m_ncToggle->setTag(3);
        m_ncToggle->setPosition({winSize.width * 0.22f, winSize.height * 0.36f});
        menu->addChild(m_ncToggle);

        auto ncLabel = CCLabelBMFont::create("Nine Circles", "bigFont.fnt");
        ncLabel->setScale(0.42f);
        ncLabel->setColor({255, 220, 80});
        ncLabel->setPosition({winSize.width * 0.56f, winSize.height * 0.36f});
        m_mainLayer->addChild(ncLabel);

        // Toggle Include Spikes
        auto spikeToggle = CCMenuItemToggler::createWithStandardSprites(
            this, menu_selector(AutoDecoPopup::onToggleSpikes), 0.65f
        );
        spikeToggle->setPosition({winSize.width * 0.22f, winSize.height * 0.21f});
        menu->addChild(spikeToggle);

        auto spikeLabel = CCLabelBMFont::create("Include Spikes", "goldFont.fnt");
        spikeLabel->setScale(0.42f);
        spikeLabel->setPosition({winSize.width * 0.56f, winSize.height * 0.21f});
        m_mainLayer->addChild(spikeLabel);

        // Nút DECORATE màu xanh lá
        auto decoSpr = ButtonSprite::create("DECORATE", "goldFont.fnt", "GJ_button_01.png", 0.8f);
        auto decoBtn = CCMenuItemSpriteExtra::create(
            decoSpr, this, menu_selector(AutoDecoPopup::onDecorate)
        );
        decoBtn->setPosition({winSize.width * 0.5f, 28.f});
        menu->addChild(decoBtn);

        return true;
    }

    void onSelectStyle(CCObject* sender) {
        int tag = sender->getTag();
        m_selectedStyle = static_cast<DecoStyle>(tag);
        m_hellToggle->toggle(tag == 1);
        m_modernToggle->toggle(tag == 2);
        m_ncToggle->toggle(tag == 3);
    }

    void onToggleSpikes(CCObject*) {
        m_includeSpikes = !m_includeSpikes;
    }

    void onDecorate(CCObject*) {
        if (!m_editorUI) return;
        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("AutoDeco", "Hay boi den (Swipe) cac khoi block truoc!", "OK")->show();
            return;
        }

        auto editorLayer = LevelEditorLayer::get();
        if (!editorLayer) return;

        std::stringstream objStream;
        int count = 0;

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (!obj) continue;

            // Bỏ qua gai cơ bản (ID 8, 39) nếu chưa bật Include Spikes
            if (!m_includeSpikes && (obj->m_objectID == 8 || obj->m_objectID == 39)) {
                continue;
            }

            float x = obj->getPositionX();
            float y = obj->getPositionY();
            float rot = obj->getRotation();
            float scale = obj->getScale();

            if (m_selectedStyle == DecoStyle::Hell) {
                // Đổi màu khối gốc sang kênh 10 (đặt kênh 10 màu đen trong Editor) và phủ Glow đỏ (ID 1889, kênh 11)
                if (obj->m_baseColor) {
                    obj->m_baseColor->m_colorID = 10;
                }
                objStream << "1,1889,2," << x << ",3," << y
                          << ",6," << rot << ",32," << scale
                          << ",21,11,24,5;";
                count++;
            } else if (m_selectedStyle == DecoStyle::Modern) {
                // Tạo khối đổ bóng lệch dưới phải (ID 211, kênh 12)
                objStream << "1,211,2," << (x + 4.0f) << ",3," << (y - 4.0f)
                          << ",6," << rot << ",32," << scale
                          << ",21,12,24,-1;";
                count++;
            } else if (m_selectedStyle == DecoStyle::NineCircles) {
                // Tạo sọc sáng luân phiên kênh 13 và 14
                int channel = (i % 2 == 0) ? 13 : 14;
                objStream << "1,1889,2," << x << ",3," << y
                          << ",6," << rot << ",32," << scale
                          << ",21," << channel << ",24,5;";
                count++;
            }
        }

        std::string finalStr = objStream.str();
        if (!finalStr.empty()) {
            // Tạo object qua LevelEditorLayer với noUndo = false để Ctrl+Z / nút Undo hoạt động bình thường
            editorLayer->createObjectsFromString(finalStr, false, false);
        }

        this->onClose(nullptr);
        Notification::create(fmt::format("Da deco {} khoi!", count), NotificationIcon::Success)->show();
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
