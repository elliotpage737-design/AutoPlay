#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>
#include <algorithm>
#include <random>
#include <vector>
using namespace geode::prelude;

struct Bot {
    bool active = false, held = false, sending = false;
    bool died = false, solved = false;
    std::vector<int> best, trial;
    size_t next = 0;
    int bestTick = 0, stuck = 0, attempt = 1;
    std::mt19937 rng{std::random_device{}()};

    int random(int lo, int hi) {
        return std::uniform_int_distribution<int>(lo, hi)(rng);
    }
    void mutate() {
        int window = std::min(60 + stuck * 2, 1500);
        if (stuck > 800) window = random(60, 3000);
        int cut = std::max(0, bestTick - random(10, window));
        trial.clear();
        for (int t : best) if (t < cut) trial.push_back(t);
        int maxGap = random(0, 1) ? 30 : 120;
        for (int t = cut + random(0, maxGap); t < bestTick + 240; t += random(2, maxGap))
            trial.push_back(t);
    }
    void finishAttempt(int tick) {
        if (tick > bestTick) {
            bestTick = tick;
            best = trial;
            stuck = 0;
        } else stuck++;
        attempt++;
        mutate();
    }
};

static Bot bot;

static void send(GJBaseGameLayer* layer, bool down) {
    bot.sending = true;
    layer->handleButton(down, static_cast<int>(PlayerButton::Jump), true);
    bot.sending = false;
    bot.held = down;
}

class $modify(BotGameLayer, GJBaseGameLayer) {
    void handleButton(bool down, int button, bool isPlayer1) {
        if (bot.active && !bot.sending && PlayLayer::get() == this) return;
        GJBaseGameLayer::handleButton(down, button, isPlayer1);
    }
    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        if (bot.active && !bot.died && PlayLayer::get() == this) {
            int tick = m_gameState.m_currentProgress;
            while (bot.next < bot.trial.size() && bot.trial[bot.next] <= tick) {
                send(this, !bot.held);
                bot.next++;
            }
        }
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
    }
};

class $modify(BotPlayLayer, PlayLayer) {
    struct Fields {
        CCLabelBMFont* label = nullptr;
    };
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        bot = Bot{};
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) return false;
        bot.active = Mod::get()->getSettingValue<bool>("enabled") && !level->isPlatformer();
        if (!bot.active) return true;
        m_isTestMode = true;
        auto label = CCLabelBMFont::create("BOT", "bigFont.fnt");
        label->setScale(.35f);
        label->setAnchorPoint({0.f, 0.f});
        label->setPosition({5.f, 5.f});
        this->addChild(label, 1000);
        m_fields->label = label;
        return true;
    }
    void destroyPlayer(PlayerObject* player, GameObject* object) {
        PlayLayer::destroyPlayer(player, object);
        if (bot.active && object != m_anticheatSpike && player->m_isDead)
            bot.died = true;
    }
    void postUpdate(float dt) {
        PlayLayer::postUpdate(dt);
        if (!bot.active) return;
        if (m_fields->label) {
            auto text = fmt::format("BOT{}  attempt {}  now {:.1f}%",
                bot.solved ? " (solved)" : "", bot.attempt, this->getCurrentPercent());
            m_fields->label->setString(text.c_str());
        }
        if (bot.died) this->resetLevel();
    }
    void resetLevel() {
        if (bot.active) {
            if (bot.held) send(this, false);
            if (bot.died && !bot.solved)
                bot.finishAttempt(m_gameState.m_currentProgress);
            bot.died = false;
            bot.next = 0;
            if (bot.solved) bot.trial = bot.best;
        }
        PlayLayer::resetLevel();
    }
    void levelComplete() {
        if (bot.active) {
            bot.solved = true;
            bot.best = bot.trial;
        }
        PlayLayer::levelComplete();
    }
};
