#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/file.hpp>

#include <algorithm>
#include <string>

using namespace geode::prelude;

class $modify(ReachRateLayer, PlayLayer) {
    struct Fields {
        int m_ends[101] = {};
        CCLabelBMFont* m_label = nullptr;
        bool m_recorded = false;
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
    }

    void updateProgressbar() {
        PlayLayer::updateProgressbar();
        if (!m_percentageLabel || !m_percentageLabel->getParent()) return;
        if (!m_level || m_level->isPlatformer()) return;

        if (!m_fields->m_label) {
            auto label = CCLabelBMFont::create("Reach --", "bigFont.fnt");
            label->setScale(0.4f);
            label->setAnchorPoint({0.f, 0.5f});
            m_percentageLabel->getParent()->addChild(label, 1000);
            m_fields->m_label = label;
        }

        int current = std::clamp(static_cast<int>(this->getCurrentPercent()), 0, 100);
        int total = 0;
        int reached = 0;
        for (int i = 0; i <= 100; i++) {
            total += m_fields->m_ends[i];
            if (i >= current) reached += m_fields->m_ends[i];
        }

        auto label = m_fields->m_label;
        // Juste à droite du pourcentage du jeu
        float width = m_percentageLabel->getScaledContentSize().width;
        float anchorX = m_percentageLabel->getAnchorPoint().x;
        label->setPosition({
            m_percentageLabel->getPositionX() + width * (1.f - anchorX) + 6.f,
            m_percentageLabel->getPositionY()
        });
        if (total == 0) return;

        float rate = static_cast<float>(reached) / total;
        std::string text = fmt::format("Reach {:.1f}%", rate * 100.f);
        label->setString(text.c_str());

        auto fade = static_cast<GLubyte>(255.f * rate);
        label->setColor({255, fade, fade});
    }
};
    }
};
