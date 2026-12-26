#include <Geode/Geode.hpp>
#include <Geode/modify/EditorUI.hpp>
#include <Geode/modify/LevelEditorLayer.hpp>
#include <Geode/utils/async.hpp>
#include <Geode/utils/web.hpp>
#include <charconv>
#include <unordered_set>
#include "Engine.hpp"

using namespace geode::prelude;

static std::vector<Ref<GameObject>> s_lastBatch;

static int toInt(std::string_view v) {
    int n = 0;
    std::from_chars(v.data(), v.data() + v.size(), n);
    return n;
}

static std::vector<std::string_view> split(std::string_view s, char sep) {
    std::vector<std::string_view> out;
    for (size_t start = 0;;) {
        auto end = s.find(sep, start);
        out.push_back(s.substr(start, end - start));
        if (end == std::string_view::npos) return out;
        start = end + 1;
    }
}

// Every group and colour channel that any object or trigger in the level mentions.
static void findUsed(LevelEditorLayer* lel, std::unordered_set<int>& groups, std::unordered_set<int>& colors) {
    for (auto obj : CCArrayExt<GameObject*>(lel->m_objects)) {
        std::string save = obj->getSaveString(lel);
        auto parts = split(save, ',');
        for (size_t i = 0; i + 1 < parts.size(); i += 2) {
            int key = toInt(parts[i]);
            auto value = parts[i + 1];
            if (key == 57)
                for (auto g : split(value, '.')) groups.insert(toInt(g));
            if (key == 51 || key == 71) groups.insert(toInt(value));
            if (key == 21 || key == 22 || key == 23 || key == 50 || key == 51) colors.insert(toInt(value));
        }
        if (auto base = obj->m_baseColor) colors.insert(base->m_colorID);
        if (auto detail = obj->m_detailColor) colors.insert(detail->m_colorID);
    }
    // Channels the creator has set up but not used yet
    for (auto action : CCArrayExt<ColorAction*>(lel->m_effectManager->getAllColorActions())) {
        auto c = action->m_color;
        if (action->m_blending || action->m_copyID != 0 || c.r != 255 || c.g != 255 || c.b != 255)
            colors.insert(action->m_colorID);
    }
}

static bool takeFree(std::unordered_set<int>& used, int first, int last, int* out, int count) {
    int found = 0;
    for (int i = first; i <= last && found < count; i++)
        if (!used.contains(i)) out[found++] = i;
    return found == count;
}

static std::string runDecorator(EditorUI* ui, std::string const& prompt) {
    auto lel = ui->m_editorLayer;
    std::vector<GameObject*> selected;
    if (auto arr = ui->getSelectedObjects())
        for (auto obj : CCArrayExt<GameObject*>(arr)) selected.push_back(obj);
    if (selected.empty() && ui->m_selectedObject) selected.push_back(ui->m_selectedObject);

    std::vector<deco::Rect> rects;
    for (auto obj : selected) {
        // Never cover hazards or slopes: players must still see them.
        auto type = obj->m_objectType;
        if (type == GameObjectType::Hazard || type == GameObjectType::AnimatedHazard ||
            type == GameObjectType::Slope) continue;
        auto r = obj->getObjectRect();
        if (r.size.width < 4 || r.size.height < 4) continue;
        rects.push_back({r.origin.x, r.origin.y, r.size.width, r.size.height});
    }
    if (rects.empty()) return "Select some blocks first";
    if (rects.size() > 3000) return "Select fewer than 3000 blocks";

    auto style = deco::parse(prompt);
    for (auto part : split(Mod::get()->getSavedValue<std::string>("palette", ""), ','))
        if (int id = toInt(part); id > 0) style.ids.push_back(id);

    std::unordered_set<int> usedGroups, usedColors;
    findUsed(lel, usedGroups, usedColors);
    deco::Ids ids;
    ids.base = (int)Mod::get()->getSettingValue<int64_t>("base-object");
    ids.glow = (int)Mod::get()->getSavedValue<int64_t>("glow-id", 0);
    ids.glowW = (float)Mod::get()->getSavedValue<double>("glow-w", 30.0);
    ids.glowH = (float)Mod::get()->getSavedValue<double>("glow-h", 30.0);
    if (!takeFree(usedColors, 20, 999, ids.chan, deco::ChanCount)) return "No free colour channels";
    if (deco::needsGroups(style) && !takeFree(usedGroups, 1, 9999, ids.group, deco::GroupCount))
        return "No free groups";

    deco::Builder builder{ids, (size_t)Mod::get()->getSettingValue<int64_t>("max-objects")};
    deco::decorate(builder, rects, style, std::random_device{}());

    deco::RGB colors[deco::ChanCount] = {
        deco::mix(style.base, {0, 0, 0}, .65f), style.base,
        deco::mix(style.base, {255, 255, 255}, .55f), style.accent, style.accent,
        deco::mix(style.base, {25, 30, 80}, .85f),            // cool see-through shadow
        deco::mix(style.base, {255, 245, 215}, .7f)};         // warm blended light
    for (int i = 0; i < deco::ChanCount; i++) {
        auto action = lel->m_effectManager->getColorAction(ids.chan[i]);
        if (!action) return "Could not create colour channels";
        ccColor3B c = {(GLubyte)colors[i].r, (GLubyte)colors[i].g, (GLubyte)colors[i].b};
        float opacity = i == deco::Glow ? .22f : i == deco::Shadow ? .4f : i == deco::Shine ? .18f : 1.f;
        action->m_colorID = ids.chan[i];
        action->m_color = action->m_fromColor = action->m_toColor = c;
        action->m_currentOpacity = action->m_fromOpacity = action->m_toOpacity = opacity;
        action->m_duration = 0.f;
        action->m_copyID = 0;
        action->m_blending = i == deco::Glow || i == deco::Shine;
    }

    std::string level;
    for (auto& o : builder.out) level += o + ";";
    auto created = lel->createObjectsFromString(level, true, false);
    s_lastBatch.clear();
    if (created)
        for (auto obj : CCArrayExt<GameObject*>(created)) s_lastBatch.emplace_back(obj);
    ui->deselectAll();
    ui->updateButtons();

    auto msg = fmt::format("Added {} objects", s_lastBatch.size());
    if (builder.full) msg += " (hit your max)";
    return msg;
}

