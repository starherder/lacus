#pragma once

#include "engine/config.h"

namespace game
{
	using namespace engine;

	class GameConfig final
	{
	public:
		struct Motion {
			std::string walk = "cubicIn";
			std::string swim = "linear";
		} motion;

		struct FloatText {
			std::string effect = "fx_float_text";
		} float_text;

		struct Display {
			struct RankIcon {
				std::string chief;
				std::string adviser;
			} rank_icon;

			float chess_corner = 5.0f;
			Color chess_dead_ground_color = Color::Light;
			Color chess_dead_border_color = Color::Gray;
			Color chess_dead_font_color = Color::Dark;

			Color ground_color_drag_ok = Color::LightGreen;
			Color border_color_drag_ok = Color::Green;
			Color ground_color_drag_error = Color::LightRed;
			Color border_color_drag_error = Color::Red;

			Color chess_gangster_ground_color = Color::LightGreen;
			Color chess_officer_ground_color = Color::LightRed;
			Color chess_rebel_ground_color = Color::LightYellow;
			Color chess_civil_ground_color = Color::Light;

			Color chess_font_color = Color::Blue;

			Color chess_border_color = Color::Dark;
			float chess_border_size = 2.0f;
		}display;

		struct Selection {
			Color border_color = Color::Yellow;
			Color ground_color = { 255,255,255,128 };
			float border_size = 10.0f;
			int period = 500;
		} selection;

		struct Script {
			std::string entry = "lua/main.lua";
		} script;

		struct Camera {
			float move_speed = 600.0f;    // 镜头跟随移动速度（像素/秒）
		} camera;

		struct Tip {
			int duration = 3000;    // 提示显示时长（毫秒）
		} tip;

		int dying_ticks = 1000;

		struct Pickup {
			int dead_drop_range = 130;
			int pick_range = 30;
			int pick_period = 1000;
		}pickup;

		struct Bubble {
			std::string font_name = "fonts/msyh.ttf";
			int font_size = 16;
			Color bg_color = Color::White;
			Color border_color = Color::Dark;
			Color text_color = Color::Dark;
			int lifetime_ms = 3000;
			int fadeout_ms = 500;
		} bubble;

		struct Scenes {
			std::string start_scene;
		}scenes;

		bool load(const fs::path& filepath);
		
	private:
		JsonConfig _jsonConfig;
	};




}
