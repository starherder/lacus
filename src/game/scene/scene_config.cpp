#include "scene_config.h"

#include "engine/wrapper.h"
#include "nlohmann/json.hpp"
#include "utility/string_util.h"
#include "utility/translator.h"

namespace game
{
	MapConfig* SceneConfig::getMapConfig(const std::string& name)
	{
		auto it = _mapConfigs.find(name);
		if (it != _mapConfigs.end())
		{
			return &it->second;
		}
		return nullptr;
	}

	bool SceneConfig::load(const fs::path& filepath)
	{
		bool res = _jsonConfig.load(filepath);
		if (!res) {
			LogError("GameConfig:load {} failed.", filepath.string());
			return false;
		}

		auto& json = _jsonConfig.getJson();
		//dying_ticks = json.value("dying_ticks", 1000);

		if (!json.is_array())
		{
			LogError("GameConfig:load {} failed, not array.", filepath.string());
			return false;
		}

		for (auto& item : json)
		{
			MapConfig config;
			config.id = item.value("id", "");
			config.name = Trans(item.value("name", ""));
			config.desc = Trans(item.value("desc", ""));
			config.icon = item.value("icon", "");
			config.level = item.value("level", 1);
			config.play_type = getGamePlayType(item.value("play_type", ""));
			config.map_path = item.value("map_path", "");
			config.ui_pos = ToVec2(item.value("ui_pos", ""));
			config.pre_scenes = parsePreScenes(item.value("pre_scene", ""));

			_mapConfigs.insert({config.id, config});
		}
		return true;
	}

	GamePlayType SceneConfig::getGamePlayType(const std::string& name)
	{
		if (name == "TileBattle") return GamePlayType::GamePlay_TileBattle;
		else if (name == "AutoChess") return GamePlayType::GamePlay_AutoChess;
		return GamePlayType::GamePlay_TileBattle;
	}

	std::vector<std::string> SceneConfig::parsePreScenes(const std::string& preScene)
	{
		std::vector<std::string> result;
		for (auto item : utility::StringUtil::split(preScene, ','))
		{
			auto begin = item.find_first_not_of(" \t\r\n");
			if (begin == std::string::npos)
			{
				continue;
			}

			auto end = item.find_last_not_of(" \t\r\n");
			result.push_back(item.substr(begin, end - begin + 1));
		}

		return result;
	}

}
