#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/file.hpp>

#include <algorithm>
#include <cmath>
#include <string>

using namespace geode::prelude;

class $modify(ReachRateLayer, PlayLayer) {
    struct Fields {
        int m_ends[101] = {};
        CCLabelBMFont* m_label = nullptr;
        bool m_recorded = false;
        float m_shown = -1.f; // valeur affichée (-1 = à initialiser)
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;
        loadDeathTracker(level);
        return true;
    }

    void addAttempts(double percent, int count) {
        int index = std::clamp(static_cast<int>(percent + 0.0001), 0, 100);
        m_fields->m_ends[index] += count;
    }

    void loadDeathTracker(GJGameLevel* level) {
        std::string key = std::to_string(level->m_levelID.value());
        if (level->m_levelType == GJLevelType::Main) key += "-local";
        if (level->m_dailyID.value() > 0) key += "-daily";
        if (level->m_gauntletLevel) key += "-gauntlet";

        auto path = dirs::getModsSaveDir() / "elohmrow.death_tracker" / "levels" / key / "general.dt";
        auto result = utils::file::readJson(path);
        if (!result.isOk()) return;

        matjson::Value data = result.unwrap();
        matjson::Value deaths = data["deaths"];

        if (deaths.contains("entries")) {
            matjson::Value entries = deaths["entries"];
            for (auto& entry : entries) {
                if (entry["startUnits"].asInt().unwrapOr(0) > 0) continue;
                int count = static_cast<int>(entry["deaths"].asInt().unwrapOr(0));
                if (entry.contains("occurrences")) {
                    matjson::Value occurrences = entry["occurrences"];
                    for (auto& occurrence : occurrences) {
                        if (occurrence["cheated"].asBool().unwrapOr(false)) count--;
                    }
                }
                auto units = entry["endUnits"].asInt().unwrapOr(-1);
                if (count > 0 && units >= 0) addAttempts(units / 1000000.0, count);
            }
        }
    }

    void recordAttempt(float percent) {
        if (m_fields->m_recorded || m_isPracticeMode || m_isTestMode) return;
        m_fields->m_recorded = true;
        addAttempts(percent, 1);
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);
        if (object == m_anticheatSpike || !player || !player->m_isDead) return;
        recordAttempt(this->getCurrentPercent());
    }

    void levelComplete() {
        recordAttempt(100.f);
        PlayLayer::levelComplete();
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->m_recorded = false;
        m_fields->m_shown = -1.f; // pas d'animation au respawn
    }

    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        refreshLabel(dt);
    }

    void refreshLabel(float dt) {
        if (!m_percentageLabel || !m_percentageLabel->getParent()) return;
        if (!m_level || m_level->isPlatformer()) return;

        auto mod = Mod::get();
        if (!m_fields->m_label) {
            auto label = CCLabelBMFont::create("", "bigFont.fnt");
            label->setScale(0.4f);
            m_percentageLabel->getParent()->addChild(label, 1000);
            m_fields->m_label = label;
        }
        auto label = m_fields->m_label;

        bool enabled = mod->getSettingValue<bool>("enabled");
        label->setVisible(enabled);
        if (!enabled) return;

        int current = std::clamp(static_cast<int>(this->getCurrentPercent()), 0, 100);
        int total = 0;
        int reached = 0;
        for (int i = 0; i <= 100; i++) {
            total += m_fields->m_ends[i];
            if (i >= current) reached += m_fields->m_ends[i];
        }

        std::string text = "--";
        float shown = 100.f;
        if (total > 0) {
            float target = 100.f * reached / total;
            shown = m_fields->m_shown;
            if (shown < 0.f || !mod->getSettingValue<bool>("animation")) {
                shown = target;
            }
            else {
                // Glisse progressivement vers la nouvelle valeur
                shown += (target - shown) * (1.f - std::exp(-8.f * dt));
                if (std::abs(target - shown) < 0.05f) shown = target;
            }
            m_fields->m_shown = shown;
            text = fmt::format("{:.1f}%", shown);
        }
        if (mod->getSettingValue<bool>("show-name")) text = "Reach " + text;
        label->setString(text.c_str());

        GLubyte fade = 255;
        if (mod->getSettingValue<bool>("gradient")) {
            fade = static_cast<GLubyte>(std::clamp(shown * 2.55f, 0.f, 255.f));
        }
        label->setColor({255, fade, fade});

        placeLabel(label, mod->getSettingValue<std::string>("position"));
    }

    void placeLabel(CCLabelBMFont* label, std::string const& position) {
        auto win = CCDirector::get()->getWinSize();
        CCPoint anchor = {0.f, 0.5f};
        CCPoint point;

        if (position == "Middle") {
            anchor = CCPoint(0.5f, 0.5f);
            point = CCPoint(win.width / 2.f, win.height / 2.f);
        }
        else if (position == "Top left") {
            anchor = CCPoint(0.f, 1.f);
            point = CCPoint(5.f, win.height - 5.f);
        }
        else if (position == "Top right") {
            anchor = CCPoint(1.f, 1.f);
            point = CCPoint(win.width - 5.f, win.height - 5.f);
        }
        else if (position == "Bottom left") {
            anchor = CCPoint(0.f, 0.f);
            point = CCPoint(5.f, 5.f);
        }
        else if (position == "Bottom right") {
            anchor = CCPoint(1.f, 0.f);
            point = CCPoint(win.width - 5.f, 5.f);
        }
        else {
            // À droite du pourcentage du jeu
            float width = m_percentageLabel->getScaledContentSize().width;
            float anchorX = m_percentageLabel->getAnchorPoint().x;
            point = CCPoint(
                m_percentageLabel->getPositionX() + width * (1.f - anchorX) + 6.f,
                m_percentageLabel->getPositionY()
            );
        }

        label->setAnchorPoint(anchor);
        label->setPosition(point);
    }
};
