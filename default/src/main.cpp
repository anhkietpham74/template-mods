#include <Geode/Geode.hpp>
#include <Geode/ui/Popup.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <sstream>
#include <vector>
#include <cmath>
#include <set>
#include <map>
#include <algorithm>
#include <utility>

using namespace geode::prelude;

struct DecoPiece {
    int id;
    float rot;
    float scale;
    int baseCol;
    int detailCol;
    int zOrder;
};

struct CapturedColor {
    int channel;
    ccColor3B rgb;
    bool blending;
};

// Bộ Gen Thẩm Mỹ bóc tách từ map khác (không lưu tọa độ cứng để tránh Copy-Paste y xi)
struct StyleDNA {
    bool hasData = false;
    DecoPiece coreBlock = {211, 0.f, 1.0f, 10, 11, 1};
    std::vector<DecoPiece> innerPatterns; // Hoa văn, chi tiết bên trong ruột
    std::vector<DecoPiece> edgeDetails;   // Viền cạnh sáng
    std::vector<DecoPiece> outerSpikes;   // Gai giả & chi tiết mọc mặt ngoài
    std::vector<CapturedColor> colors;
    std::map<int, int> idCounts;
};

static StyleDNA g_slots[10];

class AutoDecoPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    int m_selectedSlot = 0;

    bool m_allowBlocks = true;
    bool m_allowSlopes = true;
    bool m_allowSpikes = false;
    bool m_copyColors = true;

    std::vector<CCMenuItemSpriteExtra*> m_slotButtons;
    CCMenuItemSpriteExtra* m_btnBlocks = nullptr;
    CCMenuItemSpriteExtra* m_btnSlopes = nullptr;
    CCMenuItemSpriteExtra* m_btnSpikes = nullptr;
    CCMenuItemSpriteExtra* m_btnColors = nullptr;

    CCDrawNode* m_previewCanvas = nullptr;
    CCLabelBMFont* m_idTableLabel = nullptr;
    CCLabelBMFont* m_statusLabel = nullptr;

    ButtonSprite* makeChoiceSprite(const char* text, bool active, float width = 102.f) {
        return ButtonSprite::create(
            text, width, true, "goldFont.fnt",
            active ? "GJ_button_01.png" : "GJ_button_04.png",
            20.f, 0.45f
        );
    }

    bool init(EditorUI* editorUI) {
        if (!Popup::init(475.f, 320.f)) return false;

        m_editorUI = editorUI;
        this->setTitle("AUTO DECO v11.0 - STYLE DNA SYNTHESIZER");

        auto winSize = m_mainLayer->getContentSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        auto leftPanel = CCScale9Sprite::create("square02b_001.png");
        leftPanel->setColor({0, 0, 0});
        leftPanel->setOpacity(85);
        leftPanel->setContentSize({224.f, 218.f});
        leftPanel->setPosition({122.f, 166.f});
        m_mainLayer->addChild(leftPanel);

        auto lblLeft = CCLabelBMFont::create("10 BO GEN PHONG CACH MAP KHAC", "bigFont.fnt");
        lblLeft->setScale(0.26f);
        lblLeft->setColor({255, 220, 100});
        lblLeft->setPosition({122.f, 265.f});
        m_mainLayer->addChild(lblLeft);

        m_slotButtons.clear();
        for (int i = 0; i < 10; ++i) {
            int col = i % 2;
            int row = i / 2;
            float bx = 68.f + col * 108.f;
            float by = 242.f - row * 26.f;

            auto btn = CCMenuItemSpriteExtra::create(
                makeChoiceSprite("Trong", i == m_selectedSlot, 102.f),
                this, menu_selector(AutoDecoPopup::onSelectSlot)
            );
            btn->setTag(i);
            btn->setPosition({bx, by});
            menu->addChild(btn);
            m_slotButtons.push_back(btn);
        }

        auto saveSpr = ButtonSprite::create("HOC PHONG CACH", 132.f, true, "goldFont.fnt", "GJ_button_02.png", 21.f, 0.44f);
        auto saveBtn = CCMenuItemSpriteExtra::create(
            saveSpr, this, menu_selector(AutoDecoPopup::onLearnStyleFromSelection)
        );
        saveBtn->setPosition({95.f, 80.f});
        menu->addChild(saveBtn);

        auto clearSpr = ButtonSprite::create("XOA O", 65.f, true, "goldFont.fnt", "GJ_button_06.png", 21.f, 0.45f);
        auto clearBtn = CCMenuItemSpriteExtra::create(
            clearSpr, this, menu_selector(AutoDecoPopup::onClearSlot)
        );
        clearBtn->setPosition({195.f, 80.f});
        menu->addChild(clearBtn);

        auto previewBox = CCScale9Sprite::create("square02b_001.png");
        previewBox->setColor({10, 12, 18});
        previewBox->setOpacity(235);
        previewBox->setContentSize({218.f, 105.f});
        previewBox->setPosition({352.f, 222.f});
        m_mainLayer->addChild(previewBox);

        auto lblPreview = CCLabelBMFont::create("XEM TRUOC AP DUNG LEN MAP BAN", "bigFont.fnt");
        lblPreview->setScale(0.24f);
        lblPreview->setColor({120, 255, 160});
        lblPreview->setPosition({352.f, 265.f});
        m_mainLayer->addChild(lblPreview);

        m_previewCanvas = CCDrawNode::create();
        m_previewCanvas->setPosition({352.f, 222.f});
        m_mainLayer->addChild(m_previewCanvas, 5);

        auto tableBox = CCScale9Sprite::create("square02b_001.png");
        tableBox->setColor({18, 22, 30});
        tableBox->setOpacity(220);
        tableBox->setContentSize({218.f, 52.f});
        tableBox->setPosition({352.f, 138.f});
        m_mainLayer->addChild(tableBox);

        m_idTableLabel = CCLabelBMFont::create("Bang VAT LIEU: Chua hoc mau nao", "chatFont.fnt");
        m_idTableLabel->setScale(0.52f);
        m_idTableLabel->setColor({255, 235, 150});
        m_idTableLabel->setPosition({352.f, 138.f});
        m_mainLayer->addChild(m_idTableLabel, 6);

        m_btnBlocks = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Khoi: BAT", true, 52.f), this, menu_selector(AutoDecoPopup::onToggleBlocks)
        );
        m_btnBlocks->setPosition({270.f, 92.f});
        menu->addChild(m_btnBlocks);

        m_btnSlopes = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Doc: BAT", true, 52.f), this, menu_selector(AutoDecoPopup::onToggleSlopes)
        );
        m_btnSlopes->setPosition({325.f, 92.f});
        menu->addChild(m_btnSlopes);

        m_btnSpikes = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Gai: TAT", false, 52.f), this, menu_selector(AutoDecoPopup::onToggleSpikes)
        );
        m_btnSpikes->setPosition({380.f, 92.f});
        menu->addChild(m_btnSpikes);

        m_btnColors = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Mau: BAT", true, 52.f), this, menu_selector(AutoDecoPopup::onToggleColors)
        );
        m_btnColors->setPosition({435.f, 92.f});
        menu->addChild(m_btnColors);

        m_statusLabel = CCLabelBMFont::create("", "chatFont.fnt");
        m_statusLabel->setScale(0.50f);
        m_statusLabel->setColor({190, 220, 255});
        m_statusLabel->setPosition({352.f, 66.f});
        m_mainLayer->addChild(m_statusLabel);

        auto decoSpr = ButtonSprite::create("DUNG DECO LEN MAP", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        auto decoBtn = CCMenuItemSpriteExtra::create(
            decoSpr, this, menu_selector(AutoDecoPopup::onDecorate)
        );
        decoBtn->setPosition({winSize.width * 0.5f, 32.f});
        menu->addChild(decoBtn);

        refreshUI();
        return true;
    }
    int getSpatialHash(int gx, int gy) {
        int h = gx * 374761393 + gy * 668265263;
        h = (h ^ (h >> 13)) * 1274126177;
        return std::abs(h ^ (h >> 16)) % 100;
    }

    int getMatchingFakeSpikeID(int realID) {
        if (realID == 8 || realID == 135 || realID == 177) return 1889;
        if (realID == 39 || realID == 178) return 1890;
        if (realID == 103 || realID == 179) return 1891;
        return 0;
    }

    bool isRealSpikeID(int id) {
        return getMatchingFakeSpikeID(id) != 0;
    }

    bool isFakeSpikeID(int id) {
        return (id == 1889 || id == 1890 || id == 1891 || id == 421 || id == 422);
    }

    bool isSlopeID(int id) {
        return (id >= 289 && id <= 336) || (id >= 665 && id <= 674) || (id >= 1338 && id <= 1345);
    }

    bool isPureDecoObject(GameObject* obj) {
        if (!obj) return false;
        if (typeinfo_cast<EffectGameObject*>(obj) != nullptr) return false;
        int id = obj->m_objectID;
        if (isRealSpikeID(id)) return false;
        if ((id >= 1 && id <= 7) || id == 83) return false;
        return true;
    }

    bool isTargetSurfaceValid(GameObject* obj) {
        if (!obj) return false;
        if (typeinfo_cast<EffectGameObject*>(obj) != nullptr) return false;
        int id = obj->m_objectID;
        if (isRealSpikeID(id)) return m_allowSpikes;
        if (isSlopeID(id)) return m_allowSlopes;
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

    void drawSpikePreview(CCDrawNode* node, float cx, float cy, float halfW, float halfH, float rotDeg, ccColor4F fill, ccColor4F border) {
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

    ccColor4F lookupSlotColor(const StyleDNA& dna, int channelID, float alpha, ccColor4F fallback) {
        for (const auto& c : dna.colors) {
            if (c.channel == channelID) {
                return {c.rgb.r / 255.f, c.rgb.g / 255.f, c.rgb.b / 255.f, alpha};
            }
        }
        return fallback;
    }

    // Xem trước trực tiếp phong cách đã học lên chính hình dáng gameplay của map bạn
    void updateLivePreviewAndTable() {
        if (!m_previewCanvas) return;
        m_previewCanvas->clear();

        const StyleDNA& dna = g_slots[m_selectedSlot];
        if (!dna.hasData) {
            if (m_idTableLabel) {
                m_idTableLabel->setString(
                    fmt::format("Mau {} dang trong!\nSang map khac boi den deco roi bam HOC PHONG CACH.", m_selectedSlot + 1).c_str()
                );
            }
            return;
        }

        // Hiển thị bảng phân loại vật liệu bóc tách được từ map kia
        std::stringstream tableStream;
        tableStream << "Loi: ID " << dna.coreBlock.id
                    << " | Hoa van: " << dna.innerPatterns.size()
                    << " | Vien: " << dna.edgeDetails.size()
                    << " | Gai ngoai: " << dna.outerSpikes.size() << "\nID dung: ";
        int shown = 0;
        for (const auto& kv : dna.idCounts) {
            if (shown > 0) tableStream << ", ";
            tableStream << kv.first << "(x" << kv.second << ")";
            shown++;
            if (shown >= 5) {
                if (dna.idCounts.size() > 5) tableStream << "...";
                break;
            }
        }
        if (m_idTableLabel) {
            m_idTableLabel->setString(tableStream.str().c_str());
        }

        if (!m_editorUI) return;
        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) return;

        std::vector<GameObject*> validBlocks;
        std::set<std::pair<int, int>> occupied;
        float minX = 999999.f, maxX = -999999.f, minY = 999999.f, maxY = -999999.f;

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (!isTargetSurfaceValid(obj)) continue;
            int gx = static_cast<int>(std::round(obj->getPositionX()));
            int gy = static_cast<int>(std::round(obj->getPositionY()));
            if (occupied.insert({gx, gy}).second) {
                validBlocks.push_back(obj);
                if (obj->getPositionX() < minX) minX = obj->getPositionX();
                if (obj->getPositionX() > maxX) maxX = obj->getPositionX();
                if (obj->getPositionY() < minY) minY = obj->getPositionY();
                if (obj->getPositionY() > maxY) maxY = obj->getPositionY();
            }
        }

        if (validBlocks.empty()) return;

        float spanX = std::max(30.f, (maxX - minX) + 30.f);
        float spanY = std::max(30.f, (maxY - minY) + 30.f);
        float fitScale = std::min(190.f / spanX, 85.f / spanY);
        fitScale = std::min(fitScale, 0.85f);

        float centerX = (minX + maxX) * 0.5f;
        float centerY = (minY + maxY) * 0.5f;

        ccColor4F cBase = lookupSlotColor(dna, dna.coreBlock.baseCol, 0.92f, {0.15f, 0.15f, 0.2f, 0.92f});
        ccColor4F cEdge = {1.0f, 1.0f, 1.0f, 0.95f};
        if (!dna.edgeDetails.empty()) {
            cEdge = lookupSlotColor(dna, dna.edgeDetails[0].baseCol, 0.95f, cEdge);
        }
        ccColor4F cInner = {0.9f, 0.3f, 0.3f, 0.9f};
        if (!dna.innerPatterns.empty()) {
            cInner = lookupSlotColor(dna, dna.innerPatterns[0].baseCol, 0.9f, cInner);
        }

        for (auto obj : validBlocks) {
            float x = obj->getPositionX();
            float y = obj->getPositionY();
            int gx = static_cast<int>(std::round(x));
            int gy = static_cast<int>(std::round(y));

            float px = (x - centerX) * fitScale;
            float py = (y - centerY) * fitScale;
            float half = 15.0f * obj->getScale() * fitScale;

            bool hasTop = occupied.count({gx, gy + 30}) > 0;
            bool hasBot = occupied.count({gx, gy - 30}) > 0;
            bool hasLeft = occupied.count({gx - 30, gy}) > 0;
            bool hasRight = occupied.count({gx + 30, gy}) > 0;

            drawRotatedQuad(m_previewCanvas, px, py, half, half, 0.f, cBase, 0.f, {0,0,0,0});

            if (!hasTop) m_previewCanvas->drawSegment({px - half, py + half}, {px + half, py + half}, 1.0f, cEdge);
            if (!hasBot) m_previewCanvas->drawSegment({px - half, py - half}, {px + half, py - half}, 1.0f, cEdge);
            if (!hasLeft) m_previewCanvas->drawSegment({px - half, py - half}, {px - half, py + half}, 1.0f, cEdge);
            if (!hasRight) m_previewCanvas->drawSegment({px + half, py - half}, {px + half, py + half}, 1.0f, cEdge);

            if (!dna.innerPatterns.empty() && getSpatialHash(gx, gy) >= 45) {
                drawRotatedQuad(m_previewCanvas, px, py, half * 0.45f, half * 0.45f, 45.f, cInner, 0.f, {0,0,0,0});
            }

            if (!hasTop && !dna.outerSpikes.empty() && getSpatialHash(gx, gy) % 3 == 0) {
                drawSpikePreview(m_previewCanvas, px, py + half * 1.25f, half * 0.25f, half * 0.30f, 0.f, cBase, cEdge);
            }
        }
}
    void refreshUI() {
        for (int i = 0; i < 10; ++i) {
            std::string label = g_slots[i].hasData
                ? fmt::format("Gen {} ({} ID)", i + 1, g_slots[i].idCounts.size())
                : fmt::format("Gen {} [Trong]", i + 1);
            m_slotButtons[i]->setNormalImage(
                makeChoiceSprite(label.c_str(), m_selectedSlot == i, 102.f)
            );
        }

        m_btnBlocks->setNormalImage(makeChoiceSprite(m_allowBlocks ? "Khoi: BAT" : "Khoi: TAT", m_allowBlocks, 52.f));
        m_btnSlopes->setNormalImage(makeChoiceSprite(m_allowSlopes ? "Doc: BAT" : "Doc: TAT", m_allowSlopes, 52.f));
        m_btnSpikes->setNormalImage(makeChoiceSprite(m_allowSpikes ? "Gai: BAT" : "Gai: TAT", m_allowSpikes, 52.f));
        m_btnColors->setNormalImage(makeChoiceSprite(m_copyColors ? "Mau: BAT" : "Mau: TAT", m_copyColors, 52.f));

        int selCount = 0;
        if (m_editorUI && m_editorUI->getSelectedObjects()) {
            selCount = m_editorUI->getSelectedObjects()->count();
        }
        if (m_statusLabel) {
            m_statusLabel->setString(
                fmt::format("Dang chon: Gen {} | Vung boi den: {} obj", m_selectedSlot + 1, selCount).c_str()
            );
        }

        updateLivePreviewAndTable();
    }

    void onSelectSlot(CCObject* sender) {
        m_selectedSlot = sender->getTag();
        refreshUI();
    }

    void onToggleBlocks(CCObject*) { m_allowBlocks = !m_allowBlocks; refreshUI(); }
    void onToggleSlopes(CCObject*) { m_allowSlopes = !m_allowSlopes; refreshUI(); }
    void onToggleSpikes(CCObject*) { m_allowSpikes = !m_allowSpikes; refreshUI(); }
    void onToggleColors(CCObject*) { m_copyColors = !m_copyColors; refreshUI(); }

    void onClearSlot(CCObject*) {
        g_slots[m_selectedSlot] = StyleDNA();
        refreshUI();
        Notification::create(fmt::format("Da xoa Gen {}!", m_selectedSlot + 1), NotificationIcon::Info)->show();
    }

    // Bóc tách "Bộ Gen Thẩm Mỹ" (Lõi, Hoa văn ruột, Viền, Gai ngoài) chứ KHÔNG lưu tọa độ Copy-Paste cứng
    void onLearnStyleFromSelection(CCObject*) {
        if (!m_editorUI) return;
        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("Hoc Phong Cach", "Hay boi den 1 cum deco o map khac truoc!", "OK")->show();
            return;
        }

        std::vector<GameObject*> decoList;
        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (isPureDecoObject(obj)) {
                decoList.push_back(obj);
            }
        }

        if (decoList.empty()) {
            FLAlertLayer::create("Hoc Phong Cach", "Khong tim thay vat lieu deco nao trong vung chon!", "OK")->show();
            return;
        }

        StyleDNA dna;
        dna.hasData = true;
        std::set<int> usedChannels;
        std::map<int, int> baseBlockFreq;
        std::map<int, DecoPiece> samplePieceByID;

        for (auto obj : decoList) {
            int id = obj->m_objectID;
            float sc = obj->getScale();
            float rot = obj->getRotation();
            int bCol = obj->m_baseColor ? obj->m_baseColor->m_colorID : 1;
            int dCol = obj->m_detailColor ? obj->m_detailColor->m_colorID : 1;
            if (bCol > 0) usedChannels.insert(bCol);
            if (dCol > 0) usedChannels.insert(dCol);

            dna.idCounts[id]++;
            DecoPiece piece = {id, rot, sc, bCol, dCol, obj->m_zOrder};
            samplePieceByID[id] = piece;

            // Phân loại thông minh theo đặc tính hình học của vật thể bên map kia
            if (isFakeSpikeID(id)) {
                dna.outerSpikes.push_back(piece);
            } else if (id == 1753 || id == 503) {
                dna.edgeDetails.push_back(piece);
            } else if (sc >= 0.85f && std::fmod(std::abs(rot), 90.0f) < 1.0f && (id == 211 || id == 467 || id == 731)) {
                baseBlockFreq[id]++;
            } else {
                // Các chi tiết xoay góc (45°), kích thước nhỏ/vừa, vòng tròn, sao, họa tiết -> Hoa văn bên trong ruột
                dna.innerPatterns.push_back(piece);
            }
        }

        // Chọn khối xuất hiện nhiều nhất làm Lõi nền (Core Block)
        int bestCoreID = 211;
        int maxFreq = 0;
        for (const auto& kv : baseBlockFreq) {
            if (kv.second > maxFreq) {
                maxFreq = kv.second;
                bestCoreID = kv.first;
            }
        }
        if (samplePieceByID.count(bestCoreID)) {
            dna.coreBlock = samplePieceByID[bestCoreID];
            dna.coreBlock.scale = 1.0f;
            dna.coreBlock.rot = 0.0f;
        }

        // Lưu trọn bộ kênh màu RGB & Blending của map gốc
        if (auto editorLayer = LevelEditorLayer::get()) {
            if (editorLayer->m_levelSettings && editorLayer->m_levelSettings->m_effectManager) {
                auto effMgr = editorLayer->m_levelSettings->m_effectManager;
                for (int ch : usedChannels) {
                    if (ch >= 1000) continue;
                    if (auto act = effMgr->getColorAction(ch)) {
                        dna.colors.push_back({ch, act->m_fromColor, act->m_blending});
                    }
                }
            }
        }

        g_slots[m_selectedSlot] = dna;
        refreshUI();
        Notification::create(
            fmt::format("Da hoc xong Gen {} ({} loai vat lieu)!", m_selectedSlot + 1, dna.idCounts.size()),
            NotificationIcon::Success
        )->show();
}
    void restoreSlotColorsToEditor(LevelEditorLayer* editorLayer, const StyleDNA& dna) {
        if (!m_copyColors || !editorLayer || !editorLayer->m_levelSettings || !editorLayer->m_levelSettings->m_effectManager) return;
        auto effMgr = editorLayer->m_levelSettings->m_effectManager;

        for (const auto& c : dna.colors) {
            if (c.channel <= 0 || c.channel >= 1000) continue;
            auto action = effMgr->getColorAction(c.channel);
            if (!action) {
                action = ColorAction::create();
                effMgr->setColorAction(action, c.channel);
            }
            action->m_fromColor = c.rgb;
            action->m_toColor = c.rgb;
            action->m_colorID = c.channel;
            action->m_blending = c.blending;
        }
    }

    // Tự dựng lại deco theo đúng hình dáng gameplay của map bạn (dựa trên Bộ Gen Thẩm Mỹ đã học)
    void onDecorate(CCObject*) {
        if (!m_editorUI) return;
        const StyleDNA& dna = g_slots[m_selectedSlot];

        if (!dna.hasData) {
            FLAlertLayer::create("AutoDeco v11.0", "O Gen nay dang trong! Hay sang map khac bam HOC PHONG CACH truoc.", "OK")->show();
            return;
        }

        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("AutoDeco v11.0", "Hay boi den gameplay map cua ban can dung deco truoc!", "OK")->show();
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

            if (isTargetSurfaceValid(obj) && occupiedCoords.insert({gx, gy}).second) {
                validBlocks.push_back(obj);
            }
        }

        if (validBlocks.empty()) {
            FLAlertLayer::create("AutoDeco v11.0", "Khong tim thay khoi gameplay hop le nao!", "OK")->show();
            return;
        }

        restoreSlotColorsToEditor(editorLayer, dna);

        std::stringstream objStream;
        int edgeColID = !dna.edgeDetails.empty() ? dna.edgeDetails[0].baseCol : dna.coreBlock.detailCol;

        for (size_t i = 0; i < validBlocks.size(); ++i) {
            auto obj = validBlocks[i];
            float x = obj->getPositionX();
            float y = obj->getPositionY();
            float rot = obj->getRotation();
            float scale = obj->getScale();
            int flipX = obj->isFlipX() ? 1 : 0;
            int flipY = obj->isFlipY() ? 1 : 0;
            int id = obj->m_objectID;

            // 1. Khớp 1:1 kích thước Gai Thật -> Gai Giả theo màu của Gen
            if (isRealSpikeID(id)) {
                int fakeSpikeID = getMatchingFakeSpikeID(id);
                objStream << "1," << fakeSpikeID
                          << ",2," << x << ",3," << y
                          << ",4," << flipX << ",5," << flipY
                          << ",6," << rot << ",32," << scale
                          << ",20,5,21," << dna.coreBlock.baseCol
                          << ",22," << edgeColID << ",24,4;";
                continue;
            }

            // 2. Dốc chéo
            if (isSlopeID(id)) {
                objStream << "1,503,2," << x << ",3," << y
                          << ",4," << flipX << ",5," << flipY
                          << ",6," << rot << ",32," << scale
                          << ",20,3,21," << edgeColID << ",24,3;";
                continue;
            }

            int gx = static_cast<int>(std::round(x));
            int gy = static_cast<int>(std::round(y));

            bool hasTop = occupiedCoords.count({gx, gy + 30}) > 0;
            bool hasBot = occupiedCoords.count({gx, gy - 30}) > 0;
            bool hasLeft = occupiedCoords.count({gx - 30, gy}) > 0;
            bool hasRight = occupiedCoords.count({gx + 30, gy}) > 0;
            bool isCore = (hasTop && hasBot && hasLeft && hasRight);
            int hash = getSpatialHash(gx, gy);

            // Layer 2 (20,2): Lõi nền chính lấy đúng ID & màu của map kia
            objStream << "1," << dna.coreBlock.id
                      << ",2," << x << ",3," << y
                      << ",6," << rot << ",32," << scale
                      << ",20,2,21," << dna.coreBlock.baseCol
                      << ",22," << dna.coreBlock.detailCol
                      << ",24,1;";

            // Layer 3 (20,3): Đường viền sáng cạnh hở khít 4 mép ngoài (±14.5f)
            if (!isCore) {
                float edgeOff = 14.5f * scale;
                if (!hasLeft)  objStream << "1,1753,2," << (x - edgeOff) << ",3," << y << ",6,0,32," << scale << ",20,3,21," << edgeColID << ",24,5;";
                if (!hasRight) objStream << "1,1753,2," << (x + edgeOff) << ",3," << y << ",6,0,32," << scale << ",20,3,21," << edgeColID << ",24,5;";
                if (!hasTop)   objStream << "1,1753,2," << x << ",3," << (y + edgeOff) << ",6,90,32," << scale << ",20,3,21," << edgeColID << ",24,5;";
                if (!hasBot)   objStream << "1,1753,2," << x << ",3," << (y - edgeOff) << ",6,90,32," << scale << ",20,3,21," << edgeColID << ",24,5;";
            }

            // Layer 4 (20,4): Rải hoa văn & chi tiết bên trong ruột khối (lấy từ innerPatterns của map kia)
            if (!dna.innerPatterns.empty() && hash >= 40) {
                const DecoPiece& pat = dna.innerPatterns[hash % dna.innerPatterns.size()];
                float safeScale = std::min(pat.scale, 0.72f) * scale;
                objStream << "1," << pat.id
                          << ",2," << x << ",3," << y
                          << ",6," << pat.rot << ",32," << safeScale
                          << ",20,4,21," << pat.baseCol
                          << ",22," << pat.detailCol
                          << ",24,3;";
            }

            // Layer 5 (20,5): Mọc gai ngoài & chi tiết bề mặt lên mặt sàn/trần hở (lấy từ outerSpikes của map kia)
            if (!hasTop && allGameplayCoords.count({gx, gy + 30}) == 0 && hash % 3 == 0) {
                if (!dna.outerSpikes.empty()) {
                    const DecoPiece& sp = dna.outerSpikes[hash % dna.outerSpikes.size()];
                    objStream << "1," << sp.id
                              << ",2," << x << ",3," << (y + 20.f * scale)
                              << ",6,0,32," << (sp.scale * scale)
                              << ",20,5,21," << sp.baseCol
                              << ",22," << sp.detailCol
                              << ",24,4;";
                } else {
                    // Nếu map gốc không có gai ngoài, tự động mọc bộ 3 gai giả viền trắng (1889, 1890, 1891)
                    objStream << "1,1889,2," << (x - 7.5f * scale) << ",3," << (y + 21.f * scale)
                              << ",6,0,32," << (scale * 0.85f) << ",20,5,21," << dna.coreBlock.baseCol << ",22," << edgeColID << ",24,4;"
                              << "1,1890,2," << (x + 2.5f * scale) << ",3," << (y + 19.f * scale)
                              << ",6,0,32," << (scale * 0.75f) << ",20,5,21," << dna.coreBlock.baseCol << ",22," << edgeColID << ",24,4;"
                              << "1,1891,2," << (x + 10.5f * scale) << ",3," << (y + 17.f * scale)
                              << ",6,0,32," << (scale * 0.65f) << ",20,5,21," << dna.coreBlock.baseCol << ",22," << edgeColID << ",24,4;";
                }
            }
        }

        std::string finalStr = objStream.str();
        if (!finalStr.empty()) {
            editorLayer->createObjectsFromString(finalStr, false, false);
        }

        this->onClose(nullptr);
        Notification::create(
            fmt::format("Da dung Gen {} len {} khoi map ban!", m_selectedSlot + 1, validBlocks.size()),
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