class DecoPopup : public geode::Popup {
    Ref<EditorUI> m_ui;
    TextInput* m_input = nullptr;
    CCLabelBMFont* m_status = nullptr;
    async::TaskHolder<web::WebResponse> m_task;
    bool m_busy = false;

    void status(std::string const& text) {
        m_status->setString(text.c_str());
        m_status->limitLabelWidth(330.f, .45f, .1f);
    }
    void button(char const* text, float x, float y, SEL_MenuHandler handler) {
        auto spr = ButtonSprite::create(text, "goldFont.fnt", "GJ_button_01.png", .7f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, handler);
        btn->setPosition({x, y});
        m_buttonMenu->addChild(btn);
    }
    bool init(EditorUI* ui) {
        if (!Popup::init(360.f, 220.f)) return false;
        m_ui = ui;
        this->setTitle("Deco AI");

        m_input = TextInput::create(320.f, "purple crystal cave with butterflies", "chatFont.fnt");
        m_input->setCommonFilter(CommonFilter::Any);
        m_input->setMaxCharCount(200);
        m_input->setString(Mod::get()->getSavedValue<std::string>("prompt", ""));
        m_input->setPosition({180.f, 150.f});
        m_mainLayer->addChild(m_input);

        button("Decorate", 105.f, 105.f, menu_selector(DecoPopup::onDecorate));
        button("Remove last", 255.f, 105.f, menu_selector(DecoPopup::onRemove));
        button("Palette", 70.f, 65.f, menu_selector(DecoPopup::onSavePalette));
        button("Clear", 180.f, 65.f, menu_selector(DecoPopup::onClearPalette));
        button("Set glow", 285.f, 65.f, menu_selector(DecoPopup::onSetGlow));

        m_status = CCLabelBMFont::create("", "bigFont.fnt");
        m_status->setPosition({180.f, 25.f});
        m_mainLayer->addChild(m_status);
        status("Select blocks, type a style, press Decorate");
        return true;
    }
    void finish(std::string const& prompt) {
        m_busy = false;
        status(runDecorator(m_ui, prompt));
    }
    void onDecorate(CCObject*) {
        if (m_busy) return;
        std::string prompt = m_input->getString();
        Mod::get()->setSavedValue("prompt", prompt);
        if (!Mod::get()->getSettingValue<bool>("use-ollama")) return finish(prompt);

        m_busy = true;
        status("Local AI is thinking...");
        matjson::Value body;
        body["model"] = Mod::get()->getSettingValue<std::string>("ollama-model");
        body["stream"] = false;
        body["prompt"] =
            "You pick a Geometry Dash decoration style. Reply ONLY with keywords, never numbers. "
            "Up to two colors from: red orange yellow green cyan blue purple pink white black brown gray. "
            "Then any of: crystal vine brick stripe star firefly butterfly petal minimal detailed. "
            "Request: " + prompt;
        auto req = web::WebRequest();
        req.bodyJSON(body);
        req.timeout(asp::Duration::fromSecs(60));
        m_task.spawn(req.post("http://127.0.0.1:11434/api/generate"), [this, prompt](web::WebResponse res) {
            std::string extra;
            if (res.ok())
                if (auto json = res.json())
                    extra = json.unwrap()["response"].asString().unwrapOr("");
            finish(prompt + " " + extra);
            if (extra.empty()) Notification::create("Ollama not reached, used built-in AI")->show();
        });
    }
    void onRemove(CCObject*) {
        if (m_busy) return;
        auto lel = m_ui->m_editorLayer;
        int n = 0;
        m_ui->deselectAll();
        for (auto& obj : s_lastBatch)
            if (lel->m_objects->containsObject(obj)) {
                lel->removeObject(obj, true);
                n++;
            }
        s_lastBatch.clear();
        m_ui->updateButtons();
        status(fmt::format("Removed {} objects", n));
    }
    void onSavePalette(CCObject*) {
        std::set<int> found;
        if (auto arr = m_ui->getSelectedObjects())
            for (auto obj : CCArrayExt<GameObject*>(arr)) found.insert(obj->m_objectID);
        if (auto one = m_ui->m_selectedObject) found.insert(one->m_objectID);
        if (found.empty()) return status("Select the objects you want it to use");
        std::string text;
        for (int id : found) text += std::to_string(id) + ",";
        Mod::get()->setSavedValue("palette", text);
        status(fmt::format("Saved {} object types", found.size()));
    }
    void onSetGlow(CCObject*) {
        auto obj = m_ui->m_selectedObject;
        if (!obj)
            if (auto arr = m_ui->getSelectedObjects())
                if (arr->count() == 1) obj = static_cast<GameObject*>(arr->objectAtIndex(0));
        if (!obj) return status("Select ONE glow object first");
        auto size = obj->getContentSize();
        if (size.width < 1 || size.height < 1) return status("That object can't be used");
        Mod::get()->setSavedValue<int64_t>("glow-id", obj->m_objectID);
        Mod::get()->setSavedValue<double>("glow-w", size.width);
        Mod::get()->setSavedValue<double>("glow-h", size.height);
        status("Glow object saved");
    }
    void onClearPalette(CCObject*) {
        Mod::get()->setSavedValue("palette", std::string());
        status("Palette cleared");
    }

public:
    static DecoPopup* create(EditorUI* ui) {
        auto popup = new DecoPopup();
        if (popup->init(ui)) {
            popup->autorelease();
            return popup;
        }
        delete popup;
        return nullptr;
    }
};

