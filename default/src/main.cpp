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

struct SampleItem {
    int id;
    float dx;
    float dy;
    float rot;
    float scale;
    int flipX;
    int flipY;
    int baseCol;
    int detailCol;
    int zOrder;
};

struct CapturedColor {
    int channel;
    ccColor3B rgb;
    bool blending;
};

struct DecoSlot {
    bool hasData = false;
    float spanX = 30.0f;
    float spanY = 30.0f;
    std::vector<SampleItem> items;
    std::vector<CapturedColor> colors;
    std::map<int, int> idCounts;
};

static DecoSlot g_slots[10];

class AutoDecoPopup : public geode::Popup {
protected:
    EditorUI* m_editorUI = nullptr;
    int m_selectedSlot = 0; // 0 -> 9 tương ứng Mẫu 1 -> Mẫu 10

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
        this->setTitle("AUTO DECO STUDIO v10.0 - SAMPLE CLONER");

        auto winSize = m_mainLayer->getContentSize();
        auto menu = CCMenu::create();
        menu->setPosition({0.f, 0.f});
        m_mainLayer->addChild(menu);

        // --- KHUNG TRÁI: 10 Ô LƯU MẪU TỪ MAP KHÁC ---
        auto leftPanel = CCScale9Sprite::create("square02b_001.png");
        leftPanel->setColor({0, 0, 0});
        leftPanel->setOpacity(85);
        leftPanel->setContentSize({224.f, 218.f});
        leftPanel->setPosition({122.f, 166.f});
        m_mainLayer->addChild(leftPanel);

        auto lblLeft = CCLabelBMFont::create("KHO 10 MAU DECO DA LUU", "bigFont.fnt");
        lblLeft->setScale(0.28f);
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

        // Nút Lưu mẫu từ map khác vào ô đang chọn & Nút Xóa ô
        auto saveSpr = ButtonSprite::create("LUU MAU VAO O", 130.f, true, "goldFont.fnt", "GJ_button_02.png", 21.f, 0.45f);
        auto saveBtn = CCMenuItemSpriteExtra::create(
            saveSpr, this, menu_selector(AutoDecoPopup::onCaptureToSlot)
        );
        saveBtn->setPosition({95.f, 80.f});
        menu->addChild(saveBtn);

        auto clearSpr = ButtonSprite::create("XOA O", 65.f, true, "goldFont.fnt", "GJ_button_06.png", 21.f, 0.45f);
        auto clearBtn = CCMenuItemSpriteExtra::create(
            clearSpr, this, menu_selector(AutoDecoPopup::onClearSlot)
        );
        clearBtn->setPosition({195.f, 80.f});
        menu->addChild(clearBtn);

        // --- KHUNG PHẢI TRÊN: HÌNH ẢNH BỐ CỤC MẪU DECO ---
        auto previewBox = CCScale9Sprite::create("square02b_001.png");
        previewBox->setColor({10, 12, 18});
        previewBox->setOpacity(235);
        previewBox->setContentSize({218.f, 105.f});
        previewBox->setPosition({352.f, 222.f});
        m_mainLayer->addChild(previewBox);

        auto lblPreview = CCLabelBMFont::create("HINH ANH BO CUC & MAU SAC", "bigFont.fnt");
        lblPreview->setScale(0.25f);
        lblPreview->setColor({120, 255, 160});
        lblPreview->setPosition({352.f, 265.f});
        m_mainLayer->addChild(lblPreview);

        m_previewCanvas = CCDrawNode::create();
        m_previewCanvas->setPosition({352.f, 222.f});
        m_mainLayer->addChild(m_previewCanvas, 5);

        // --- KHUNG PHẢI GIỮA: BẢNG THỐNG KÊ OBJECT ID ĐÃ DÙNG ---
        auto tableBox = CCScale9Sprite::create("square02b_001.png");
        tableBox->setColor({18, 22, 30});
        tableBox->setOpacity(220);
        tableBox->setContentSize({218.f, 52.f});
        tableBox->setPosition({352.f, 138.f});
        m_mainLayer->addChild(tableBox);

