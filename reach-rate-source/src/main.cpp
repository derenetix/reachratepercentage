#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/utils/file.hpp>
#include <cvolton.level-id-api/EditorIDs.hpp>
#include "stats.hpp"

using namespace geode::prelude;

// Même nom de dossier que celui utilisé par Death Tracker
static std::string levelKey(GJGameLevel* level) {
    bool editor = level->m_levelType == GJLevelType::Editor;
    auto key = std::to_string(editor ? EditorIDs::getID(level) : level->m_levelID.value());
    if (level->m_levelType == GJLevelType::Main) key += "-local";
    if (editor) key += "-editor";
    if (level->m_dailyID > 0) key += "-daily";
    if (level->m_gauntletLevel) key += "-gauntlet";
    return key;
}

static asp::fs::Path deathTrackerFolder() {
    // Respecte un dossier de sauvegarde personnalisé dans Death Tracker
    if (auto mod = Loader::get()->getInstalledMod("elohmrow.death_tracker")) {
        auto path = mod->getSettingValue<asp::fs::Path>("save-path-new");
        if (!path.empty() && path.exists()) return path;
    }
    return dirs::getModsSaveDir() / "elohmrow.death_tracker" / "levels";
}

class $modify(ReachRateLayer, PlayLayer) {
    struct Fields {
        ReachStats m_stats;
        CCLabelBMFont* m_label = nullptr;
        std::string m_text;
        bool m_recorded = false;
    };

    bool init(GJGameLevel* level, bool dontCreateObjects) {
        if (!PlayLayer::init(level, dontCreateObjects)) return false;

        auto file = deathTrackerFolder() / levelKey(level) / "general.dt";
        if (file.exists()) {
            auto json = utils::file::readJson(file);
            if (json.isOk()) {
                auto data = json.unwrap();
                m_fields->m_stats.load(data["deaths"]);
            }
            else {
                log::warn("Fichier Death Tracker illisible : {}", json.unwrapErr());
            }
        }
        return true;
    }

    // Ajoute l'attempt en cours aux stats (depuis 0, mode normal uniquement)
    void record(float percent) {
        if (m_fields->m_recorded || m_isPracticeMode || m_isTestMode) return;
        m_fields->m_recorded = true;
        m_fields->m_stats.add(percent);
    }

    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);
        // Ignore le pic anti-triche et le noclip
        if (object == m_anticheatSpike || !player || !player->m_isDead) return;
        record(this->getCurrentPercent());
    }

    void levelComplete() {
        record(100.f);
        PlayLayer::levelComplete();
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        m_fields->m_recorded = false;
    }

    void updateProgressbar() {
        PlayLayer::updateProgressbar();
        refreshReachLabel();
    }

    void refreshReachLabel() {
        if (!m_level || m_level->isPlatformer()) return;

        auto percentLabel = m_percentageLabel;
        auto label = m_fields->m_label;
        if (!label) {
            label = CCLabelBMFont::create("", "bigFont.fnt");
            label->setID("reach-rate-label"_spr);
            label->setScale(0.4f);
            CCNode* parent = this;
            if (percentLabel && percentLabel->getParent()) parent = percentLabel->getParent();
            parent->addChild(label, 1000);
            m_fields->m_label = label;
        }

        double rate = m_fields->m_stats.rate(this->getCurrentPercent());
        std::string text = "Reach --";
        if (rate >= 0.0) {
            double shown = rate * 100.0;
            text = shown > 0.0 && shown < 1.0
                ? fmt::format("Reach {:.2f}%", shown)
                : fmt::format("Reach {:.1f}%", shown);
        }
        if (text != m_fields->m_text) {
            m_fields->m_text = text;
            label->setString(text.c_str());
        }

        // Blanc à 100 %, rouge à 0 %
        auto fade = static_cast<GLubyte>(std::lround(255.0 * (rate < 0.0 ? 1.0 : rate)));
        label->setColor({255, fade, fade});

        if (percentLabel && percentLabel->isVisible()) {
            auto size = percentLabel->getScaledContentSize();
            auto anchor = percentLabel->getAnchorPoint();
            label->setAnchorPoint({0.f, 0.5f});
            label->setPosition({
                percentLabel->getPositionX() + size.width * (1.f - anchor.x) + 6.f,
                percentLabel->getPositionY() + size.height * (0.5f - anchor.y)
            });
        }
        else {
            // Pourcentage masqué : en haut au centre, sous la barre
            auto win = CCDirector::get()->getWinSize();
            label->setAnchorPoint({0.5f, 0.5f});
            label->setPosition({win.width / 2.f, win.height - 22.f});
        }
    }
};
