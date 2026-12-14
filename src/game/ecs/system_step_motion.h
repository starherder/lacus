#pragma once


#include "game/ecs/system_utils.h"

namespace game
{

    class StepMotionSystem : public EcsSystem
    {
    public:
        StepMotionSystem(GameContext& context);
        ~StepMotionSystem() override;

        void update(float delta) override;
        
    private:
        void onEventStepMove(const EvtStepMove& e);

        bool tweenNextGrid(entt::entity entid, const Vec2i& dir);

        // 尝试推动前方的箱子，成功返回 true
        bool tryPushBlock(entt::entity actor, entt::entity block, const Vec2i& blockGrid, const Vec2i& dir);

        Vec2i getNextGrid(const Vec2i& curGrid, const Vec2i& dir);

        void onMotionStop(entt::entity entid);
    };



}