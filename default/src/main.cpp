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
enum class DecoStyle {
Hell = 1,
Modern = 2,
NineCircles = 3,
CustomSample = 4
};
struct SampleItem {
int id;
float dx;
float dy;
float rot;
float scale;
int colorID;
int zOrder;
};
static std::vector<SampleItem> g_capturedSample;
static float g_sampleSpanX = 30.0f;
class AutoDecoPopup : public geode::Popup {
protected:
EditorUI* m_editorUI = nullptr;
DecoStyle m_selectedStyle = DecoStyle::Hell;
bool m_allowBlocks = true;
bool m_allowSlopes = true;
bool m_allowSpikes = false;
bool m_addPulseTrigger = true;
CCMenuItemSpriteExtra* m_btnHell = nullptr;
CCMenuItemSpriteExtra* m_btnModern = nullptr;
CCMenuItemSpriteExtra* m_btnNC = nullptr;
CCMenuItemSpriteExtra* m_btnCustom = nullptr;
CCMenuItemSpriteExtra* m_btnBlocks = nullptr;
CCMenuItemSpriteExtra* m_btnSlopes = nullptr;
CCMenuItemSpriteExtra* m_btnSpikes = nullptr;
CCMenuItemSpriteExtra* m_btnTrigger = nullptr;
ButtonSprite* makeChoiceSprite(const char* text, bool active, float width = 135.f) {
return ButtonSprite::create(
text, width, true, "goldFont.fnt",
active ? "GJ_button_01.png" : "GJ_button_04.png",
24.f, 0.55f
);
}
bool init(EditorUI* editorUI) {
if (!Popup::init(410.f, 290.f)) return false;
m_editorUI = editorUI;
this->setTitle("SMART AUTO DECO v3.5");
auto winSize = m_mainLayer->getContentSize();
auto menu = CCMenu::create();
menu->setPosition({0.f, 0.f});
m_mainLayer->addChild(menu);
auto leftPanel = CCScale9Sprite::create("square02b_001.png");
leftPanel->setColor({0, 0, 0});
leftPanel->setOpacity(75);
leftPanel->setContentSize({175.f, 175.f});
leftPanel->setPosition({105.f, 152.f});
m_mainLayer->addChild(leftPanel);
auto lblStyle = CCLabelBMFont::create("1. CHON PHONG CACH", "bigFont.fnt");
lblStyle->setScale(0.32f);
lblStyle->setColor({255, 220, 100});
lblStyle->setPosition({105.f, 228.f});
m_mainLayer->addChild(lblStyle);
m_btnHell = CCMenuItemSpriteExtra::create(
makeChoiceSprite("Sakupen / Hell", true), this, menu_selector(AutoDecoPopup::onSelectStyle)
);
m_btnHell->setTag(1);
m_btnHell->setPosition({105.f, 198.f});
menu->addChild(m_btnHell);
m_btnModern = CCMenuItemSpriteExtra::create(
makeChoiceSprite("Modern Clean", false), this, menu_selector(AutoDecoPopup::onSelectStyle)
);
m_btnModern->setTag(2);
m_btnModern->setPosition({105.f, 166.f});
menu->addChild(m_btnModern);
m_btnNC = CCMenuItemSpriteExtra::create(
makeChoiceSprite("Nine Circles", false), this, menu_selector(AutoDecoPopup::onSelectStyle)
);
m_btnNC->setTag(3);
m_btnNC->setPosition({105.f, 134.f});
menu->addChild(m_btnNC);
std::string customTitle = fmt::format("Mau Map Khac ({})", g_capturedSample.size());
m_btnCustom = CCMenuItemSpriteExtra::create(
makeChoiceSprite(customTitle.c_str(), false), this, menu_selector(AutoDecoPopup::onSelectStyle)
);
m_btnCustom->setTag(4);
m_btnCustom->setPosition({105.f, 102.f});
menu->addChild(m_btnCustom);
auto rightTopPanel = CCScale9Sprite::create("square02b_001.png");
rightTopPanel->setColor({0, 0, 0});
rightTopPanel->setOpacity(75);
rightTopPanel->setContentSize({185.f, 108.f});
rightTopPanel->setPosition({298.f, 185.f});
m_mainLayer->addChild(rightTopPanel);
auto lblFilter = CCLabelBMFont::create("2. KHU VUC CHON KHOI", "bigFont.fnt");
lblFilter->setScale(0.32f);
lblFilter->setColor({120, 230, 255});
lblFilter->setPosition({298.f, 228.f});
m_mainLayer->addChild(lblFilter);
m_btnBlocks = CCMenuItemSpriteExtra::create(
makeChoiceSprite("Khoi Vuong: BAT", true, 82.f), this, menu_selector(AutoDecoPopup::onToggleBlocks)
);
m_btnBlocks->setPosition({252.f, 196.f});
menu->addChild(m_btnBlocks);
m_btnSlopes = CCMenuItemSpriteExtra::create(
makeChoiceSprite("Doc Cheo: BAT", true, 82.f), this, menu_selector(AutoDecoPopup::onToggleSlopes)
);
m_btnSlopes->setPosition({344.f, 196.f});
menu->addChild(m_btnSlopes);
m_btnSpikes = CCMenuItemSpriteExtra::create(
makeChoiceSprite("Gai: TAT", false, 82.f), this, menu_selector(AutoDecoPopup::onToggleSpikes)
);
m_btnSpikes->setPosition({252.f, 160.f});
menu->addChild(m_btnSpikes);
m_btnTrigger = CCMenuItemSpriteExtra::create(
makeChoiceSprite("Pulse Trig: BAT", true, 82.f), this, menu_selector(AutoDecoPopup::onToggleTrigger)
);
m_btnTrigger->setPosition({344.f, 160.f});
menu->addChild(m_btnTrigger);
auto rightBotPanel = CCScale9Sprite::create("square02b_001.png");
rightBotPanel->setColor({0, 0, 0});
rightBotPanel->setOpacity(75);
rightBotPanel->setContentSize({185.f, 58.f});
rightBotPanel->setPosition({298.f, 94.f});
m_mainLayer->addChild(rightBotPanel);
auto saveSpr = ButtonSprite::create(
"LUU MAU DECO (SAVE SAMPLE)", 160.f, true, "goldFont.fnt", "GJ_button_02.png", 26.f, 0.52f
);
auto saveBtn = CCMenuItemSpriteExtra::create(
saveSpr, this, menu_selector(AutoDecoPopup::onCaptureSample)
);
saveBtn->setPosition({298.f, 94.f});
menu->addChild(saveBtn);
auto decoSpr = ButtonSprite::create("DECORATE NGAY", "goldFont.fnt", "GJ_button_01.png", 0.85f);
auto decoBtn = CCMenuItemSpriteExtra::create(
decoSpr, this, menu_selector(AutoDecoPopup::onDecorate)
);
decoBtn->setPosition({winSize.width * 0.5f, 32.f});
menu->addChild(decoBtn);
return true;
}
void refreshUI() {
m_btnHell->setNormalImage(makeChoiceSprite("Sakupen / Hell", m_selectedStyle == DecoStyle::Hell));
m_btnModern->setNormalImage(makeChoiceSprite("Modern Clean", m_selectedStyle == DecoStyle::Modern));
m_btnNC->setNormalImage(makeChoiceSprite("Nine Circles", m_selectedStyle == DecoStyle::NineCircles));
std::string customTitle = fmt::format("Mau Map Khac ({})", g_capturedSample.size());
m_btnCustom->setNormalImage(makeChoiceSprite(customTitle.c_str(), m_selectedStyle == DecoStyle::CustomSample));
m_btnBlocks->setNormalImage(makeChoiceSprite(m_allowBlocks ? "Khoi Vuong: BAT" : "Khoi Vuong: TAT", m_allowBlocks, 82.f));
m_btnSlopes->setNormalImage(makeChoiceSprite(m_allowSlopes ? "Doc Cheo: BAT" : "Doc Cheo: TAT", m_allowSlopes, 82.f));
m_btnSpikes->setNormalImage(makeChoiceSprite(m_allowSpikes ? "Gai: BAT" : "Gai: TAT", m_allowSpikes, 82.f));
m_btnTrigger->setNormalImage(makeChoiceSprite(m_addPulseTrigger ? "Pulse Trig: BAT" : "Pulse Trig: TAT", m_addPulseTrigger, 82.f));
}
void onSelectStyle(CCObject* sender) {
m_selectedStyle = static_cast<DecoStyle>(sender->getTag());
refreshUI();
}
void onToggleBlocks(CCObject*) {
m_allowBlocks = !m_allowBlocks;
refreshUI();
}
void onToggleSlopes(CCObject*) {
m_allowSlopes = !m_allowSlopes;
refreshUI();
}
void onToggleSpikes(CCObject*) {
m_allowSpikes = !m_allowSpikes;
refreshUI();
}
void onToggleTrigger(CCObject*) {
m_addPulseTrigger = !m_addPulseTrigger;
refreshUI();
}
bool isTargetObjectValid(GameObject* obj) {
if (!obj) return false;
if (typeinfo_cast<EffectGameObject*>(obj) != nullptr) return false;
int id = obj->m_objectID;
bool isSpike = (id == 8 || id == 39 || id == 103 || id == 135 || id == 177 || id == 178 || id == 179 || id == 1889);
if (isSpike) return m_allowSpikes;
bool isSlope = (id >= 289 && id <= 336) || (id >= 665 && id <= 674) || (id >= 1338 && id <= 1345);
if (isSlope) return m_allowSlopes;
bool isAlreadyDeco = (id == 211 || id == 503 || id == 1011 || id == 1753);
if (isAlreadyDeco) return false;
return m_allowBlocks;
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
int validCount = 0;
for (unsigned int i = 0; i < selected->count(); ++i) {
if (auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i))) {
float px = obj->getPositionX();
if (px < minX) minX = px;
if (px > maxX) maxX = px;
sumY += obj->getPositionY();
validCount++;
}
}
if (validCount == 0) return;
float rawWidth = (maxX - minX) + 30.0f;
g_sampleSpanX = std::max(30.0f, std::round(rawWidth / 30.0f) * 30.0f);
float anchorX = minX;
float anchorY = sumY / validCount;
g_capturedSample.clear();
for (unsigned int i = 0; i < selected->count(); ++i) {
if (auto obj = typeinfo_cast<GameObject*>(selected->objectAtIndex(i))) {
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
}
m_selectedStyle = DecoStyle::CustomSample;
refreshUI();
int blocksWide = static_cast<int>(g_sampleSpanX / 30.0f);
Notification::create(
fmt::format("Da luu mau {} obj (Chu ky lap: {} o)!", g_capturedSample.size(), blocksWide),
NotificationIcon::Success
)->show();
}
void setupAutoColors(LevelEditorLayer* editorLayer) {
if (!editorLayer || !editorLayer->m_levelSettings || !editorLayer->m_levelSettings->m_effectManager) return;
auto effMgr = editorLayer->m_levelSettings->m_effectManager;
if (auto c10 = effMgr->getColorAction(10)) {
c10->m_fromColor = {0, 0, 0};
c10->m_toColor = {0, 0, 0};
c10->m_blending = false;
}
if (auto c11 = effMgr->getColorAction(11)) {
c11->m_fromColor = {255, 25, 25};
c11->m_toColor = {255, 25, 25};
c11->m_blending = true;
}
if (auto c12 = effMgr->getColorAction(12)) {
c12->m_fromColor = {40, 210, 255};
c12->m_toColor = {40, 210, 255};
c12->m_blending = true;
}
}
void onDecorate(CCObject*) {
if (!m_editorUI) return;
auto selected = m_editorUI->getSelectedObjects();
if (!selected || selected->count() == 0) {
FLAlertLayer::create("Smart AutoDeco", "Hay boi den khu vuc khoi can trang tri truoc!", "OK")->show();
return;
}
if (m_selectedStyle == DecoStyle::CustomSample && g_capturedSample.empty()) {
FLAlertLayer::create("Smart AutoDeco", "Chua co mau nao! Hay sang map khac chon deco va bam LUU MAU DECO truoc.", "OK")->show();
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
FLAlertLayer::create("Smart AutoDeco", "Khong tim thay khoi hop le nao trong vung chon!", "OK")->show();
return;
}
std::sort(validBlocks.begin(), validBlocks.end(), [](GameObject* a, GameObject* b) {
return a->getPositionX() < b->getPositionX();
});
setupAutoColors(editorLayer);
std::stringstream objStream;
float minX = validBlocks.front()->getPositionX();
float avgY = validBlocks.front()->getPositionY();
if (m_selectedStyle == DecoStyle::CustomSample) {
float lastTileAnchorX = -999999.f;
int tileCount = 0;
for (size_t i = 0; i < validBlocks.size(); ++i) {
auto obj = validBlocks[i];
float x = obj->getPositionX();
float y = obj->getPositionY();
if (x - lastTileAnchorX >= g_sampleSpanX - 5.0f) {
lastTileAnchorX = x;
float rot = obj->getRotation();
float scale = obj->getScale();
float dirX = obj->isFlipX() ? -1.0f : 1.0f;
float dirY = obj->isFlipY() ? -1.0f : 1.0f;
float rad = -rot * (3.14159265f / 180.0f);
float cosA = std::cos(rad);
float sinA = std::sin(rad);
for (const auto& item : g_capturedSample) {
float localX = item.dx * scale * dirX;
float localY = item.dy * scale * dirY;
float finalX = x + (localX * cosA - localY * sinA);
float finalY = y + (localX * sinA + localY * cosA);
float finalRot = rot + (item.rot * dirX * dirY);
objStream << "1," << item.id
<< ",2," << finalX
<< ",3," << finalY
<< ",6," << finalRot
<< ",32," << (item.scale * scale)
<< ",21," << item.colorID
<< ",24," << item.zOrder << ";";
}
tileCount++;
}
}
if (m_addPulseTrigger) {
objStream << "1,1006,2," << (minX - 30.f) << ",3," << (avgY + 60.f)
<< ",51,11,7,255,8,80,9,80,10,0.25,45,0.05;";
}
std::string finalStr = objStream.str();
if (!finalStr.empty()) {
editorLayer->createObjectsFromString(finalStr, false, false);
}
this->onClose(nullptr);
Notification::create(
fmt::format("Da lap lai mau {} nhip lien mach!", tileCount),
NotificationIcon::Success
)->show();
return;
}
for (size_t i = 0; i < validBlocks.size(); ++i) {
auto obj = validBlocks[i];
float x = obj->getPositionX();
float y = obj->getPositionY();
float rot = obj->getRotation();
float scale = obj->getScale();
float dirX = obj->isFlipX() ? -1.0f : 1.0f;
float dirY = obj->isFlipY() ? -1.0f : 1.0f;
if (m_selectedStyle == DecoStyle::Hell) {
objStream << "1,211,2," << x << ",3," << y
<< ",6," << rot << ",32," << scale
<< ",21,10,24,1;"
<< "1,503,2," << x << ",3," << y
<< ",6," << rot << ",32," << (scale * 1.15f)
<< ",21,11,24,-1;"
<< "1,1011,2," << x << ",3," << y
<< ",6," << rot << ",32," << (scale * 0.7f)
<< ",21,11,24,2;";
} else if (m_selectedStyle == DecoStyle::Modern) {
float rad = -rot * (3.14159265f / 180.0f);
float offX = (4.5f * dirX) * std::cos(rad) - (-4.5f * dirY) * std::sin(rad);
float offY = (4.5f * dirX) * std::sin(rad) + (-4.5f * dirY) * std::cos(rad);
objStream << "1,211,2," << x << ",3," << y
<< ",6," << rot << ",32," << scale
<< ",21,12,24,1;"
<< "1,211,2," << (x + offX) << ",3," << (y + offY)
<< ",6," << rot << ",32," << scale
<< ",21,10,24,-2;";
} else if (m_selectedStyle == DecoStyle::NineCircles) {
int col = (i % 2 == 0) ? 11 : 12;
objStream << "1,211,2," << x << ",3," << y
<< ",6," << rot << ",32," << scale
<< ",21," << col << ",24,1;"
<< "1,1753,2," << x << ",3," << y
<< ",6," << rot << ",32," << scale
<< ",21,10,24,2;";
}
}
if (m_addPulseTrigger) {
objStream << "1,1006,2," << (minX - 30.f) << ",3," << (avgY + 60.f)
<< ",51,11,7,255,8,80,9,80,10,0.25,45,0.05;";
}
std::string finalStr = objStream.str();
if (!finalStr.empty()) {
editorLayer->createObjectsFromString(finalStr, false, false);
}
this->onClose(nullptr);
Notification::create(
fmt::format("Da trang tri chinh xac {} khoi!", validBlocks.size()),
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
