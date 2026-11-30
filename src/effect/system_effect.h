#pragma once

#include "comp_effect.h"
#include "game/ecs/comm_system.h"
#include "game/ecs/comm_event.h"

namespace game {

    // 驱动实体上的特效：收到 EvtCreateEffect 时创建，每帧 update，结束后清理
    class EffectSystem : public EcsSystem
    {
    public:
        EffectSystem(GameContext& context);
        ~EffectSystem() = default;

        void update(float delta) override;

    private:
        void onCreateEffect(const EvtCreateEffect& e);
        void onRemoveEffect(const EvtRemoveEffect& e);
    };

}
