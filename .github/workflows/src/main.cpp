#include <Geode/Geode.hpp>
#include <Geode/modify/PlayLayer.hpp>
#include <vector>

using namespace geode::prelude;

struct InputDot {
    cocos2d::CCPoint pos;
    bool isRelease;
};

struct HitborderState {
    cocos2d::CCDrawNode* drawNode = nullptr;
    std::vector<cocos2d::CCPoint> trail;
    std::vector<InputDot> inputDots;
};

static HitborderState g_state;

static void clearAttemptMarkers() {
    g_state.trail.clear();
    g_state.inputDots.clear();
    if (g_state.drawNode) {
        g_state.drawNode->clear();
    }
}

static cocos2d::ccColor4F classifyBorderColor(GameObject* obj) {
    // Adjust GameObjectType checks to match your 2.2091 bindings if needed.
    switch (obj->m_objectType) {
        case GameObjectType::Hazard:
        case GameObjectType::AnimatedHazard:
            return { 1.0f, 0.15f, 0.15f, 0.95f }; // Red: lethal

        case GameObjectType::YellowJumpPad:
        case GameObjectType::PinkJumpPad:
        case GameObjectType::RedJumpPad:
        case GameObjectType::YellowJumpOrb:
        case GameObjectType::PinkJumpOrb:
        case GameObjectType::RedJumpOrb:
        case GameObjectType::GreenJumpOrb:
        case GameObjectType::DashOrb:
        case GameObjectType::GravityPortal:
        case GameObjectType::SpeedPortal:
        case GameObjectType::MirrorPortal:
        case GameObjectType::MiniPortal:
        case GameObjectType::DualPortal:
            return { 0.15f, 0.95f, 0.25f, 0.95f }; // Green: interactable

        default:
            return { 0.15f, 0.55f, 1.0f, 0.85f }; // Blue: passable / landable
    }
}

static void drawObjectBorder(cocos2d::CCDrawNode* dn, GameObject* obj) {
    if (!obj || !obj->m_isVisible) return;

    auto rect = obj->getObjectRect();
    if (rect.size.width <= 0.f || rect.size.height <= 0.f) return;

    cocos2d::CCPoint p1 = { rect.getMinX(), rect.getMinY() };
    cocos2d::CCPoint p2 = { rect.getMaxX(), rect.getMinY() };
    cocos2d::CCPoint p3 = { rect.getMaxX(), rect.getMaxY() };
    cocos2d::CCPoint p4 = { rect.getMinX(), rect.getMaxY() };

    auto col = classifyBorderColor(obj);
    float thickness = 1.25f;

    dn->drawSegment(p1, p2, thickness, col);
    dn->drawSegment(p2, p3, thickness, col);
    dn->drawSegment(p3, p4, thickness, col);
    dn->drawSegment(p4, p1, thickness, col);
}

class $modify(MyPlayLayer, PlayLayer) {
    bool init(GJGameLevel* level, bool useReplay, bool dontCreateObjects) {
        if (!PlayLayer::init(level, useReplay, dontCreateObjects)) {
            return false;
        }

        clearAttemptMarkers();

        auto dn = cocos2d::CCDrawNode::create();
        dn->setZOrder(999);
        if (this->m_objectLayer) {
            this->m_objectLayer->addChild(dn, 999);
        } else {
            this->addChild(dn, 999);
        }
        g_state.drawNode = dn;

        return true;
    }

    void resetLevel() {
        PlayLayer::resetLevel();
        clearAttemptMarkers();
    }

    void onQuit() {
        PlayLayer::onQuit();
        clearAttemptMarkers();
        g_state.drawNode = nullptr;
    }

    void recordInputDot(bool isRelease) {
        if (!this->m_player1) return;
        cocos2d::CCPoint worldPos = this->m_player1->getPosition();
        if (this->m_objectLayer) {
            worldPos = this->m_objectLayer->convertToNodeSpace(
                this->m_player1->getParent()->convertToWorldSpace(this->m_player1->getPosition())
            );
        }
        g_state.inputDots.push_back({ worldPos, isRelease });
    }

    void pushButton(int playerButton, bool isPlayer1) {
        PlayLayer::pushButton(playerButton, isPlayer1);
        if (isPlayer1) {
            recordInputDot(false);
        }
    }

    void releaseButton(int playerButton, bool isPlayer1) {
        PlayLayer::releaseButton(playerButton, isPlayer1);
        if (isPlayer1) {
            recordInputDot(true);
        }
    }

    void update(float dt) {
        PlayLayer::update(dt);

        if (!g_state.drawNode || !this->m_player1) return;
        g_state.drawNode->clear();

        // 1. Draw nearby object hitborders (red / blue / green)
        float px = this->m_player1->getPositionX();
        float py = this->m_player1->getPositionY();
        float viewRadius = 900.f;

        if (this->m_objects) {
            CCObject* nodeObj = nullptr;
            CCARRAY_FOREACH(this->m_objects, nodeObj) {
                auto obj = typeinfo_cast<GameObject*>(nodeObj);
                if (!obj) continue;
                if (std::abs(obj->getPositionX() - px) > viewRadius) continue;
                if (std::abs(obj->getPositionY() - py) > viewRadius) continue;
                drawObjectBorder(g_state.drawNode, obj);
            }
        }

        // 2. Update white player trail & draw white player dot
        cocos2d::CCPoint playerPos = this->m_player1->getPosition();
        if (this->m_objectLayer && this->m_player1->getParent()) {
            playerPos = this->m_objectLayer->convertToNodeSpace(
                this->m_player1->getParent()->convertToWorldSpace(playerPos)
            );
        }

        if (g_state.trail.empty() || ccpDistance(g_state.trail.back(), playerPos) > 2.0f) {
            g_state.trail.push_back(playerPos);
            if (g_state.trail.size() > 160) {
                g_state.trail.erase(g_state.trail.begin());
            }
        }

        for (size_t i = 1; i < g_state.trail.size(); ++i) {
            float alpha = static_cast<float>(i) / static_cast<float>(g_state.trail.size());
            g_state.drawNode->drawSegment(
                g_state.trail[i - 1],
                g_state.trail[i],
                2.0f * alpha + 0.5f,
                { 1.0f, 1.0f, 1.0f, alpha * 0.85f }
            );
        }

        // White dot following the player
        g_state.drawNode->drawDot(playerPos, 4.5f, { 1.0f, 1.0f, 1.0f, 1.0f });

        // 3. Draw white dots where clicks and releases occurred
        for (const auto& dot : g_state.inputDots) {
            float radius = dot.isRelease ? 3.5f : 5.0f;
            float alpha = dot.isRelease ? 0.75f : 1.0f;
            g_state.drawNode->drawDot(dot.pos, radius, { 1.0f, 1.0f, 1.0f, alpha });
        }
    }
};
