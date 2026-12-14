#include "effect_manager.h"

#include "game/scene/game_context.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <fstream>

namespace game
{
	void EffectManager::init(GameContext& context)
	{
		_context = &context;
	}

	bool EffectManager::load(const fs::path& cfgfile)
	{
		_cfgFile = cfgfile;
		_effects.clear();

		if (!_context)
		{
			LogError("EffectManager::load: context is null.");
			return false;
		}

		std::ifstream indexFile(cfgfile);
		if (!indexFile.is_open())
		{
			LogError("EffectManager::load: open ({}) failed.", cfgfile.string());
			return false;
		}

		// 索引文件格式：[{ "id": "effect_0", "cfg": "config/effect_0.json" }, ...]
		auto index = nJson::parse(indexFile, nullptr, false);
		if (index.is_discarded() || !index.is_array())
		{
			LogError("EffectManager::load: parse ({}) failed.", cfgfile.string());
			return false;
		}

		// 配置格式：
		// 1) 数组里每项直接是一个特效 { "name": "...", "type": "group", "effects": [...] }
		// 2) 索引项 { "id"/"name": "...", "cfg": "config/xxx.json" }，从外部文件加载
		for (auto& item : index)
		{
			if (!item.is_object())
			{
				continue;
			}

			const std::string cfg = item.value("cfg", std::string());
			if (!cfg.empty())
			{
				std::string key = item.value("name", std::string());
				if (key.empty())
				{
					key = item.value("id", std::string());
				}

				if (key.empty())
				{
					continue;
				}

				const auto path = cfgfile.parent_path() / cfg;

				std::ifstream cfgFile(path);
				if (!cfgFile.is_open())
				{
					LogError("EffectManager::load: open ({}) failed.", path.string());
					continue;
				}

				auto config = nJson::parse(cfgFile, nullptr, false);
				if (config.is_discarded())
				{
					LogError("EffectManager::load: parse ({}) failed.", path.string());
					continue;
				}

				_effects[key] = std::move(config);
				continue;
			}

			const std::string name = item.value("name", std::string());
			if (name.empty())
			{
				continue;
			}

			_effects[name] = item;
		}

		return true;
	}

	void EffectManager::reload()
	{
		if (_cfgFile.empty())
		{
			return;
		}

		load(_cfgFile);
	}

	bool EffectManager::createEffectOnEntity(entt::entity ent, const std::string& effect_name, entt::entity target)
	{
		if (!_context)
		{
			return false;
		}

		auto& registry = _context->registry();
		if (ent == entt::null || !registry.valid(ent))
		{
			return false;
		}

		auto it = _effects.find(effect_name);
		if (it == _effects.end())
		{
			LogError("EffectManager: effect ({}) NOT found.", effect_name);
			return false;
		}

		std::string type = it->second.value("type", std::string());
		if (type.empty())
		{
			LogWarn("EffectManager: effect ({}) has no type, use group as fallback.", effect_name);
			type = "group";
		}

		auto effect = createEffectByType(type, ent);
		if (!effect)
		{
			LogError("EffectManager: effect ({}) type ({}) is unknown.", effect_name, type);
			return false;
		}

		effect->setName(effect_name);
		effect->setContext(_context);
		effect->setTarget(target);
		effect->load(it->second);
		effect->start();

		auto& compEffect = registry.get_or_emplace<CompEffect>(ent);

		// 同一实体上已有特效先强制结束，回到初值，避免和新特效互相影响
		for (auto& existing : compEffect.effects)
		{
			if (existing)
			{
				existing->stop();
			}
		}

		compEffect.effects.push_back(std::move(effect));

		return true;
	}

	void EffectManager::removeEffectFromEntity(entt::entity ent, const std::string& effect_name)
	{
		if (!_context || ent == entt::null)
		{
			return;
		}

		auto& registry = _context->registry();
		if (!registry.valid(ent))
		{
			return;
		}

		auto* compEffect = registry.try_get<CompEffect>(ent);
		if (!compEffect)
		{
			return;
		}

		// 强制结束要移除的特效，回滚它们改过的状态
		for (auto& effect : compEffect->effects)
		{
			if (effect && effect->name() == effect_name)
			{
				effect->stop();
			}
		}

		auto it = std::remove_if(compEffect->effects.begin(), compEffect->effects.end(),
			[&effect_name](const std::shared_ptr<IEffect>& effect)
			{
				return !effect || effect->name() == effect_name;
			});
		compEffect->effects.erase(it, compEffect->effects.end());

		if (compEffect->effects.empty())
		{
			registry.remove<CompEffect>(ent);
			registry.remove<CompEffectTint>(ent);
		}
	}

}
