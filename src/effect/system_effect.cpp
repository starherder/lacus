#include "system_effect.h"

#include "effect_manager.h"
#include "game/ecs/system_utils.h"

#include <algorithm>
#include <vector>

namespace game
{
	DeclareEcsSystem(EffectSystem, EcsPriority::Middle);

	EffectSystem::EffectSystem(GameContext& context) : EcsSystem(context)
	{
		EffectManager::inst().init(_context);
		EffectManager::inst().load(_context.resPath() / "effect/effects.json");

		_context.dispatcher().sink<EvtCreateEffect>().connect<&EffectSystem::onCreateEffect>(this);
		_context.dispatcher().sink<EvtRemoveEffect>().connect<&EffectSystem::onRemoveEffect>(this);
	}

	void EffectSystem::onCreateEffect(const EvtCreateEffect& e)
	{
		EffectManager::inst().createEffectOnEntity(e.actor, e.name, e.target);
	}

	void EffectSystem::onRemoveEffect(const EvtRemoveEffect& e)
	{
		EffectManager::inst().removeEffectFromEntity(e.actor, e.name);
	}

	void EffectSystem::update(float delta)
	{
		auto view = _context.registry().view<CompEffect>();

		std::vector<entt::entity> finished;
		std::vector<entt::entity> destroyOwners;
		for (auto ent : view)
		{
			auto& compEffect = view.get<CompEffect>(ent);

			if (compEffect.effects.empty())
			{
				finished.push_back(ent);
				continue;
			}

			for (auto& instance : compEffect.effects)
			{
				if (instance.effect)
				{
					instance.effect->update(delta);
				}
			}

			bool destroyOwner = false;
			auto it = std::remove_if(compEffect.effects.begin(), compEffect.effects.end(),
				[&destroyOwner](const EffectInstance& instance)
				{
					if (!instance.effect)
					{
						return true;
					}

					if (!instance.effect->done())
					{
						return false;
					}

					destroyOwner = destroyOwner || instance.effect->destroyOwnerOnFinish();
					return true;
				});
			compEffect.effects.erase(it, compEffect.effects.end());

			if (destroyOwner)
			{
				destroyOwners.push_back(ent);
				continue;
			}

			if (compEffect.effects.empty())
			{
				finished.push_back(ent);
			}
		}

		for (auto ent : destroyOwners)
		{
			if (_context.registry().valid(ent))
			{
				_context.scene().destroyObject(ent);
			}
		}

		for (auto ent : finished)
		{
			if (!_context.registry().valid(ent))
			{
				continue;
			}

			// 特效结束后移除颜色/透明度覆盖，恢复实体原本的渲染
			_context.registry().remove<CompEffect>(ent);
			_context.registry().remove<CompEffectTint>(ent);
		}
	}

}
