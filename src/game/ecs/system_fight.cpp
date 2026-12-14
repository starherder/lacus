#include "system_fight.h"

#include "game/logic/game_play.h"
#include "utility/random.h"

#include <algorithm>
#include <cmath>
#include <vector>


namespace game
{
    namespace
    {
        float calcAABBDistance(const Rect& a, const Rect& b)
        {
            float dx = std::max({ b.x - (a.x + a.w), a.x - (b.x + b.w), 0.0f });
            float dy = std::max({ b.y - (a.y + a.h), a.y - (b.y + b.h), 0.0f });
            return std::sqrt(dx * dx + dy * dy);
        }

        struct FightSkillCandidate
        {
            entt::entity skill = entt::null;
            entt::entity target = entt::null;
        };
    }

    DeclareEcsSystem(FightSystem, EcsPriority::Middle);

    FightSystem::FightSystem(GameContext& context) : EcsSystem(context)
    {
        _context.dispatcher().sink<EvtRoleOnAttack>().connect<&FightSystem::onRoleUnderAttack>(this);
        _context.dispatcher().sink<EvtExecPropFuncs>().connect<&FightSystem::applyAllFuncs>(this);

        _context.dispatcher().sink<EvtRoleAutoAttack>().connect<&FightSystem::onRoleAutoAttack>(this);
    }

    FightSystem::~FightSystem()
    {
    }

    void FightSystem::update(float delta)
    {
    }

    void FightSystem::onRoleAutoAttack(const EvtRoleAutoAttack& e)
    {
        autoFight(e.actor);
    }
    
    void FightSystem::onRoleUnderAttack(const EvtRoleOnAttack& e)
    {
        auto compName = _context.registry().get<CompNameId>(e.skill);
        auto compAffect = _context.registry().get<CompSkillAffect>(e.skill);
        
        EvtExecPropFuncs func;
        func.source = e.source;
        func.target = e.target;
        func.funcs = compAffect.func;
        _context.dispatcher().trigger(func);
    }

    void FightSystem::applyAllFuncs(const EvtExecPropFuncs& e)
    {
        auto funcs = SystemUtils::parseFightFunc(e.funcs);
        if (!funcs)
        {
            LogError("parse func config({}) error.", e.funcs);
            return;
        }

        for (auto& fac : funcs.value())
        {
            applyFuncToTarget(fac, e.source, e.target);
        }
    }

    void FightSystem::applyFuncToTarget(SystemUtils::FuncFactor fac, entt::entity source, entt::entity target)
    {
        if (!_context.registry().valid(target)) 
        {
            LogError("applyFuncToTarget: target ({}) NOT valid", (uint32_t)target);
            return;
        }

        //auto& compBase = _context.registry().get<CompBaseProp>(target);
        auto& targetFight = _context.registry().get<CompFightProp>(target);

        if (fac.key == "buf")
        {
            if (fac.operate == SystemUtils::FuncOperate::Plus)
            {
                addBuf(source, target, fac.sval);
            }
            else {
                removeBuf(target, fac.sval);
            }
            return;
        }

        if (fac.key == "hp")
        {
            if (fac.fval == 0.0f) 
            {
                auto& sourceFight = _context.registry().get<CompFightProp>(source);
                fac.fval = sourceFight.atk;
            }
            else
            {
                if (fac.unit == SystemUtils::FuncUnitType::Multi) 
                {
                    auto& sourceFight = _context.registry().get<CompFightProp>(source);
                    fac.fval *= sourceFight.atk;
                }
                else if (fac.unit == SystemUtils::FuncUnitType::Percent) 
                {
                    fac.fval /= 100.0f;
                    fac.fval *= targetFight.hpm;
                }
                else 
                {
                    fac.fval = fac.fval;
                }
            }
            
            if (fac.operate == SystemUtils::FuncOperate::Minus) 
            {
                fac.fval *= -1;
            }

            fac.fval = calcHpDamage(targetFight, fac.fval);

            addHpToTarget(target, fac.fval, source);
        }
    }

    float FightSystem::calcHpDamage(CompFightProp props, float hp)
    {
        if(hp < 0.0f)
        {
            // TODO: �˺���ʽ
            return  hp;
        } 

        return hp;
    }

