#include "effect_manager.h"

#include "game/scene/game_context.h"

#include <nlohmann/json.hpp>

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
		// 1) 数组里每项直接是一个特效 { "name": "...", "sub_0": {...}, ... }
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

		// 根节点只负责组合，具体行为由 fromJson 创建的子特效完成
		auto effect = std::make_unique<IEffect>(ent);
		effect->setContext(_context);
		effect->setTarget(target);
		effect->fromJson(it->second);

		auto& compEffect = registry.emplace_or_replace<CompEffect>(ent);
		compEffect.name = effect_name;
		compEffect.effect = std::move(effect);

		return true;
	}

}