        m_idTableLabel = CCLabelBMFont::create("Bang ID Khoi: Chua co du lieu", "chatFont.fnt");
        m_idTableLabel->setScale(0.54f);
        m_idTableLabel->setColor({255, 235, 150});
        m_idTableLabel->setPosition({352.f, 138.f});
        m_mainLayer->addChild(m_idTableLabel, 6);

        // --- KHUNG PHẢI DƯỚI: BỘ LỌC ĐỊA HÌNH MAP MÌNH ---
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
        m_statusLabel->setScale(0.52f);
        m_statusLabel->setColor({190, 220, 255});
        m_statusLabel->setPosition({352.f, 66.f});
        m_mainLayer->addChild(m_statusLabel);

        // --- NÚT AUTO DECO DẢI ĐỀU ---
        auto decoSpr = ButtonSprite::create("AUTO DECO DAI DEU", "goldFont.fnt", "GJ_button_01.png", 0.85f);
        auto decoBtn = CCMenuItemSpriteExtra::create(
            decoSpr, this, menu_selector(AutoDecoPopup::onDecorate)
        );
        decoBtn->setPosition({winSize.width * 0.5f, 32.f});
        menu->addChild(decoBtn);

        refreshUI();
        return true;
}
    bool isRealSpikeID(int id) {
        return (id == 8 || id == 39 || id == 103 || id == 135 || id == 177 || id == 178 || id == 179);
    }

    bool isSlopeID(int id) {
        return (id >= 289 && id <= 336) || (id >= 665 && id <= 674) || (id >= 1338 && id <= 1345);
    }

    // Chỉ lấy phần trang trí thuần túy của map khác (tự động loại bỏ khối va chạm gameplay cơ bản & gai thật)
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

    ccColor4F lookupSlotColor(const DecoSlot& slot, int channelID, float alpha) {
        for (const auto& c : slot.colors) {
            if (c.channel == channelID) {
                return {c.rgb.r / 255.f, c.rgb.g / 255.f, c.rgb.b / 255.f, alpha};
            }
        }
        return {0.85f, 0.85f, 0.90f, alpha};
    }

    // Hiển thị hình ảnh bố cục & màu sắc thực tế của mẫu đang chọn + Bảng thống kê ID khối
    void updateSlotPreviewAndTable() {
        if (!m_previewCanvas) return;
        m_previewCanvas->clear();

        const DecoSlot& slot = g_slots[m_selectedSlot];
        if (!slot.hasData || slot.items.empty()) {
            if (m_idTableLabel) {
                m_idTableLabel->setString(
                    fmt::format("Mau {} dang trong!\nSang map khac boi den deco roi bam LUU MAU VAO O.", m_selectedSlot + 1).c_str()
                );
            }
            return;
        }

        // 1. Vẽ lại hình ảnh bố cục thực tế của mẫu với đúng màu RGB đã bắt được
        float fitScale = std::min(190.f / std::max(30.f, slot.spanX), 85.f / std::max(30.f, slot.spanY));
        fitScale = std::min(fitScale, 0.90f);

        float centerX = slot.spanX * 0.5f - 15.0f;
        float centerY = 0.0f;

        for (const auto& item : slot.items) {
            float px = (item.dx - centerX) * fitScale;
            float py = (item.dy - centerY) * fitScale;
            float half = 14.0f * item.scale * fitScale;

            ccColor4F fill = lookupSlotColor(slot, item.baseCol, 0.85f);
            ccColor4F border = lookupSlotColor(slot, item.detailCol, 0.95f);
            drawRotatedQuad(m_previewCanvas, px, py, half, half, item.rot, fill, 0.9f, border);
        }

        // 2. Tạo bảng thống kê các Object ID mà tác giả map kia đã dùng
        std::stringstream tableStream;
        tableStream << "Cac ID khoi da dung (" << slot.items.size() << " obj): ";
        int shown = 0;
        for (const auto& kv : slot.idCounts) {
            if (shown > 0) tableStream << ", ";
            tableStream << "ID " << kv.first << " (x" << kv.second << ")";
            shown++;
            if (shown >= 6) {
                if (slot.idCounts.size() > 6) tableStream << "...";
                break;
            }
        }
        if (m_idTableLabel) {
            m_idTableLabel->setString(tableStream.str().c_str());
        }
}
    void refreshUI() {
        for (int i = 0; i < 10; ++i) {
            std::string label = g_slots[i].hasData
                ? fmt::format("Mau {} ({})", i + 1, g_slots[i].items.size())
                : fmt::format("Mau {} [Trong]", i + 1);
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
                fmt::format("Dang chon: Mau {} | Vung boi den hien tai: {} obj", m_selectedSlot + 1, selCount).c_str()
            );
        }

        updateSlotPreviewAndTable();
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
        g_slots[m_selectedSlot] = DecoSlot();
        refreshUI();
        Notification::create(fmt::format("Da xoa Mau {}!", m_selectedSlot + 1), NotificationIcon::Info)->show();
    }

    // Chụp toàn bộ bố cục deco + thống kê ID khối + sao chép nguyên vẹn kênh màu RGB từ map gốc
    void onCaptureToSlot(CCObject*) {
        if (!m_editorUI) return;
        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("Luu Mau Deco", "Hay boi den cum trang tri o map khac truoc!", "OK")->show();
            return;
        }

        float minX = 999999.f, maxX = -999999.f;
        float minY = 999999.f, maxY = -999999.f;
        float sumY = 0.f;
        std::vector<GameObject*> decoList;

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (!isPureDecoObject(obj)) continue;

            float px = obj->getPositionX();
            float py = obj->getPositionY();
            if (px < minX) minX = px;
            if (px > maxX) maxX = px;
            if (py < minY) minY = py;
            if (py > maxY) maxY = py;
            sumY += py;
            decoList.push_back(obj);
        }

        if (decoList.empty()) {
            FLAlertLayer::create("Luu Mau Deco", "Khong tim thay object trang tri nao (chi toan khoi gameplay)!", "OK")->show();
            return;
        }

        DecoSlot newSlot;
        newSlot.hasData = true;
        float rawWidth = (maxX - minX) + 30.0f;
        newSlot.spanX = std::max(30.0f, std::round(rawWidth / 30.0f) * 30.0f);
        newSlot.spanY = std::max(30.0f, (maxY - minY) + 30.0f);

        float anchorX = minX;
        float anchorY = sumY / decoList.size();
        std::set<int> usedChannels;

        for (auto obj : decoList) {
            int bCol = obj->m_baseColor ? obj->m_baseColor->m_colorID : 1;
            int dCol = obj->m_detailColor ? obj->m_detailColor->m_colorID : 1;
            if (bCol > 0) usedChannels.insert(bCol);
            if (dCol > 0) usedChannels.insert(dCol);

            newSlot.idCounts[obj->m_objectID]++;
            newSlot.items.push_back({
                obj->m_objectID,
                obj->getPositionX() - anchorX,
                obj->getPositionY() - anchorY,
                obj->getRotation(),
                obj->getScale(),
                obj->isFlipX() ? 1 : 0,
                obj->isFlipY() ? 1 : 0,
                bCol,
                dCol,
                obj->m_zOrder
            });
        }

        // Lưu toàn bộ mã màu RGB & Blending của các kênh màu đang dùng bên map gốc
        if (auto editorLayer = LevelEditorLayer::get()) {
            if (editorLayer->m_levelSettings && editorLayer->m_levelSettings->m_effectManager) {
                auto effMgr = editorLayer->m_levelSettings->m_effectManager;
                for (int ch : usedChannels) {
                    if (ch >= 1000) continue; // Bỏ qua màu hệ thống đặc biệt (Player 1/2, BG)
                    if (auto act = effMgr->getColorAction(ch)) {
                        newSlot.colors.push_back({ch, act->m_fromColor, act->m_blending});
                    }
                }
            }
        }

        g_slots[m_selectedSlot] = newSlot;
        refreshUI();
        Notification::create(
            fmt::format("Da luu {} chi tiet & {} kenh mau vao Mau {}!", newSlot.items.size(), newSlot.colors.size(), m_selectedSlot + 1),
            NotificationIcon::Success
        )->show();
    }
    void restoreSlotColorsToEditor(LevelEditorLayer* editorLayer, const DecoSlot& slot) {
        if (!m_copyColors || !editorLayer || !editorLayer->m_levelSettings || !editorLayer->m_levelSettings->m_effectManager) return;
        auto effMgr = editorLayer->m_levelSettings->m_effectManager;

        for (const auto& c : slot.colors) {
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

    // Thuật toán Dải Đều Thông Minh: Khớp từng cột địa hình từ trái qua phải, giữ thẳng góc chuẩn của mẫu gốc
    void onDecorate(CCObject*) {
        if (!m_editorUI) return;
        const DecoSlot& slot = g_slots[m_selectedSlot];

        if (!slot.hasData || slot.items.empty()) {
            FLAlertLayer::create("AutoDeco v10.0", "O mau nay dang trong! Hay sang map khac luu mau truoc.", "OK")->show();
            return;
        }

        auto selected = m_editorUI->getSelectedObjects();
        if (!selected || selected->count() == 0) {
            FLAlertLayer::create("AutoDeco v10.0", "Hay boi den phan gameplay cua ban can dải deco truoc!", "OK")->show();
            return;
        }

        auto editorLayer = LevelEditorLayer::get();
        if (!editorLayer) return;

        // Gom các khối gameplay hợp lệ theo từng cột X và tìm mặt trên cùng của từng cụm liền kề
        std::map<int, std::vector<GameObject*>> columns;
        std::set<std::pair<int, int>> occupied;

        for (unsigned int i = 0; i < selected->count(); ++i) {
            auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i));
            if (!isTargetSurfaceValid(obj)) continue;

            int gx = static_cast<int>(std::round(obj->getPositionX() / 30.0f)) * 30;
            int gy = static_cast<int>(std::round(obj->getPositionY() / 30.0f)) * 30;

            if (occupied.insert({gx, gy}).second) {
                columns[gx].push_back(obj);
            }
        }

        if (columns.empty()) {
            FLAlertLayer::create("AutoDeco v10.0", "Khong tim thay khoi gameplay hop le nao trong vung chon!", "OK")->show();
            return;
        }

        // Khôi phục y nguyên toàn bộ kênh màu RGB & Blending từ map gốc sang map của bạn
        restoreSlotColorsToEditor(editorLayer, slot);

        std::stringstream objStream;
        float stepX = std::max(30.0f, slot.spanX);
        float lastPlacedX = -999999.0f;
        int placedClusters = 0;

        for (auto& colPair : columns) {
            float colX = static_cast<float>(colPair.first);

            // Dải đều liên tục theo đúng chu kỳ chiều rộng của mẫu (100, 1000+ khối đều khớp khít)
            if (colX - lastPlacedX >= stepX - 5.0f) {
                // Tìm điểm neo (mặt sàn trên cùng hoặc khối đại diện của cột hiện tại)
                GameObject* anchorObj = colPair.second.front();
                for (auto candidate : colPair.second) {
                    if (candidate->getPositionY() > anchorObj->getPositionY()) {
                        anchorObj = candidate;
                    }
                }

                float anchorX = anchorObj->getPositionX();
                float anchorY = anchorObj->getPositionY();
                float targetScale = anchorObj->getScale();

                for (const auto& item : slot.items) {
                    float finalX = anchorX + (item.dx * targetScale);
                    float finalY = anchorY + (item.dy * targetScale);

                    // Giữ nguyên góc xoay (item.rot) & lật (flipX/Y) gọn gàng của mẫu gốc, KHÔNG xoay theo góc dốc
                    objStream << "1," << item.id
                              << ",2," << finalX
                              << ",3," << finalY
                              << ",4," << item.flipX
                              << ",5," << item.flipY
                              << ",6," << item.rot
                              << ",32," << (item.scale * targetScale)
                              << ",21," << item.baseCol
                              << ",22," << item.detailCol
                              << ",24," << item.zOrder << ";";
                }

                lastPlacedX = colX;
                placedClusters++;
            }
        }

        std::string finalStr = objStream.str();
        if (!finalStr.empty()) {
            editorLayer->createObjectsFromString(finalStr, false, false);
        }

        this->onClose(nullptr);
        Notification::create(
            fmt::format("Da dai deu Mau {} thanh {} cum ({} chi tiet)!", m_selectedSlot + 1, placedClusters, placedClusters * slot.items.size()),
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
