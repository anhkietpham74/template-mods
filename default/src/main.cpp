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
    int flipX;
    int flipY;
    int baseCol;
    int detailCol;
    int zOrder;
};

struct CapturedColor {
    int oldChannel;
    ccColor3B rgb;
    bool blending;
};

// Bộ Gen Phân Biệt Ngữ Nghĩa: Đất (Floor) - Trần (Ceiling) - Tường (Wall) - Lõi (Core) - Chi Tiết Nhỏ Trong Ruột (Micro)
struct SemanticStyleDNA {
    bool hasData = false;
    DecoPiece coreBlock = {211, 0.f, 1.0f, 0, 0, 1, 1, 1};
    std::vector<DecoPiece> floorPieces;    // Mảnh trang trí mặt Đất (trên cùng)
    std::vector<DecoPiece> ceilingPieces;  // Mảnh trang trí mặt Trần (dưới cùng)
    std::vector<DecoPiece> leftWallPieces; // Mảnh trang trí tường Trái
    std::vector<DecoPiece> rightWallPieces;// Mảnh trang trí tường Phải
    std::vector<DecoPiece> microCoreItems; // Toàn bộ chi tiết nhỏ nhỏ bên trong ruột
    std::vector<CapturedColor> colors;
    std::map<int, int> idCounts;
};

static SemanticStyleDNA g_slots[10];

class AutoDecoPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    int m_selectedSlot = 0;
    int m_patternMode = 0; // 0: Thang/Song song, 1: Song lon, 2: Ngang len xuong, 3: Zig-Zag, 4: Song nho

    bool m_allowBlocks = true;
    bool m_allowSlopes = true;
    bool m_allowSpikes = false;
    bool m_createNewColors = true;

    std::vector<CCMenuItemSpriteExtra*> m_slotButtons;
    CCMenuItemSpriteExtra* m_btnPattern = nullptr;
    CCMenuItemSpriteExtra* m_btnBlocks = nullptr;
    CCMenuItemSpriteExtra* m_btnSlopes = nullptr;
    CCMenuItemSpriteExtra* m_btnSpikes = nullptr;
    CCMenuItemSpriteExtra* m_btnColors = nullptr;

    CCDrawNode* m_previewCanvas = nullptr;
    CCLabelBMFont* m_idTableLabel = nullptr;
    CCLabelBMFont* m_musicStatusLabel = nullptr;

    ButtonSprite* makeChoiceSprite(const char* text, bool active, float width = 102.f) {
        return ButtonSprite::create(
            text, width, true, "goldFont.fnt",
            active ? "GJ_button_01.png" : "GJ_button_04.png",
            20.f, 0.45f
        );
    }

    bool levelHasMusic(LevelEditorLayer* editorLayer, int& outSongID) {
        outSongID = 0;
        if (!editorLayer || !editorLayer->m_level) return false;
        auto lvl = editorLayer->m_level;
        if (lvl->m_songID > 0) {
            outSongID = lvl->m_songID;
            return true;
        }
        if (lvl->m_audioTrack >= 0) {
            outSongID = lvl->m_audioTrack + 1;
            return true;
        }
        return false;
    }

    bool init(EditorUI* editorUI) {
        if (!Popup::init(475.f, 325.f)) return false;

        m_editorUI = editorUI;
        this->setTitle("AUTO DECO v14.0 - DAT / TRAN / RUOT SMART");

        auto winSize = m_mainLayer->getContentSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        auto leftPanel = CCScale9Sprite::create("square02b_001.png");
        leftPanel->setColor({0, 0, 0});
        leftPanel->setOpacity(85);
        leftPanel->setContentSize({224.f, 222.f});
        leftPanel->setPosition({122.f, 168.f});
        m_mainLayer->addChild(leftPanel);

        auto lblLeft = CCLabelBMFont::create("10 BO GEN PHONG CACH MAP KHAC", "bigFont.fnt");
        lblLeft->setScale(0.26f);
        lblLeft->setColor({255, 220, 100});
        lblLeft->setPosition({122.f, 269.f});
        m_mainLayer->addChild(lblLeft);

        m_slotButtons.clear();
        for (int i = 0; i < 10; ++i) {
            int col = i % 2;
            int row = i / 2;
            float bx = 68.f + col * 108.f;
            float by = 246.f - row * 26.f;

            auto btn = CCMenuItemSpriteExtra::create(
                makeChoiceSprite("Trong", i == m_selectedSlot, 102.f),
                this, menu_selector(AutoDecoPopup::onSelectSlot)
            );
            btn->setTag(i);
            btn->setPosition({bx, by});
            menu->addChild(btn);
            m_slotButtons.push_back(btn);
        }

        auto saveSpr = ButtonSprite::create("HOC DAT-TRAN-RUOT", 136.f, true, "goldFont.fnt", "GJ_button_02.png", 21.f, 0.42f);
        auto saveBtn = CCMenuItemSpriteExtra::create(
            saveSpr, this, menu_selector(AutoDecoPopup::onLearnSemanticStyle)
        );
        saveBtn->setPosition({95.f, 82.f});
        menu->addChild(saveBtn);

        auto clearSpr = ButtonSprite::create("XOA O", 62.f, true, "goldFont.fnt", "GJ_button_06.png", 21.f, 0.45f);
        auto clearBtn = CCMenuItemSpriteExtra::create(
            clearSpr, this, menu_selector(AutoDecoPopup::onClearSlot)
        );
        clearBtn->setPosition({196.f, 82.f});
        menu->addChild(clearBtn);

        auto previewBox = CCScale9Sprite::create("square02b_001.png");
        previewBox->setColor({10, 12, 18});
        previewBox->setOpacity(235);
        previewBox->setContentSize({218.f, 102.f});
        previewBox->setPosition({352.f, 226.f});
        m_mainLayer->addChild(previewBox);

        auto lblPreview = CCLabelBMFont::create("XEM TRUOC DAT / TRAN / RUOT", "bigFont.fnt");
        lblPreview->setScale(0.24f);
        lblPreview->setColor({120, 255, 160});
        lblPreview->setPosition({352.f, 269.f});
        m_mainLayer->addChild(lblPreview);

        m_previewCanvas = CCDrawNode::create();
        m_previewCanvas->setPosition({352.f, 226.f});
        m_mainLayer->addChild(m_previewCanvas, 5);

        auto tableBox = CCScale9Sprite::create("square02b_001.png");
        tableBox->setColor({18, 22, 30});
        tableBox->setOpacity(220);
        tableBox->setContentSize({218.f, 44.f});
        tableBox->setPosition({352.f, 148.f});
        m_mainLayer->addChild(tableBox);

        m_idTableLabel = CCLabelBMFont::create("Bang VAT LIEU: Chua hoc mau nao", "chatFont.fnt");
        m_idTableLabel->setScale(0.48f);
        m_idTableLabel->setColor({255, 235, 150});
        m_idTableLabel->setPosition({352.f, 148.f});
        m_mainLayer->addChild(m_idTableLabel, 6);

        m_btnPattern = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("1. Thang / Song song", true, 214.f),
            this, menu_selector(AutoDecoPopup::onCyclePattern)
        );
        m_btnPattern->setPosition({352.f, 112.f});
        menu->addChild(m_btnPattern);

        m_btnBlocks = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Khoi: BAT", true, 52.f), this, menu_selector(AutoDecoPopup::onToggleBlocks)
        );
        m_btnBlocks->setPosition({270.f, 84.f});
        menu->addChild(m_btnBlocks);

        m_btnSlopes = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Doc: BAT", true, 52.f), this, menu_selector(AutoDecoPopup::onToggleSlopes)
        );
        m_btnSlopes->setPosition({325.f, 84.f});
        menu->addChild(m_btnSlopes);

        m_btnSpikes = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Gai: TAT", false, 52.f), this, menu_selector(AutoDecoPopup::onToggleSpikes)
        );
        m_btnSpikes->setPosition({380.f, 84.f});
        menu->addChild(m_btnSpikes);

        m_btnColors = CCMenuItemSpriteExtra::create(
            makeChoiceSprite("Mau Moi: BAT", true, 52.f), this, menu_selector(AutoDecoPopup::onToggleColors)
        );
        m_btnColors->setPosition({435.f, 84.f});
        menu->addChild(m_btnColors);

        m_musicStatusLabel = CCLabelBMFont::create("", "chatFont.fnt");
        m_musicStatusLabel->setScale(0.50f);
        m_musicStatusLabel->setColor({140, 240, 255});
        m_musicStatusLabel->setPosition({352.f, 60.f});
        m_mainLayer->addChild(m_musicStatusLabel);

        auto decoSpr = ButtonSprite::create("DUNG DECO LEN MAP", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        auto decoBtn = CCMenuItemSpriteExtra::create(
            decoSpr, this, menu_selector(AutoDecoPopup::onDecorate)
        );
        decoBtn->setPosition({winSize.width * 0.5f, 30.f});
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

    bool isSlopeID(int id) {
        return (id >= 289 && id <= 336) || (id >= 665 && id <= 674) || (id >= 1338 && id <= 1345);
    }

    bool isSolidGameplayBlock(int id) {
        return (id >= 1 && id <= 7) || id == 83;
    }

    bool isCrossGlitchID(int id) {
        return (id == 1753 || id == 506 || id == 508);
    }

    bool isTargetSurfaceValid(GameObject* obj) {
        if (!obj) return false;
        if (typeinfo_cast<EffectGameObject*>(obj) != nullptr) return false;
        int id = obj->m_objectID;
        if (isRealSpikeID(id)) return m_allowSpikes;
        if (isSlopeID(id)) return m_allowSlopes;
        if (isCrossGlitchID(id)) return false;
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

    void drawSlopeQuad(CCDrawNode* node, float cx, float cy, float halfW, float halfH, float rotDeg, bool flipX, bool flipY, ccColor4F fill, float borderW, ccColor4F border) {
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

    ccColor4F lookupSlotColor(const SemanticStyleDNA& dna, int channelID, float alpha, ccColor4F fallback) {
        for (const auto& c : dna.colors) {
            if (c.oldChannel == channelID) {
                return {c.rgb.r / 255.f, c.rgb.g / 255.f, c.rgb.b / 255.f, alpha};
            }
        }
        return fallback;
    }

    bool isPatternCellActive(int colIdx, int rowIdx) {
        int c = ((colIdx % 6) + 6) % 6;
        int r = ((rowIdx % 4) + 4) % 4;

        if (m_patternMode == 0) {
            return (std::abs(rowIdx) % 2 == 0);
        } else if (m_patternMode == 1) {
            int waveY = (c <= 3) ? c : (6 - c);
            return (r == (waveY % 4));
        } else if (m_patternMode == 2) {
            int c4 = ((colIdx % 4) + 4) % 4;
            if (c4 == 0) return (r == 0 || r == 1 || r == 2);
            if (c4 == 1) return (r == 2);
            if (c4 == 2) return (r == 0 || r == 1 || r == 2);
            return (r == 0);
        } else if (m_patternMode == 3) {
            return ((std::abs(colIdx) + std::abs(rowIdx)) % 2 == 0);
        } else {
            int smallWave = std::abs(colIdx) % 2;
            return ((std::abs(rowIdx) % 2) == smallWave);
        }
    }

    void updateLivePreviewAndTable() {
        if (!m_previewCanvas) return;
        m_previewCanvas->clear();

        const SemanticStyleDNA& dna = g_slots[m_selectedSlot];
        if (!dna.hasData) {
            if (m_idTableLabel) {
                m_idTableLabel->setString(
                    fmt::format("Gen {} dang trong!\nSang map khac boi den ca khoi + deco roi bam HOC DAT-TRAN-RUOT.", m_selectedSlot + 1).c_str()
                );
            }
            return;
        }

        std::stringstream tableStream;
        tableStream << "Dat: " << dna.floorPieces.size()
                    << " | Tran: " << dna.ceilingPieces.size()
                    << " | Ruot nho: " << dna.microCoreItems.size()
                    << " | Loi: ID " << dna.coreBlock.id << "\nID vat lieu: ";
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
            float x = obj->getPositionX();
            float y = obj->getPositionY();
            float halfObj = 15.0f * obj->getScale();
            int gx = static_cast<int>(std::round(x / 30.f)) * 30;
            int gy = static_cast<int>(std::round(y / 30.f)) * 30;

            if (occupied.insert({gx, gy}).second) {
                validBlocks.push_back(obj);
                if (x - halfObj < minX) minX = x - halfObj;
                if (x + halfObj > maxX) maxX = x + halfObj;
                if (y - halfObj < minY) minY = y - halfObj;
                if (y + halfObj > maxY) maxY = y + halfObj;
            }
        }

        if (validBlocks.empty()) return;

        float spanX = std::max(30.f, maxX - minX);
        float spanY = std::max(30.f, maxY - minY);
        float fitScale = std::min(176.f / spanX, 76.f / spanY);
        fitScale = std::min(fitScale, 0.80f);

        float centerX = (minX + maxX) * 0.5f;
        float centerY = (minY + maxY) * 0.5f;

        ccColor4F cBase  = lookupSlotColor(dna, dna.coreBlock.baseCol, 0.92f, {0.15f, 0.15f, 0.2f, 0.92f});
        ccColor4F cFloor = !dna.floorPieces.empty() ? lookupSlotColor(dna, dna.floorPieces[0].baseCol, 0.95f, {0.3f, 0.9f, 0.5f, 0.95f}) : cBase;
        ccColor4F cCeil  = !dna.ceilingPieces.empty() ? lookupSlotColor(dna, dna.ceilingPieces[0].baseCol, 0.95f, {0.9f, 0.4f, 0.4f, 0.95f}) : cBase;
        ccColor4F cMicro = !dna.microCoreItems.empty() ? lookupSlotColor(dna, dna.microCoreItems[0].baseCol, 0.95f, {1.0f, 0.85f, 0.3f, 0.95f}) : cFloor;

        for (auto obj : validBlocks) {
            float x = obj->getPositionX();
            float y = obj->getPositionY();
            int gx = static_cast<int>(std::round(x / 30.f)) * 30;
            int gy = static_cast<int>(std::round(y / 30.f)) * 30;
            int colIdx = gx / 30;
            int rowIdx = gy / 30;

            float px = (x - centerX) * fitScale;
            float py = (y - centerY) * fitScale;
            float half = 15.0f * obj->getScale() * fitScale;

            if (isSlopeID(obj->m_objectID)) {
                drawSlopeQuad(m_previewCanvas, px, py, half, half, obj->getRotation(), obj->isFlipX(), obj->isFlipY(), cBase, 1.0f, {1,1,1,0.9f});
                continue;
            }

            bool hasTop = occupied.count({gx, gy + 30}) > 0;
            bool hasBot = occupied.count({gx, gy - 30}) > 0;
            bool hasLeft = occupied.count({gx - 30, gy}) > 0;
            bool hasRight = occupied.count({gx + 30, gy}) > 0;
            bool isCore = (hasTop && hasBot && hasLeft && hasRight);

            drawRotatedQuad(m_previewCanvas, px, py, half, half, 0.f, cBase, 0.f, {0,0,0,0});

            // Hiển thị rõ mặt Đất (Floor), mặt Trần (Ceiling) & Chi tiết nhỏ trong Ruột (Micro)
            if (!hasTop) {
                drawRotatedQuad(m_previewCanvas, px, py + half * 0.72f, half, half * 0.28f, 0.f, cFloor, 0.f, {0,0,0,0});
            }
            if (!hasBot) {
                drawRotatedQuad(m_previewCanvas, px, py - half * 0.72f, half, half * 0.28f, 0.f, cCeil, 0.f, {0,0,0,0});
            }
            if (isCore) {
                if (isPatternCellActive(colIdx, rowIdx)) {
                    drawRotatedQuad(m_previewCanvas, px, py, half * 0.85f, half * 0.85f, 0.f, cMicro, 0.f, {0,0,0,0});
                } else if (!dna.microCoreItems.empty()) {
                    drawRotatedQuad(m_previewCanvas, px, py, half * 0.35f, half * 0.35f, 45.f, cMicro, 0.f, {0,0,0,0});
                }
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

        const char* patNames[5] = {
            "1. Thang / Song song",
            "2. Song lon",
            "3. Ngang len xuong",
            "4. Zig-Zag",
            "5. Song nho"
        };
        m_btnPattern->setNormalImage(makeChoiceSprite(patNames[m_patternMode], true, 214.f));

        m_btnBlocks->setNormalImage(makeChoiceSprite(m_allowBlocks ? "Khoi: BAT" : "Khoi: TAT", m_allowBlocks, 52.f));
        m_btnSlopes->setNormalImage(makeChoiceSprite(m_allowSlopes ? "Doc: BAT" : "Doc: TAT", m_allowSlopes, 52.f));
        m_btnSpikes->setNormalImage(makeChoiceSprite(m_allowSpikes ? "Gai: BAT" : "Gai: TAT", m_allowSpikes, 52.f));
        m_btnColors->setNormalImage(makeChoiceSprite(m_createNewColors ? "Mau Moi: BAT" : "Mau Moi: TAT", m_createNewColors, 52.f));

        int songID = 0;
        bool hasSong = levelHasMusic(LevelEditorLayer::get(), songID);
        if (m_musicStatusLabel) {
            if (hasSong) {
                m_musicStatusLabel->setString(
                    fmt::format("Nhac: CO (ID {}) -> Kenh Mau Moi 50+ & Trigger BPM!", songID).c_str()
                );
            } else {
                m_musicStatusLabel->setString("Nhac: KHONG CO -> Kenh Mau Moi 50+ & Cuc Doi Mau!");
            }
        }

        updateLivePreviewAndTable();
    }

    void onSelectSlot(CCObject* sender) { m_selectedSlot = sender->getTag(); refreshUI(); }
    void onCyclePattern(CCObject*) { m_patternMode = (m_patternMode + 1) % 5; refreshUI(); }
    void onToggleBlocks(CCObject*) { m_allowBlocks = !m_allowBlocks; refreshUI(); }
    void onToggleSlopes(CCObject*) { m_allowSlopes = !m_allowSlopes; refreshUI(); }
    void onToggleSpikes(CCObject*) { m_allowSpikes = !m_allowSpikes; refreshUI(); }
    void onToggleColors(CCObject*) { m_createNewColors = !m_createNewColors; refreshUI(); }

    void onClearSlot(CCObject*) {
        g_slots[m_selectedSlot] = SemanticStyleDNA();
        refreshUI();
        Notification::create(fmt::format("Da xoa Gen {}!", m_selectedSlot + 1), NotificationIcon::Info)->show();
    }

    int cleanCrossGlitches(LevelEditorLayer* editorLayer, CCArray* selected) {
        if (!editorLayer || !selected) return 0;
        std::vector<GameObject*> toRemove;

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (obj && isCrossGlitchID(obj->m_objectID)) {
                toRemove.push_back(obj);
            }
        }

        for (auto obj : toRemove) {
            editorLayer->removeObject(obj, false);
        }
        return static_cast<int>(toRemove.size());
    }
    // Quét 1 mẩu nhỏ hoặc cả cụm lớn từ Extreme Demon -> Bắt trọn từng kênh màu riêng của MỌI khối + Đất/Trần/Tường/Ruột
    void onLearnSemanticStyle(CCObject*) {
        if (!m_editorUI) return;
        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("Hoc Dat-Tran-Ruot", "Hay boi den cum khoi & deco o map khac truoc!", "OK")->show();
            return;
        }

        std::set<std::pair<int, int>> sampleSolidGrid;
        std::vector<GameObject*> decoObjects;
        std::set<int> usedChannels;

        auto collectObjectColors = [&](GameObject* obj) {
            if (!obj) return;
            if (obj->m_baseColor && obj->m_baseColor->m_colorID > 0) {
                usedChannels.insert(obj->m_baseColor->m_colorID);
            }
            if (obj->m_detailColor && obj->m_detailColor->m_colorID > 0) {
                usedChannels.insert(obj->m_detailColor->m_colorID);
            }
        };

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (!obj || typeinfo_cast<EffectGameObject*>(obj) != nullptr) continue;

            // Quét kênh màu của TẤT CẢ mọi khối (kể cả khối gameplay lẫn khối trang trí)
            collectObjectColors(obj);

            int id = obj->m_objectID;
            int gx = static_cast<int>(std::round(obj->getPositionX() / 30.f)) * 30;
            int gy = static_cast<int>(std::round(obj->getPositionY() / 30.f)) * 30;

            if (isSolidGameplayBlock(id) || isSlopeID(id)) {
                sampleSolidGrid.insert({gx, gy});
            } else if (!isRealSpikeID(id) && !isCrossGlitchID(id)) {
                decoObjects.push_back(obj);
            }
        }

        if (decoObjects.empty() && sampleSolidGrid.empty()) {
            FLAlertLayer::create("Hoc Dat-Tran-Ruot", "Khong tim thay khoi nao trong vung chon!", "OK")->show();
            return;
        }

        SemanticStyleDNA dna;
        dna.hasData = true;
        std::map<int, int> coreBlockFreq;
        std::map<int, DecoPiece> sampleByID;

        for (auto obj : decoObjects) {
            int id = obj->m_objectID;
            float x = obj->getPositionX();
            float y = obj->getPositionY();
            float sc = obj->getScale();
            float rot = obj->getRotation();
            int bCol = obj->m_baseColor ? obj->m_baseColor->m_colorID : 1;
            int dCol = obj->m_detailColor ? obj->m_detailColor->m_colorID : 1;

            dna.idCounts[id]++;
            DecoPiece piece = {id, rot, sc, bCol, dCol, obj->isFlipX() ? 1 : 0, obj->isFlipY() ? 1 : 0, obj->m_zOrder};
            sampleByID[id] = piece;

            int gx = static_cast<int>(std::round(x / 30.f)) * 30;
            int gy = static_cast<int>(std::round(y / 30.f)) * 30;

            bool hasTop = sampleSolidGrid.count({gx, gy + 30}) > 0;
            bool hasBot = sampleSolidGrid.count({gx, gy - 30}) > 0;
            bool hasLeft = sampleSolidGrid.count({gx - 30, gy}) > 0;
            bool hasRight = sampleSolidGrid.count({gx + 30, gy}) > 0;

            if (sampleSolidGrid.count({gx, gy - 30}) > 0 && sampleSolidGrid.count({gx, gy}) == 0) {
                dna.floorPieces.push_back(piece);
            } else if (sampleSolidGrid.count({gx, gy + 30}) > 0 && sampleSolidGrid.count({gx, gy}) == 0) {
                dna.ceilingPieces.push_back(piece);
            } else if (!hasTop && (hasBot || sampleSolidGrid.count({gx, gy}) > 0) && sc < 0.95f) {
                dna.floorPieces.push_back(piece);
            } else if (!hasBot && (hasTop || sampleSolidGrid.count({gx, gy}) > 0) && sc < 0.95f) {
                dna.ceilingPieces.push_back(piece);
            } else if (!hasLeft && hasRight && sc < 0.95f) {
                dna.leftWallPieces.push_back(piece);
            } else if (!hasRight && hasLeft && sc < 0.95f) {
                dna.rightWallPieces.push_back(piece);
            } else if (sc >= 0.90f && std::fmod(std::abs(rot), 90.0f) < 1.0f && (id == 211 || id == 467 || id == 731)) {
                coreBlockFreq[id]++;
            } else {
                dna.microCoreItems.push_back(piece);
            }
        }

        int bestCoreID = 211;
        int maxFreq = 0;
        for (const auto& kv : coreBlockFreq) {
            if (kv.second > maxFreq) {
                maxFreq = kv.second;
                bestCoreID = kv.first;
            }
        }
        if (sampleByID.count(bestCoreID)) {
            dna.coreBlock = sampleByID[bestCoreID];
            dna.coreBlock.scale = 1.0f;
            dna.coreBlock.rot = 0.0f;
        }

        // Lưu trọn bộ tất cả kênh màu riêng biệt (Base + Detail + Blending) của mọi khối từ map gốc
        if (auto editorLayer = LevelEditorLayer::get()) {
            if (editorLayer->m_levelSettings && editorLayer->m_levelSettings->m_effectManager) {
                auto effMgr = editorLayer->m_levelSettings->m_effectManager;
                for (int ch : usedChannels) {
                    if (ch <= 0 || ch >= 1000) continue;
                    if (auto act = effMgr->getColorAction(ch)) {
                        dna.colors.push_back({ch, act->m_fromColor, act->m_blending});
                    }
                }
            }
        }

        g_slots[m_selectedSlot] = dna;
        refreshUI();
        Notification::create(
            fmt::format("Da hoc Gen {}: {} kenh mau | Dat({}) Tran({}) Ruot({})!", m_selectedSlot + 1, dna.colors.size(), dna.floorPieces.size(), dna.ceilingPieces.size(), dna.microCoreItems.size()),
            NotificationIcon::Success
        )->show();
}

    std::map<int, int> allocateSafeNewColors(LevelEditorLayer* editorLayer, const SemanticStyleDNA& dna) {
        std::map<int, int> channelMap;
        if (!editorLayer || !editorLayer->m_levelSettings || !editorLayer->m_levelSettings->m_effectManager) return channelMap;
        auto effMgr = editorLayer->m_levelSettings->m_effectManager;

        if (!m_createNewColors) {
            for (const auto& c : dna.colors) channelMap[c.oldChannel] = c.oldChannel;
            return channelMap;
        }

        int nextFreeChannel = 50;
        for (const auto& c : dna.colors) {
            if (c.oldChannel <= 0 || c.oldChannel >= 1000) continue;

            while (nextFreeChannel < 950 && effMgr->getColorAction(nextFreeChannel) != nullptr) {
                nextFreeChannel++;
            }

            auto newAct = ColorAction::create();
            newAct->m_fromColor = c.rgb;
            newAct->m_toColor = c.rgb;
            newAct->m_colorID = nextFreeChannel;
            newAct->m_blending = c.blending;
            effMgr->setColorAction(newAct, nextFreeChannel);

            channelMap[c.oldChannel] = nextFreeChannel;
            nextFreeChannel++;
        }
        return channelMap;
    }

    int mapSafeColor(const std::map<int, int>& channelMap, int oldChannel, int fallback) {
        auto it = channelMap.find(oldChannel);
        return (it != channelMap.end()) ? it->second : fallback;
    }

    void generateColorAndMusicTriggers(std::stringstream& objStream, float minX, float maxX, float topY, const SemanticStyleDNA& dna, const std::map<int, int>& channelMap, bool hasSong) {
        float baseY = topY + 85.0f;

        int colorIdx = 0;
        for (const auto& c : dna.colors) {
            int newCh = mapSafeColor(channelMap, c.oldChannel, 0);
            if (newCh <= 0) continue;

            objStream << "1,899,2," << minX << ",3," << (baseY + colorIdx * 30.0f)
                      << ",20,6,23," << newCh
                      << ",7," << c.rgb.r << ",8," << c.rgb.g << ",9," << c.rgb.b
                      << ",10,0.0,36," << (c.blending ? 1 : 0) << ";";
            colorIdx++;
            if (colorIdx >= 5) break;
        }

        if (hasSong && !dna.colors.empty()) {
            int mainCh = mapSafeColor(channelMap, dna.colors[0].oldChannel, 50);
            const CapturedColor& altCol = (dna.colors.size() > 1) ? dna.colors[1] : dna.colors[0];
            int altCh = mapSafeColor(channelMap, altCol.oldChannel, mainCh);
            float bpmStep = 120.0f;
            int beat = 0;

            for (float tx = minX + bpmStep; tx <= maxX; tx += bpmStep) {
                float ty = baseY;
                objStream << "1,1006,2," << tx << ",3," << ty
                          << ",20,6,51," << altCh
                          << ",7," << altCol.rgb.r << ",8," << altCol.rgb.g << ",9," << altCol.rgb.b
                          << ",10,0.20,45,0.04;";

                if (beat % 4 == 0) {
                    objStream << "1,899,2," << tx << ",3," << (ty + 30.0f)
                              << ",20,6,23," << mainCh
                              << ",7," << altCol.rgb.r << ",8," << altCol.rgb.g << ",9," << altCol.rgb.b
                              << ",10,0.35,36,1;";
                }
                beat++;
            }
        }
    }

    void onDecorate(CCObject*) {
        if (!m_editorUI) return;
        const SemanticStyleDNA& dna = g_slots[m_selectedSlot];

        if (!dna.hasData) {
            FLAlertLayer::create("AutoDeco v14.0", "O Gen nay dang trong! Hay sang map khac bam HOC DAT-TRAN-RUOT truoc.", "OK")->show();
            return;
        }

        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("AutoDeco v14.0", "Hay boi den gameplay map cua ban truoc!", "OK")->show();
            return;
        }

        auto editorLayer = LevelEditorLayer::get();
        if (!editorLayer) return;

        cleanCrossGlitches(editorLayer, selected);

        std::vector<GameObject*> validBlocks;
        std::set<std::pair<int, int>> occupiedCoords;
        std::set<std::pair<int, int>> allGameplayCoords;

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (!obj || typeinfo_cast<EffectGameObject*>(obj) != nullptr) continue;

            int gx = static_cast<int>(std::round(obj->getPositionX() / 30.f)) * 30;
            int gy = static_cast<int>(std::round(obj->getPositionY() / 30.f)) * 30;
            allGameplayCoords.insert({gx, gy});

            if (isTargetSurfaceValid(obj) && occupiedCoords.insert({gx, gy}).second) {
                validBlocks.push_back(obj);
            }
        }

        if (validBlocks.empty()) {
            FLAlertLayer::create("AutoDeco v14.0", "Khong tim thay khoi gameplay hop le nao!", "OK")->show();
            return;
        }

        std::map<int, int> channelMap = allocateSafeNewColors(editorLayer, dna);
        int safeCoreBase = mapSafeColor(channelMap, dna.coreBlock.baseCol, 50);
        int safeCoreDet  = mapSafeColor(channelMap, dna.coreBlock.detailCol, 51);

        DecoPiece uniformPattern = !dna.microCoreItems.empty() ? dna.microCoreItems[0] : DecoPiece{211, 0.f, 1.0f, 0, 0, dna.coreBlock.detailCol, safeCoreDet, 3};
        int safePatBase = mapSafeColor(channelMap, uniformPattern.baseCol, safeCoreDet);
        int safePatDet  = mapSafeColor(channelMap, uniformPattern.detailCol, safeCoreBase);

        std::stringstream objStream;
        float minX = 999999.f, maxX = -999999.f, topY = -999999.f;
        for (size_t i = 0; i < validBlocks.size(); ++i) {
            auto obj = validBlocks[i];
            float x = obj->getPositionX();
            float y = obj->getPositionY();
            float rot = obj->getRotation();
            float scale = obj->getScale();
            int flipX = obj->isFlipX() ? 1 : 0;
            int flipY = obj->isFlipY() ? 1 : 0;
            int id = obj->m_objectID;

            if (x < minX) minX = x;
            if (x > maxX) maxX = x;
            if (y > topY) topY = y;

            // 1. Gai thật -> Gai giả khớp 1:1 hướng & kích cỡ To/Vừa/Nhỏ
            if (isRealSpikeID(id)) {
                int fakeSpikeID = getMatchingFakeSpikeID(id);
                objStream << "1," << fakeSpikeID
                          << ",2," << x << ",3," << y
                          << ",4," << flipX << ",5," << flipY
                          << ",6," << rot << ",32," << scale
                          << ",20,5,21," << safeCoreBase
                          << ",22," << safeCoreDet << ",24,4;";
                continue;
            }

            // 2. Dốc chéo -> Dốc gương 1.9 khớp 1:1 hướng
            if (isSlopeID(id)) {
                int mirrorSlope = (id == 291 || id == 299 || id == 307 || id == 315 || id == 323 || id == 331 || (id >= 667 && id <= 674)) ? 331 : 330;
                objStream << "1," << mirrorSlope
                          << ",2," << x << ",3," << y
                          << ",4," << flipX << ",5," << flipY
                          << ",6," << rot << ",32," << scale
                          << ",20,3,21," << safeCoreBase
                          << ",22," << safeCoreDet << ",24,3;";
                continue;
            }

            int gx = static_cast<int>(std::round(x / 30.f)) * 30;
            int gy = static_cast<int>(std::round(y / 30.f)) * 30;
            int colIdx = gx / 30;
            int rowIdx = gy / 30;
            int hash = getSpatialHash(gx, gy);

            bool hasTop = occupiedCoords.count({gx, gy + 30}) > 0;
            bool hasBot = occupiedCoords.count({gx, gy - 30}) > 0;
            bool hasLeft = occupiedCoords.count({gx - 30, gy}) > 0;
            bool hasRight = occupiedCoords.count({gx + 30, gy}) > 0;
            bool isCore = (hasTop && hasBot && hasLeft && hasRight);

            // Layer 2 (20,2): Lõi nền chính lấy từ map kia
            objStream << "1," << dna.coreBlock.id
                      << ",2," << x << ",3," << y
                      << ",6," << rot << ",32," << scale
                      << ",20,2,21," << safeCoreBase
                      << ",22," << safeCoreDet
                      << ",24,1;";

            // Layer 3 (20,3): Viền cạnh hở bằng ID 211 nén mỏng (0% lỗi dấu cộng)
            if (!isCore) {
                float edgeOff = 14.2f * scale;
                float thick = 0.08f * scale;
                if (!hasTop)   objStream << "1,211,2," << x << ",3," << (y + edgeOff) << ",6,0,128," << scale << ",129," << thick << ",20,3,21," << safeCoreDet << ",24,5;";
                if (!hasBot)   objStream << "1,211,2," << x << ",3," << (y - edgeOff) << ",6,0,128," << scale << ",129," << thick << ",20,3,21," << safeCoreDet << ",24,5;";
                if (!hasLeft)  objStream << "1,211,2," << (x - edgeOff) << ",3," << y << ",6,0,128," << thick << ",129," << scale << ",20,3,21," << safeCoreDet << ",24,5;";
                if (!hasRight) objStream << "1,211,2," << (x + edgeOff) << ",3," << y << ",6,0,128," << thick << ",129," << scale << ",20,3,21," << safeCoreDet << ",24,5;";
            }

            // Layer 4 (20,4): Tận dụng toàn bộ các mảnh nhỏ nhỏ trong ruột từ map kia (kết hợp hoa văn liên tục)
            if (isCore) {
                if (isPatternCellActive(colIdx, rowIdx)) {
                    objStream << "1," << uniformPattern.id
                              << ",2," << x << ",3," << y
                              << ",6," << uniformPattern.rot << ",32," << scale
                              << ",20,4,21," << safePatBase
                              << ",22," << safePatDet
                              << ",24,3;";
                } else if (!dna.microCoreItems.empty() && hash % 2 == 0) {
                    const DecoPiece& micro = dna.microCoreItems[hash % dna.microCoreItems.size()];
                    int mBase = mapSafeColor(channelMap, micro.baseCol, safeCoreDet);
                    int mDet  = mapSafeColor(channelMap, micro.detailCol, safeCoreBase);
                    objStream << "1," << micro.id
                              << ",2," << x << ",3," << y
                              << ",4," << micro.flipX << ",5," << micro.flipY
                              << ",6," << micro.rot << ",32," << (micro.scale * scale)
                              << ",20,4,21," << mBase
                              << ",22," << mDet
                              << ",24,3;";
                }
            }

            // Layer 5 (20,5): Tận dụng chính các khối mặt Đất / Trần / Tường từ map kia đặt đúng ngữ cảnh
            if (!hasTop && allGameplayCoords.count({gx, gy + 30}) == 0 && !dna.floorPieces.empty()) {
                const DecoPiece& fp = dna.floorPieces[hash % dna.floorPieces.size()];
                int fBase = mapSafeColor(channelMap, fp.baseCol, safeCoreBase);
                int fDet  = mapSafeColor(channelMap, fp.detailCol, safeCoreDet);
                objStream << "1," << fp.id
                          << ",2," << x << ",3," << (y + 22.f * scale)
                          << ",4," << fp.flipX << ",5," << fp.flipY
                          << ",6," << fp.rot << ",32," << (fp.scale * scale)
                          << ",20,5,21," << fBase
                          << ",22," << fDet
                          << ",24,4;";
            }

            if (!hasBot && allGameplayCoords.count({gx, gy - 30}) == 0 && !dna.ceilingPieces.empty()) {
                const DecoPiece& cp = dna.ceilingPieces[hash % dna.ceilingPieces.size()];
                int cBase = mapSafeColor(channelMap, cp.baseCol, safeCoreBase);
                int cDet  = mapSafeColor(channelMap, cp.detailCol, safeCoreDet);
                objStream << "1," << cp.id
                          << ",2," << x << ",3," << (y - 22.f * scale)
                          << ",4," << cp.flipX << ",5," << cp.flipY
                          << ",6," << cp.rot << ",32," << (cp.scale * scale)
                          << ",20,5,21," << cBase
                          << ",22," << cDet
                          << ",24,4;";
            }

            if (!hasLeft && allGameplayCoords.count({gx - 30, gy}) == 0 && !dna.leftWallPieces.empty() && hash % 2 == 0) {
                const DecoPiece& lw = dna.leftWallPieces[hash % dna.leftWallPieces.size()];
                int lBase = mapSafeColor(channelMap, lw.baseCol, safeCoreBase);
                int lDet  = mapSafeColor(channelMap, lw.detailCol, safeCoreDet);
                objStream << "1," << lw.id
                          << ",2," << (x - 20.f * scale) << ",3," << y
                          << ",4," << lw.flipX << ",5," << lw.flipY
                          << ",6," << lw.rot << ",32," << (lw.scale * scale)
                          << ",20,5,21," << lBase
                          << ",22," << lDet
                          << ",24,4;";
            }

            if (!hasRight && allGameplayCoords.count({gx + 30, gy}) == 0 && !dna.rightWallPieces.empty() && hash % 2 == 0) {
                const DecoPiece& rw = dna.rightWallPieces[hash % dna.rightWallPieces.size()];
                int rBase = mapSafeColor(channelMap, rw.baseCol, safeCoreBase);
                int rDet  = mapSafeColor(channelMap, rw.detailCol, safeCoreDet);
                objStream << "1," << rw.id
                          << ",2," << (x + 20.f * scale) << ",3," << y
                          << ",4," << rw.flipX << ",5," << rw.flipY
                          << ",6," << rw.rot << ",32," << (rw.scale * scale)
                          << ",20,5,21," << rBase
                          << ",22," << rDet
                          << ",24,4;";
            }
        }

        // Layer 6 (20,6): Tự động kiểm tra nhạc để đặt Cục Màu mới + Trigger BPM
        int songID = 0;
        bool hasSong = levelHasMusic(editorLayer, songID);
        generateColorAndMusicTriggers(objStream, minX, maxX, topY, dna, channelMap, hasSong);

        std::string finalStr = objStream.str();
        if (!finalStr.empty()) {
            editorLayer->createObjectsFromString(finalStr, false, false);
        }

        this->onClose(nullptr);
        Notification::create(
            fmt::format("Hoan tat Gen {} (Tan dung 100% khoi map goc)!", m_selectedSlot + 1),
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
