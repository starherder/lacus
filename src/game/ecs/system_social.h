#pragma once

#include "system_utils.h"

namespace game
{
    class SocialSystem : public EcsSystem
    {
    public:
        SocialSystem(GameContext& context);
        ~SocialSystem();

    private:
        void onBribeRole(const EvtBribeRole& e);
    };
}