static void setButtonVisible(EditorUI* ui, bool visible) {
    if (!ui) return;
    if (auto btn = ui->getChildByIDRecursive("deco-button"_spr)) btn->setVisible(visible);
}

class $modify(DecoEditorUI, EditorUI) {
    bool init(LevelEditorLayer* lel) {
        if (!EditorUI::init(lel)) return false;
        s_lastBatch.clear();
        auto spr = ButtonSprite::create("AI", "goldFont.fnt", "GJ_button_04.png", .8f);
        spr->setScale(.7f);
        auto btn = CCMenuItemSpriteExtra::create(spr, this, menu_selector(DecoEditorUI::onDeco));
        btn->setID("deco-button"_spr);
        if (auto menu = this->getChildByID("undo-menu")) {
            menu->addChild(btn);
            menu->updateLayout();
        } else {
            auto own = CCMenu::create();
            auto size = CCDirector::get()->getWinSize();
            own->setPosition({size.width / 2, size.height - 55});
            own->addChild(btn);
            this->addChild(own, 10);
        }
        return true;
    }
    void onDeco(CCObject*) {
        if (auto popup = DecoPopup::create(this)) popup->show();
    }
    void showUI(bool show) {
        EditorUI::showUI(show);
        setButtonVisible(this, show);
    }
    void playtestStopped() {
        EditorUI::playtestStopped();
        setButtonVisible(this, true);
    }
};

class $modify(LevelEditorLayer) {
    void onPlaytest() {
        LevelEditorLayer::onPlaytest();
        setButtonVisible(m_editorUI, false);
    }
    void onStopPlaytest() {
        LevelEditorLayer::onStopPlaytest();
        setButtonVisible(m_editorUI, true);
    }
};
