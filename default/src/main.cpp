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
    int oldChannel;
    ccColor3B rgb;
    bool blending;
};

struct StyleDNA {
    bool hasData = false;
    DecoPiece coreBlock = {211, 0.f, 1.0f, 1, 1, 1};
    std::vector<DecoPiece> innerPatterns;
    std::vector<DecoPiece> edgeDetails;
    std::vector<DecoPiece> outerSpikes;
    std::vector<CapturedColor> colors;
    std::map<int, int> idCounts;
};

static StyleDNA g_slots[10];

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
        this->setTitle("AUTO DECO v13.0 - 5 PATTERNS & SAFE COLORS");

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

        auto saveSpr = ButtonSprite::create("HOC PHONG CACH", 132.f, true, "goldFont.fnt", "GJ_button_02.png", 21.f, 0.44f);
        auto saveBtn = CCMenuItemSpriteExtra::create(
            saveSpr, this, menu_selector(AutoDecoPopup::onLearnStyleFromSelection)
        );
        saveBtn->setPosition({95.f, 82.f});
        menu->addChild(saveBtn);

        auto clearSpr = ButtonSprite::create("XOA O", 65.f, true, "goldFont.fnt", "GJ_button_06.png", 21.f, 0.45f);
        auto clearBtn = CCMenuItemSpriteExtra::create(
            clearSpr, this, menu_selector(AutoDecoPopup::onClearSlot)
        );
        clearBtn->setPosition({195.f, 82.f});
        menu->addChild(clearBtn);

        auto previewBox = CCScale9Sprite::create("square02b_001.png");
        previewBox->setColor({10, 12, 18});
        previewBox->setOpacity(235);
        previewBox->setContentSize({218.f, 102.f});
        previewBox->setPosition({352.f, 226.f});
        m_mainLayer->addChild(previewBox);

        auto lblPreview = CCLabelBMFont::create("XEM TRUOC 5 HOA VAN (1.0x FULL SIZE)", "bigFont.fnt");
        lblPreview->setScale(0.23f);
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
        m_idTableLabel->setScale(0.50f);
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

    bool isCrossGlitchID(int id) {
        return (id == 1753 || id == 506 || id == 508);
    }

    bool isPureDecoObject(GameObject* obj) {
        if (!obj) return false;
        if (typeinfo_cast<EffectGameObject*>(obj) != nullptr) return false;
        int id = obj->m_objectID;
        if (isRealSpikeID(id) || isCrossGlitchID(id)) return false;
        if ((id >= 1 && id <= 7) || id == 83) return false;
        return true;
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

    ccColor4F lookupSlotColor(const StyleDNA& dna, int channelID, float alpha, ccColor4F fallback) {
        for (const auto& c : dna.colors) {
            if (c.oldChannel == channelID) {
                return {c.rgb.r / 255.f, c.rgb.g / 255.f, c.rgb.b / 255.f, alpha};
            }
        }
        return fallback;
    }

    // 5 Kiểu hoa văn nguyên cỡ 1.0x đúng chuẩn lưới ô vuông:
    // 0: Thẳng / Song song | 1: Sóng lớn | 2: Ngang lên xuống | 3: Zig-Zag | 4: Sóng nhỏ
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

        const StyleDNA& dna = g_slots[m_selectedSlot];
        if (!dna.hasData) {
            if (m_idTableLabel) {
                m_idTableLabel->setString(
                    fmt::format("Gen {} dang trong!\nSang map khac boi den deco roi bam HOC PHONG CACH.", m_selectedSlot + 1).c_str()
                );
            }
            return;
        }

        int patternID = !dna.innerPatterns.empty() ? dna.innerPatterns[0].id : 211;
        std::stringstream tableStream;
        tableStream << "Loi: ID " << dna.coreBlock.id
                    << " | Hoa van 1.0x: ID " << patternID
                    << " | Gai ngoai: " << dna.outerSpikes.size() << "\nVat lieu goc: ";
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

        ccColor4F cBase = lookupSlotColor(dna, dna.coreBlock.baseCol, 0.92f, {0.15f, 0.15f, 0.2f, 0.92f});
        ccColor4F cEdge = {1.0f, 1.0f, 1.0f, 0.95f};
        if (!dna.edgeDetails.empty()) {
            cEdge = lookupSlotColor(dna, dna.edgeDetails[0].baseCol, 0.95f, cEdge);
        }
        ccColor4F cInner = {0.95f, 0.35f, 0.35f, 0.95f};
        if (!dna.innerPatterns.empty()) {
            cInner = lookupSlotColor(dna, dna.innerPatterns[0].baseCol, 0.95f, cInner);
        }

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
                drawSlopeQuad(m_previewCanvas, px, py, half, half, obj->getRotation(), obj->isFlipX(), obj->isFlipY(), cBase, 1.0f, cEdge);
                continue;
            }

            bool hasTop = occupied.count({gx, gy + 30}) > 0;
            bool hasBot = occupied.count({gx, gy - 30}) > 0;
            bool hasLeft = occupied.count({gx - 30, gy}) > 0;
            bool hasRight = occupied.count({gx + 30, gy}) > 0;
            bool isCore = (hasTop && hasBot && hasLeft && hasRight);

            drawRotatedQuad(m_previewCanvas, px, py, half, half, 0.f, cBase, 0.f, {0,0,0,0});

            if (!hasTop) m_previewCanvas->drawSegment({px - half, py + half}, {px + half, py + half}, 1.0f, cEdge);
            if (!hasBot) m_previewCanvas->drawSegment({px - half, py - half}, {px + half, py - half}, 1.0f, cEdge);
            if (!hasLeft) m_previewCanvas->drawSegment({px - half, py - half}, {px - half, py + half}, 1.0f, cEdge);
            if (!hasRight) m_previewCanvas->drawSegment({px + half, py - half}, {px + half, py + half}, 1.0f, cEdge);

            if (isCore && isPatternCellActive(colIdx, rowIdx)) {
                drawRotatedQuad(m_previewCanvas, px, py, half * 0.88f, half * 0.88f, 0.f, cInner, 0.f, {0,0,0,0});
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
                    fmt::format("Nhac: CO (ID {}) -> Tao Kenh Mau Moi + Trigger BPM!", songID).c_str()
                );
            } else {
                m_musicStatusLabel->setString("Nhac: KHONG CO -> Tao Kenh Mau Moi + Cuc Doi Mau!");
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
        g_slots[m_selectedSlot] = StyleDNA();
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

            if (isFakeSpikeID(id)) {
                dna.outerSpikes.push_back(piece);
            } else if (sc >= 0.85f && std::fmod(std::abs(rot), 90.0f) < 1.0f && (id == 211 || id == 467 || id == 731)) {
                baseBlockFreq[id]++;
            } else {
                dna.innerPatterns.push_back(piece);
            }
        }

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
            fmt::format("Da hoc xong Gen {} ({} vat lieu)!", m_selectedSlot + 1, dna.idCounts.size()),
            NotificationIcon::Success
        )->show();
}
    // Tự động tìm các kênh màu hoàn toàn trống từ Channel 50 trở lên (không bao giờ đè màu cũ của map)
    std::map<int, int> allocateSafeNewColors(LevelEditorLayer* editorLayer, const StyleDNA& dna) {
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

    void generateColorAndMusicTriggers(std::stringstream& objStream, float minX, float maxX, float topY, const StyleDNA& dna, const std::map<int, int>& channelMap, bool hasSong) {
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
        const StyleDNA& dna = g_slots[m_selectedSlot];

        if (!dna.hasData) {
            FLAlertLayer::create("AutoDeco v13.0", "O Gen nay dang trong! Hay sang map khac bam HOC PHONG CACH truoc.", "OK")->show();
            return;
        }

        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("AutoDeco v13.0", "Hay boi den gameplay map cua ban truoc!", "OK")->show();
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
            FLAlertLayer::create("AutoDeco v13.0", "Khong tim thay khoi gameplay hop le nao!", "OK")->show();
            return;
        }

        std::map<int, int> channelMap = allocateSafeNewColors(editorLayer, dna);
        int safeCoreBase = mapSafeColor(channelMap, dna.coreBlock.baseCol, 50);
        int safeCoreDet  = mapSafeColor(channelMap, dna.coreBlock.detailCol, 51);
        int oldEdgeCol   = !dna.edgeDetails.empty() ? dna.edgeDetails[0].baseCol : dna.coreBlock.detailCol;
        int safeEdgeCol  = mapSafeColor(channelMap, oldEdgeCol, safeCoreDet);

        DecoPiece uniformPattern = !dna.innerPatterns.empty() ? dna.innerPatterns[0] : DecoPiece{211, 0.f, 1.0f, dna.coreBlock.detailCol, oldEdgeCol, 3};
        int safePatBase = mapSafeColor(channelMap, uniformPattern.baseCol, safeCoreDet);
        int safePatDet  = mapSafeColor(channelMap, uniformPattern.detailCol, safeEdgeCol);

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

            // 1. Gai thật -> Gai giả khớp 1:1 hướng (rot, flipX, flipY) và kích cỡ To/Vừa/Nhỏ
            if (isRealSpikeID(id)) {
                int fakeSpikeID = getMatchingFakeSpikeID(id);
                objStream << "1," << fakeSpikeID
                          << ",2," << x << ",3," << y
                          << ",4," << flipX << ",5," << flipY
                          << ",6," << rot << ",32," << scale
                          << ",20,5,21," << safeCoreBase
                          << ",22," << safeEdgeCol << ",24,4;";
                continue;
            }

            // 2. Dốc chéo -> Dốc gương 1.9 khớp 1:1 hướng (rot, flipX, flipY)
            if (isSlopeID(id)) {
                int mirrorSlope = (id == 291 || id == 299 || id == 307 || id == 315 || id == 323 || id == 331 || (id >= 667 && id <= 674)) ? 331 : 330;
                objStream << "1," << mirrorSlope
                          << ",2," << x << ",3," << y
                          << ",4," << flipX << ",5," << flipY
                          << ",6," << rot << ",32," << scale
                          << ",20,3,21," << safeCoreBase
                          << ",22," << safeEdgeCol << ",24,3;";
                continue;
            }

            int gx = static_cast<int>(std::round(x / 30.f)) * 30;
            int gy = static_cast<int>(std::round(y / 30.f)) * 30;
            int colIdx = gx / 30;
            int rowIdx = gy / 30;

            bool hasTop = occupiedCoords.count({gx, gy + 30}) > 0;
            bool hasBot = occupiedCoords.count({gx, gy - 30}) > 0;
            bool hasLeft = occupiedCoords.count({gx - 30, gy}) > 0;
            bool hasRight = occupiedCoords.count({gx + 30, gy}) > 0;
            bool isCore = (hasTop && hasBot && hasLeft && hasRight);

            // Layer 2 (20,2): Lõi nền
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
                if (!hasTop)   objStream << "1,211,2," << x << ",3," << (y + edgeOff) << ",6,0,128," << scale << ",129," << thick << ",20,3,21," << safeEdgeCol << ",24,5;";
                if (!hasBot)   objStream << "1,211,2," << x << ",3," << (y - edgeOff) << ",6,0,128," << scale << ",129," << thick << ",20,3,21," << safeEdgeCol << ",24,5;";
                if (!hasLeft)  objStream << "1,211,2," << (x - edgeOff) << ",3," << y << ",6,0,128," << thick << ",129," << scale << ",20,3,21," << safeEdgeCol << ",24,5;";
                if (!hasRight) objStream << "1,211,2," << (x + edgeOff) << ",3," << y << ",6,0,128," << thick << ",129," << scale << ",20,3,21," << safeEdgeCol << ",24,5;";
            }

            // Layer 4 (20,4): Chỉ đặt hoa văn nguyên cỡ 1.0x ở các ô ruột sâu (isCore) -> Không bao giờ làm vỡ layout chi tiết nhỏ
            if (isCore && isPatternCellActive(colIdx, rowIdx)) {
                objStream << "1," << uniformPattern.id
                          << ",2," << x << ",3," << y
                          << ",6," << uniformPattern.rot << ",32," << scale
                          << ",20,4,21," << safePatBase
                          << ",22," << safePatDet
                          << ",24,3;";
            }

            // Layer 5 (20,5): Gai giả ngoài mọc thẳng đứng trên mặt sàn hở (cách đều mỗi 3 cột)
            if (!hasTop && allGameplayCoords.count({gx, gy + 30}) == 0 && (std::abs(colIdx) % 3 == 0)) {
                objStream << "1,1889,2," << (x - 7.5f * scale) << ",3," << (y + 21.f * scale)
                          << ",6,0,32," << (scale * 0.85f) << ",20,5,21," << safeCoreBase << ",22," << safeEdgeCol << ",24,4;"
                          << "1,1890,2," << (x + 2.5f * scale) << ",3," << (y + 19.f * scale)
                          << ",6,0,32," << (scale * 0.75f) << ",20,5,21," << safeCoreBase << ",22," << safeEdgeCol << ",24,4;"
                          << "1,1891,2," << (x + 10.5f * scale) << ",3," << (y + 17.f * scale)
                          << ",6,0,32," << (scale * 0.65f) << ",20,5,21," << safeCoreBase << ",22," << safeEdgeCol << ",24,4;";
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
            fmt::format("Hoan tat Gen {} (Kenh mau moi 50+, 0% hong map)!", m_selectedSlot + 1),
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
