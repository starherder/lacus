#include "system_effect.h"

#include "effect_manager.h"
#include "game/ecs/system_utils.h"

#include <vector>

namespace game
{
	DeclareEcsSystem(EffectSystem, EcsPriority::Middle);

	EffectSystem::EffectSystem(GameContext& context) : EcsSystem(context)
	{
		EffectManager::inst().init(_context);
		EffectManager::inst().load(_context.resPath() / "effect/effects.json");

		_context.dispatcher().sink<EvtCreateEffect>().connect<&EffectSystem::onCreateEffect>(this);
	}

	void EffectSystem::onCreateEffect(const EvtCreateEffect& e)
	{
		EffectManager::inst().createEffectOnEntity(e.actor, e.name, e.target);
	}

	void EffectSystem::update(float delta)
	{
		auto view = _context.registry().view<CompEffect>();

		std::vector<entt::entity> finished;
		for (auto ent : view)
		{
			auto& compEffect = view.get<CompEffect>(ent);

			if (!compEffect.effect)
			{
				finished.push_back(ent);
				continue;
			}

			compEffect.effect->update(delta);

			if (compEffect.effect->done())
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
