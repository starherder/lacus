#pragma once

#include "comp_effect.h"

#include "utility/i_singleton.h"

#include <nlohmann/json.hpp>

#include <map>

namespace game
{
	using namespace engine;

	class GameContext;

	/*
		读取特效的配置文件json，并提供创建特效的接口
	*/
	class EffectManager : public utility::ISingleton<EffectManager>
	{
	public:
		EffectManager() = default;
		~EffectManager() = default;

		EffectManager(EffectManager&&) = delete;
		EffectManager(const EffectManager&) = delete;

		void init(GameContext& context);

		bool load(const fs::path& cfgfile);
		void reload();

		bool createEffectOnEntity(entt::entity ent, const std::string& effect_name, entt::entity target = entt::null);
		void removeEffectFromEntity(entt::entity ent, const std::string& effect_name);

		// 所有已加载的特效配置，调试界面用来列特效
		const std::map<std::string, nJson>& effects() const { return _effects; }

	private:
		GameContext* _context = nullptr;

		fs::path _cfgFile;

		// effect id -> 配置
		std::map<std::string, nJson> _effects;
	};

}
