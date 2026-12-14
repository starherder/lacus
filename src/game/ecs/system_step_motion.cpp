#include "system_step_motion.h"
#include "game/ecs/comp_fight.h"

#include "utility/translator.h"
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
            
            _context.camera().MoveTo(camPos);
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

        // 目标位置按格宽步进，多格对象也能整体移动一格
        const auto tile = _context.scene().tileSize();
        const Vec2 nextPos = curPos + Vec2{ (float)dir.x * tile.x, (float)dir.y * tile.y };

        auto curType = _context.scene().getGridWalkType(curGrid);
        auto nextType = _context.scene().getGridWalkType(nextGrid);

        // 移动后会进入的格子：按对象尺寸计算，多格对象会检查整片前沿
        const auto enterGrids = _context.scene().getObjectMoveEnterGrids(transform, dir);

        const bool isBlock = _context.registry().any_of<CompBlock>(entid);

        for (const auto& grid : enterGrids)
        {
            if (_context.scene().getGridWalkType(grid) == (int)tilemap::WalkType::Collision)
            {
                onMotionStop(entid);
                return false;
            }

            if (isBlock)
            {
                // 箱子被推动时，前方不能有其它实体（角色/物品/箱子）
                if (_context.scene().hasObjectInGrid(grid, ObjectType::All))
                {
                    onMotionStop(entid);
                    return false;
                }
            }
            else
            {
                // 前方格子有箱子：满足条件才能推动，否则停下（箱子本身不连锁推箱子）
                auto block = _context.scene().getOneObjectInGrid(grid, ObjectType::Block);
                if (block != entt::null && !tryPushBlock(entid, block, grid, dir))
                {
                    onMotionStop(entid);
                    return false;
                }
            }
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
            .onStep([entid, this, curGrid, nextGrid, nextPos, isBlock](auto& t, float x, float y)
        {
            if (t.isFinished()) 
            {
                _context.scene().setObjectPos(entid, nextPos);

                if (isBlock)
                {
                    // 箱子移动完成：不触发穿格事件，也不走 gameplay 的移动结束回调
                    if (auto* pMotion = _context.registry().try_get<CompStepMotion>(entid))
                    {
                        pMotion->state = MotionState::Resting;
                    }
                    return true;
                }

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

    bool StepMotionSystem::tryPushBlock(entt::entity actor, entt::entity block, const Vec2i& blockGrid, const Vec2i& dir)
    {
        auto* pBlock = _context.registry().try_get<CompBlock>(block);
        if (!pBlock)
        {
            return false;
        }

        // 推不动时向系统提示发消息
        auto notifyTip = [this](const char* key)
        {
            EvtSystemTip e;
            e.tip = Trans(key);
            _context.dispatcher().trigger(e);
        };

        // 箱子正在移动时不能再推
        if (auto* pMotion = _context.registry().try_get<CompStepMotion>(block);
            pMotion && pMotion->state == MotionState::Moving)
        {
            notifyTip("tip_blocked");
            return false;
        }

        // 推动方向：某分量为 0 表示该轴正负方向都可以推动，非 0 表示只允许该方向
        if (dir.x != 0 && pBlock->push_dir.x != 0 && pBlock->push_dir.x != dir.x)
        {
            notifyTip("tip_cannot_push_dir");
            return false;
        }

        if (dir.y != 0 && pBlock->push_dir.y != 0 && pBlock->push_dir.y != dir.y)
        {
            notifyTip("tip_cannot_push_dir");
            return false;
        }

        // 推动角色条件
        if (!pBlock->push_role.empty())
        {
            auto* nameId = _context.registry().try_get<CompNameId>(actor);
            if (!nameId || nameId->cfg_id != pBlock->push_role)
            {
                notifyTip("tip_role_cannot_push");
                return false;
            }
        }

        if (pBlock->push_profession >= 0)
        {
            auto* comm = _context.registry().try_get<CompComm>(actor);
            if (!comm || (int)comm->profession != pBlock->push_profession)
            {
                notifyTip("tip_role_cannot_push");
                return false;
            }
        }

        if (pBlock->push_level > 0)
        {
            auto* baseProp = _context.registry().try_get<CompBaseProp>(actor);
            if (!baseProp || baseProp->lv < pBlock->push_level)
            {
                notifyTip("tip_need_level");
                return false;
            }
        }

        // 箱子后方被挡住则不能推
        const Vec2i dstGrid = blockGrid + dir;
        if (_context.scene().getGridWalkType(dstGrid) == (int)tilemap::WalkType::Collision)
        {
            //notifyTip("tip_blocked");
            return false;
        }

        if (_context.scene().hasObjectInGrid(dstGrid, ObjectType::All))
        {
            //notifyTip("tip_blocked");
            return false;
        }

        // 通过移动模块把箱子推到下一格（动画与碰撞由 StepMotion 处理）
        EvtStepMove step;
        step.actor = block;
        step.dir = dir;
        step.grid = 1;
        _context.dispatcher().trigger(step);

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
