#include "system_social.h"

#include "game/ecs/comp_fight.h"
#include "game/scene/game_data.h"
#include "game/scene/save_manager.h"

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
        if (!bribe || !comm || comm->type != ObjectType::Role)
        {
            return;
        }

        if (comm->side == CampSide::Gangster)
        {
            _context.registry().remove<CompBribe>(e.actor);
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

        auto nameId = _context.registry().try_get<CompNameId>(e.actor);
        if (nameId && !nameId->cfg_id.empty() && !_context.gameData().isCardUnlocked(nameId->cfg_id))
        {
            _context.gameData().unlockCard(nameId->cfg_id);
            SaveManager::inst().saveGameData(_context.resPath() / "save/game_data.json", _context.gameData());
        }

        _context.registry().remove<CompBribe>(e.actor);
    }
}
