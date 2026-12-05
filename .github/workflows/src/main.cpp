#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <vector>

using namespace geode::prelude;

struct ClickMarker {
    cocos2d::CCPoint pos;
    bool released;
};

static cocos2d::CCDrawNode* g_draw = nullptr;
static std::vector<cocos2d::CCPoint> g_trail;
static std::vector<ClickMarker> g_clicks;

static void resetVisuals() {
    g_trail.clear();
    g_clicks.clear();
    if (g_draw) {
        g_draw->clear();
    }
}

class $modify(HitborderOverlayPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) {
            return false;
        }

        resetVisuals();

        g_draw = cocos2d::CCDrawNode::create();
        this->addChild(g_draw, 9999);
        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        resetVisuals();
    }

    void onQuit() {
        PlayLayer::onQuit();
        resetVisuals();
        g_draw = nullptr;
    }

    void pushButton(int button, bool isPlayer1) {
        PlayLayer::pushButton(button, isPlayer1);
        if (isPlayer1 && this->m_player1) {
            g_clicks.push_back({ this->m_player1->getPosition(), false });
        }
    }

    void releaseButton(int button, bool isPlayer1) {
        PlayLayer::releaseButton(button, isPlayer1);
        if (isPlayer1 && this->m_player1) {
            g_clicks.push_back({ this->m_player1->getPosition(), true });
        }
    }

    void update(float dt) {
        PlayLayer::update(dt);

        if (!g_draw || !this->m_player1) return;
        g_draw->clear();

        auto pos = this->m_player1->getPosition();

        if (g_trail.empty() || ccpDistance(g_trail.back(), pos) > 2.0f) {
            g_trail.push_back(pos);
            if (g_trail.size() > 150) {
                g_trail.erase(g_trail.begin());
            }
        }

        for (size_t i = 1; i < g_trail.size(); ++i) {
            float t = static_cast<float>(i) / static_cast<float>(g_trail.size());
            g_draw->drawSegment(
                g_trail[i - 1],
                g_trail[i],
                1.5f + t * 2.0f,
                { 1.0f, 1.0f, 1.0f, t * 0.85f }
            );
        }

        g_draw->drawDot(pos, 5.0f, { 1.0f, 1.0f, 1.0f, 1.0f });

        for (const auto& c : g_clicks) {
            g_draw->drawDot(
                c.pos,
                c.released ? 3.5f : 5.0f,
                { 1.0f, 1.0f, 1.0f, c.released ? 0.75f : 1.0f }
            );
        }
    }
};