    void FightSystem::addHpToTarget(entt::entity target, float hp, entt::entity source)
    {
        auto& targetTrans = _context.registry().get<CompTransform>(target);
        auto& targetFight = _context.registry().get<CompFightProp>(target);

        float hp_old = targetFight.hp;

        targetFight.hp += hp;
        targetFight.hp = std::clamp(targetFight.hp, 0.0f, targetFight.hpm);

        float dif_hp = targetFight.hp - hp_old;
        if(dif_hp !=0 )
        {
            showHpFloatingTip(target, dif_hp);
        }

        auto pdead = _context.registry().try_get<CompDead>(target);
        if(targetFight.hp <= 0.0f && pdead == nullptr) 
        {
            _context.dispatcher().trigger(EvtEnemyKilled{ source, target });

            _context.registry().emplace_or_replace<CompDead>(target, CompDead{source, 0});
        }

        _context.dispatcher().trigger(EvtRolHpAlter{ target, hp });
    }

    void FightSystem::addBuf(entt::entity source, entt::entity target, const std::string& buf)
    {
        //LogInfo("target({}) add buff {}", (uint32_t)target, buf);

        EvtAddBuff buff;
        buff.source = source;
        buff.target = target;
        buff.cfgid = buf;
        _context.dispatcher().trigger(buff);
    }

    void FightSystem::removeBuf(entt::entity target, const std::string& buf)
    {
        //LogInfo("target({}) remove buff {}", (uint32_t)target, buf);

        EvtRemoveBuff buff;
        buff.target = target;
        buff.cfgid = buf;
        _context.dispatcher().trigger(buff);
    }

    void FightSystem::showHpFloatingTip(entt::entity target, float hp)
    {
        EvtShowFloatText ft;
        ft.actor = target;
        ft.type = FloatTextType::HP;
        ft.val = (int)hp;
        _context.dispatcher().trigger(ft);
    }

    void FightSystem::fightFinish(entt::entity actor)
    {
        _context.gamePlay().onFightFinish(actor);
    }

    void FightSystem::autoFight(entt::entity actor)
    {
        if (!_context.registry().valid(actor))
        {
            return;
        }

        if (SystemUtils::isAttackDisabled(_context, actor))
        {
            fightFinish(actor);
            return;
        }
        
        auto& trans = _context.registry().get<CompTransform>(actor);
        auto& rolePos = trans.position;
        auto actorRect = _context.scene().getGridAlignedAABB(trans);
        float actorQueryRadius = std::sqrt(actorRect.w * actorRect.w + actorRect.h * actorRect.h) / 2.0f;

        auto pComm = _context.registry().try_get<CompComm>(actor);
        if (!pComm)
        {
            LogError("role {} No CompComm found.", actor);
            return;
        }

        auto compSkills = _context.registry().try_get<CompSkills>(actor);
        if (!compSkills)
        {
            LogError("role {} No CompSkills found.", actor);
            return;
        }

        std::vector<FightSkillCandidate> candidates;
        for (auto& skill_id : compSkills->skills)
        {
            if (!_context.registry().valid(skill_id))
            {
                continue;
            }

            auto& compSkill = _context.registry().get<CompSkillComm>(skill_id);
            if (compSkill.type == SkillType::Invalid || compSkill.state != SkillState::OK)
            {
                continue;
            }

            const auto& objects = _context.scene().getObjectsInCircle(rolePos, actorQueryRadius + compSkill.distance);
            for (auto& [dis, target] : objects)
            {
                if (_context.registry().valid(target) == false || target == actor)
                {
                    continue;
                }

                auto pdead = _context.registry().try_get<CompDead>(target);
                if (pdead)
                {
                    continue;
                }

                auto targetTrans = _context.registry().try_get<CompTransform>(target);
                if (!targetTrans)
                {
                    continue;
                }

                auto targetRect = _context.scene().getGridAlignedAABB(*targetTrans);
                if (calcAABBDistance(actorRect, targetRect) > compSkill.distance)
                {
                    continue;
                }

                auto pCompComm = _context.registry().try_get<CompComm>(target);
                if (pCompComm && pCompComm->type == ObjectType::Role && pCompComm->side != pComm->side)
                {
                    candidates.push_back({ skill_id, target });
                    break;
                }
            }
        }

        if (!candidates.empty())
        {
            auto& candidate = candidates[utility::random(0, (int)candidates.size() - 1)];
            auto& compName = _context.registry().get<CompNameId>(candidate.skill);

            _context.dispatcher().trigger(EvtMotionSwitchState{ actor, MotionState::Paused });
            _context.dispatcher().trigger(EvtCastSkillToObject{ actor, candidate.target, candidate.skill });

            LogInfo("autoFight: {} cast skill {}({}) to {}", actor, compName.name, candidate.skill, candidate.target);
        }

        //if (!enemyFound)
        {
            fightFinish(actor);
        }

    }
}
