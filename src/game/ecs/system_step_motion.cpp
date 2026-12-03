#include "system_step_motion.h"
#include "game/game_config.h"
#include "game/logic/game_play.h"

namespace game
{
    DeclareEcsSystem(StepMotionSystem, EcsPriority::Middle);

    StepMotionSystem::StepMotionSystem(GameContext& context) : EcsSystem(context)
    {
        context.dispatcher().sink<EvtStepMove>().connect<&StepMotionSystem::onEventStepMove>(this);
    }
    
    StepMotionSystem::~StepMotionSystem()
    {
    }

    void StepMotionSystem::update(float delta)
    {
        auto ent_view = _context.registry().view<CompStepMotion>();
        for (auto& ent : ent_view)
        {
            auto pdead = _context.registry().try_get<CompDead>(ent);
            if (pdead)
            {
                continue;
            }

            auto& motion = ent_view.get<CompStepMotion>(ent);
            if (motion.state != MotionState::Moving)
            {
                continue;
            }

            auto delta = _context.frameTicker().deltaMs();
            motion.tween.step(delta);
        }

        // camera follow this entity
        auto cam_view = _context.registry().view<CompCameraFollow, CompTransform>();
        for (auto& ent : cam_view)
        {
            const auto& compCamera = _context.registry().get<CompCameraFollow>(ent);
            const auto& compTrans = _context.registry().get<CompTransform>(ent);

            Vec2 objPos = compTrans.position;
            Vec2 camPos = _context.camera().getPos();
            Vec2 camSize = _context.camera().getSize();

            camPos.x = (compCamera.dir.x != 0) ? objPos.x - camSize.x/2 : camPos.x;
            camPos.y = (compCamera.dir.y != 0) ? objPos.y - camSize.y/2 : camPos.y;
            
            _context.camera().setPos(camPos);
        }

        _context.gamePlay().onMotionUpdate();
    }

    void StepMotionSystem::onEventStepMove(const EvtStepMove& e)
    {
		if (SystemUtils::isMoveDisabled(_context, e.actor))
		{
			onMotionStop(e.actor);
			return;
		}

        auto pMotion = _context.registry().try_get<CompStepMotion>(e.actor);
        if (!pMotion)
        {
            _context.registry().emplace<CompStepMotion>(e.actor, CompStepMotion{});
        }

        auto& motion = _context.registry().get<CompStepMotion>(e.actor);
        if (motion.state != MotionState::Resting)
        {
            return;
        }

        motion.state = MotionState::Moving;
        tweenNextGrid(e.actor, e.dir);
    }

    Vec2i StepMotionSystem::getNextGrid(const Vec2i& curGrid, const Vec2i& dir)
    {
        return curGrid + dir;
    }

    bool StepMotionSystem::tweenNextGrid(entt::entity entid, const Vec2i& dir)
    {
        auto& move = _context.registry().get<CompMoveCfg>(entid);
        auto& motion = _context.registry().get<CompStepMotion>(entid);
        auto& transform = _context.registry().get<CompTransform>(entid);

        const auto& curPos = transform.position;
        const auto& curGrid = _context.scene().getGridFromPos(curPos);
        const auto& nextGrid = getNextGrid(curGrid, dir);
        const auto& nextPos = _context.scene().getGridCenterPos(nextGrid);

        auto curType = _context.scene().getGridWalkType(curGrid);
        auto nextType = _context.scene().getGridWalkType(nextGrid);
        if (nextType == (int)tilemap::WalkType::Collision)
        {
            onMotionStop(entid);
			return false;
        }

        float moveSpeed = move.speed;
        std::string tweenMode = _context.gameConfig().motion.walk;

        if (curType == (int)tilemap::WalkType::Swim
            && nextType == (int)tilemap::WalkType::Swim)
        {
            moveSpeed = move.swim_speed;
            tweenMode = _context.gameConfig().motion.swim;
        }

        int ticks = static_cast<int>((glm::distance(curPos, nextPos) / moveSpeed) * 1000.0f);
        motion.tween = tweeny::from(curPos.x, curPos.y)
            .to(nextPos.x, nextPos.y)
            .during(ticks)
            .via(tweenMode.c_str())
            .onStep([entid, this, curGrid, nextGrid, nextPos](auto& t, float x, float y)
        {
            if (t.isFinished()) 
            {
                _context.scene().setObjectPos(entid, nextPos);

                EvtRoleCrossGrid e;
                e.actor = entid;
                e.lst_grid = curGrid;
                e.cur_grid = nextGrid;
                _context.dispatcher().trigger(e);

                onMotionStop(entid);
                return true;
            }

            _context.scene().setObjectPos(entid, { x, y });
            return false;
        });

        return true;
    }

    void StepMotionSystem::onMotionStop(entt::entity entid)
    {
        if (!_context.registry().valid(entid))
        {
            return;
        }
        
        auto pmotion = _context.registry().try_get<CompStepMotion>(entid);
        if (pmotion)
        {
            pmotion->state = MotionState::Resting;
        }

        _context.gamePlay().onMotionFinish(entid);
    }

}
