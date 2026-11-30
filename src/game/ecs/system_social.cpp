#include "system_social.h"

#include "game/ecs/comp_fight.h"
#include "game/scene/game_data.h"

namespace game
{
    DeclareEcsSystem(SocialSystem, EcsPriority::Middle);

    SocialSystem::SocialSystem(GameContext& context) : EcsSystem(context)
    {
        _context.dispatcher().sink<EvtBribeRole>().connect<&SocialSystem::onBribeRole>(this);
    }

    SocialSystem::~SocialSystem()
    {
    }

    void SocialSystem::onBribeRole(const EvtBribeRole& e)
    {
        if (!_context.registry().valid(e.actor))
        {
            return;
        }

        auto bribe = _context.registry().try_get<CompBribe>(e.actor);
        auto comm = _context.registry().try_get<CompComm>(e.actor);
        if (!bribe || !comm || comm->type != ObjectType::Npc)
        {
            return;
        }

        if (!_context.gameData().removeBagItem(bribe->item, bribe->count))
        {
            return;
        }

        comm->side = CampSide::Gangster;
        _context.registry().emplace_or_replace<CompAutoPick>(e.actor, CompAutoPick{});
        if (_context.registry().all_of<CompBehavior>(e.actor))
        {
            _context.registry().remove<CompBehavior>(e.actor);
        }
        _context.registry().remove<CompBribe>(e.actor);
    }
}
