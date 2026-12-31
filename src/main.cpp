#include <Geode/Geode.hpp>
#include <Geode/loader/GameEvent.hpp>
#include <Geode/loader/SettingV3.hpp>
#include <Geode/modify/GJBaseGameLayer.hpp>

using namespace geode::prelude;

class $modify(SpamLayer, GJBaseGameLayer) {
    struct Fields {
        bool held[2] = {false, false};      // что реально жмёт игрок
        bool virt[2] = {false, false};      // что видит игра
        bool spam[2] = {false, false};
        int since[2] = {100000, 100000};    // тиков с прошлого нажатия
        double acc[2] = {0.0, 0.0};
    };

    bool allowed() {
        if (!Mod::get()->getSettingValue<bool>("enabled")) return false;
        if (!Mod::get()->getSettingValue<bool>("practice-only")) return true;
        auto pl = PlayLayer::get();
        return !pl || pl->m_isPracticeMode;
    }

    int windowTicks() {
        return static_cast<int>(Mod::get()->getSettingValue<int64_t>("window-ms") * 240 / 1000);
    }

    void send(int p, bool down) {
        m_fields->virt[p] = down;
        GJBaseGameLayer::handleButton(down, 1, p == 0);
    }

    void handleButton(bool down, int button, bool isPlayer1) {
        if (button != 1) {
            GJBaseGameLayer::handleButton(down, button, isPlayer1);
            return;
        }
        int p = isPlayer1 ? 0 : 1;
        m_fields->held[p] = down;

        if (down) {
            // два быстрых нажатия подряд = начался спам
            if (this->allowed() && !m_fields->spam[p] && m_fields->since[p] <= this->windowTicks()) {
                m_fields->spam[p] = true;
                m_fields->acc[p] = 1.0; // первый клик сразу
            }
            m_fields->since[p] = 0;
        }

        // во время спама твой ритм игнорируется
        if (!m_fields->spam[p]) this->send(p, down);
    }

    void processCommands(float dt, bool isHalfTick, bool isLastTick) {
        GJBaseGameLayer::processCommands(dt, isHalfTick, isLastTick);
        if (isHalfTick) return;

        double cps = static_cast<double>(Mod::get()->getSettingValue<int64_t>("cps"));

        for (int p = 0; p < 2; p++) {
            if (m_fields->since[p] < 100000) m_fields->since[p]++;
            if (!m_fields->spam[p]) continue;

            // перестал долбить или выключил мод: вернуть настоящее состояние
            if (!this->allowed() || m_fields->since[p] > this->windowTicks()) {
                m_fields->spam[p] = false;
                if (m_fields->virt[p] != m_fields->held[p]) this->send(p, m_fields->held[p]);
                continue;
            }

            m_fields->acc[p] += cps * 2.0 / 240.0;
            if (m_fields->acc[p] >= 1.0) {
                m_fields->acc[p] -= 1.0;
                this->send(p, !m_fields->virt[p]);
            }
        }
    }
};

$on_game(Loaded) {
    listenForKeybindSettingPresses("toggle-key", [](Keybind const&, bool down, bool repeat, double) {
        if (!down || repeat) return;
        bool now = !Mod::get()->getSettingValue<bool>("enabled");
        Mod::get()->setSettingValue<bool>("enabled", now);
        Notification::create(now ? "Spam Assist: ON" : "Spam Assist: OFF")->show();
    });
}
