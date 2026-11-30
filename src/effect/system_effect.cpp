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

			auto it = std::remove_if(compEffect.effects.begin(), compEffect.effects.end(),
				[](const EffectInstance& instance)
				{
					return !instance.effect || instance.effect->done();
				});
			compEffect.effects.erase(it, compEffect.effects.end());

			if (compEffect.effects.empty())
			{
				finished.push_back(ent);
			}
		}

		for (auto ent : finished)
		{
			// 特效结束后移除颜色/透明度覆盖，恢复实体原本的渲染
			_context.registry().remove<CompEffect>(ent);
			_context.registry().remove<CompEffectTint>(ent);
		}
	}

}
