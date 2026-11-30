#pragma once

#include "engine/config.h"
#include "game/logic/game_play.h"

namespace game
{
	using namespace engine;

	struct MapConfig
	{
		std::string id;
		std::string name;
		std::string desc;
		std::string icon;
		int level;
		GamePlayType play_type;
		std::string map_path;
		Vec2 ui_pos = {0.0f, 0.0f};
		std::vector<std::string> pre_scenes;
	};
		
	class SceneConfig final
	{
	public:
		SceneConfig() = default;
		~SceneConfig() = default;
		
		SceneConfig(SceneConfig&&) = delete;
		SceneConfig(const SceneConfig&) = delete;
		SceneConfig& operator=(SceneConfig&&) = delete;
		SceneConfig& operator=(const SceneConfig&) = delete;
		
	public:
		bool load(const fs::path& filepath);

		MapConfig* getMapConfig(const std::string& name);

		const std::map<std::string, MapConfig>& getMapConfigs() const { return _mapConfigs; }

	private:
		JsonConfig _jsonConfig;

		std::map<std::string, MapConfig> _mapConfigs;

		static GamePlayType getGamePlayType(const std::string& name);

		static std::vector<std::string> parsePreScenes(const std::string& preScene);
	};

}
