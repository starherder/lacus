#include "system_buff.h"



namespace game
{
	DeclareEcsSystem(BuffSystem, EcsPriority::Middle);

	BuffSystem::BuffSystem(GameContext& context) : EcsSystem(context)
	{
		_context.dispatcher().sink<EvtAddBuff>().connect<&BuffSystem::onAddBuffToObject>(this);
		_context.dispatcher().sink<EvtRemoveBuff>().connect<&BuffSystem::onRemoveBuffFromObject>(this);
	}

	BuffSystem::~BuffSystem()
	{
	}

	void BuffSystem::update(float delta)
	{
		auto views = _context.registry().view<CompTransform, CompBuffComm, CompDisplay>();
		for(auto& buff : views)
		{
			auto& trans = views.get<CompTransform>(buff);
			auto& bufCom = views.get<CompBuffComm>(buff);
			auto& display = views.get<CompDisplay>(buff);

			if(!_context.registry().valid(bufCom.owner))
			{
				removeBuffEffect(bufCom.owner, buff);
				_context.scene().destroyObject(buff);
				continue;
			}
		
			// TODO: multi buff, arrange the pos
			auto& ownerTrans = _context.registry().get<CompTransform>(bufCom.owner);
			trans.position = ownerTrans.position + Vec2{ownerTrans.size.x/2, -ownerTrans.size.y/2} + trans.size/2.0f;

			bufCom.onUpdate(_context.applicaton().frameTicker().deltaMs());
		}

		//-----------------------------------------------------------------------------

		auto buffsview = _context.registry().view<CompBuffs>();
		for(auto& ent : buffsview)
		{
			auto& buffs = buffsview.get<CompBuffs>(ent).buffs;

			for (auto it = buffs.begin(); it != buffs.end(); )
			{
				auto& buff = *it;
				if (!_context.registry().valid(buff))
				{
					it = buffs.erase(it);
					continue;
				}
				it++;
			}
		}
	}


	void BuffSystem::onAddBuffToObject(const EvtAddBuff& e)
	{
		auto buff = _context.objectManager().createBuff(e.target, e.cfgid);
		if(!_context.registry().valid(buff))
		{
			//LogError("add buff ({}) failed.", e.cfgid);
			return;
		}

		auto pbuffs = _context.registry().try_get<CompBuffs>(e.target);
		if(!pbuffs)
		{
			//LogError("object ({}) can NOT hold buffs.", (uint32_t)e.target);
			return;
		}

		pbuffs->buffs.push_back(buff);

		auto& buffComm = _context.registry().get<CompBuffComm>(buff);
		if (!buffComm.active_effect.empty())
		{
			_context.dispatcher().trigger(EvtCreateEffect{ buffComm.active_effect, e.target, e.source });
		}

		buffComm.onUpdate = [this, e, buff](int64_t ticks) {
			if (!_context.registry().valid(buff))
			{
				return;
			}

			auto& buffComm = _context.registry().get<CompBuffComm>(buff);
			if(buffComm.duration > 0 )
			{
				buffComm.during_ticks += ticks;
				if(buffComm.during_ticks > buffComm.duration)
				{
					removeBuffEffect(e.target, buff);
					_context.scene().destroyObject(buff);
					return;
				}
			}

			if (buffComm.period > 0)
			{
				buffComm.period_ticks += ticks;
				if(buffComm.period_ticks > buffComm.period)
				{
					onPeriodExec(e.target, buff, e.source);

					buffComm.period_ticks = 0;
				}
			}
		};
	}

	void BuffSystem::onRemoveBuffFromObject(const EvtRemoveBuff& e)
	{
		auto pbuffs = _context.registry().try_get<CompBuffs>(e.target);
		if (!pbuffs)
		{
			LogError("object ({}) can NOT hold buffs.", (uint32_t)e.target);
			return;
		}

		auto& buffs = pbuffs->buffs;
		for(auto it=buffs.begin(); it!=buffs.end(); )
		{
			auto& buff = *it;
			if(_context.registry().valid(buff))
			{
				auto& bufComm = _context.registry().get<CompBuffComm>(buff);
				if(bufComm.cfgid == e.cfgid)
				{
					removeBuffEffect(e.target, buff);
					_context.scene().destroyObject(buff);
					it = buffs.erase(it);
					continue;
				}
			}

			it++;
		}
	}

	void BuffSystem::onPeriodExec(entt::entity target, entt::entity buff, entt::entity source)
	{
		auto& buffComm = _context.registry().get<CompBuffComm>(buff);
		//LogInfo("buff({}) period exec : {}", buffComm.cfgid, buffComm.func);

		EvtExecPropFuncs func;
		func.source = source;
		func.target = target;
		func.funcs = buffComm.func;
		_context.dispatcher().trigger(func);
	}

	void BuffSystem::removeBuffEffect(entt::entity target, entt::entity buff)
	{
		if (!_context.registry().valid(buff))
		{
			return;
		}

		auto& buffComm = _context.registry().get<CompBuffComm>(buff);
		if (buffComm.active_effect.empty())
		{
			return;
		}

		if (_context.registry().valid(target))
		{
			_context.dispatcher().trigger(EvtRemoveEffect{ buffComm.active_effect, target });
		}
	}

}
