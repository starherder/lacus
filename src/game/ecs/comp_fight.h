#pragma once

#include "comm_comp.h"


namespace game
{
	using namespace engine;

	enum class SkillType 
	{
		Combat, // 近战(刀枪)
		Projectile, // 远程抛射(弓箭、炮铳、火球术)
		Trap, // 陷阱（地刺、地火、陷阱等有生存周期，会造成伤害）
		Sprint, // 冲刺，对一条线上敌人造成伤害
		Wave, // 龟仙波
		Lightning, // 闪电
		Other, // 其他（天黑、降雨等）
		Invalid,
	};

	enum class SkillTarget 
	{
		Role,
		Pos,
		Range,
		Dir,
		CrossMe,
		AroundMe,
		Other,
	};

	enum class TweenTransform 
	{
		Motion,
		Scale,
		Rotate,
		Other,
	};

	struct CompSkillSpell
	{
		std::string prev_tween = "linear";
		std::string post_tween = "linear";

		TweenTransform trans_type = TweenTransform::Motion;
		float trans_value = 0.0f;

		tweeny::tween<float, float> tween;
	};

	struct CompSkillCD
	{
		int total_ticks = 0;
		int current_tick = 0;
	};

	struct CompProjectileDisplay
	{
		TexTile* texture = nullptr;
		float orient = 0.0f;
		Vec2 offset;
		Color color = Color::White;
	};

	struct CompProjectileCfg
	{
		std::string name;
		float speed = 100.0f;

		std::string texture;
		float texangle = 0.0f;

		std::string tween;

		int count = 1;
		int burst_interval = 100;
		bool multi_target = false;
	};

	struct CompProjectileBurst
	{
		entt::entity source = entt::null;
		entt::entity target = entt::null;
		entt::entity skill = entt::null;

		int remaining_count = 0;
		int interval_ticks = 100;
		int elapsed_ticks = 0;
	};
	
	struct CompTrapCfg
	{
		float range = 1.0f;
		int duration = 5000;
		int period = 1000;

		std::string particle;
		Color color = Color::Red;
		std::string texture;
	};

	struct CompTraps
	{
		int period_ticks = 0;
		int during_ticks = 0;
		std::function<void(int64_t)> onUpdate = nullptr;
	};

	struct CompWaveCfg
	{
		int type = 1;
		int grids = 3;
		int interval = 500;
	};

	struct CompWave
	{
		int wave_ticks = 0;
		int cur_wave = 0;
		std::function<void(int64_t)> onUpdate = nullptr;
	};

	struct CompLightningCfg
	{
		int target_count = 1;
		int attack_times = 1;
		
		int interval = 500;
		
		float displace = 50.0f;
		Color color = {200, 200, 255, 200};
		float thickness = 3.0f;
		int during = 500;
	};

	struct CompLightning
	{
		int atk_ticks = 0;
		int cur_atk = 0;

		std::function<void(int64_t)> onUpdate = nullptr;
	};

	struct CompLightningDisplay
	{
		std::vector<Vec2> data;

		Color color = { 200, 200, 255, 200 };
		float thickness = 3.0f;
		int during = 500;

		// 生成闪电时的源实体与源位置，绘制时按源当前位置平移，让闪电跟随施法者
		entt::entity source = entt::null;
		Vec2 begin = { 0.0f, 0.0f };
	};

	struct CompSprint
	{
		bool running = false;

		float dis = 100.0f;
		float speed = 200.0f;

		std::string particle;
		std::string tween_mode = "linear";
		std::string return_tween_mode = "linear";

		std::set<entt::entity> passed_targets;
		tweeny::tween<float, float> tween;
	};

	struct CompSkillAffect
	{
		// 前摇时间
		int prev_ticks = 0; 
		// 后摇时间
		int post_ticks = 0; 

		// 功能
		// hp:+10,mp:-10,atk:+20%   加减属性
		// buf:+stun,buf:-slow  加减buf
		std::string func;  

		// 目标：对象还是位置等
		SkillTarget target;

		// 目标范围：aoe 范围攻击
		float range;

		// 事件：引起的额外时间
		std::string event;
	};

	struct CompTargetRole 
	{
		entt::entity target;
	};
	
	struct CompTragetPos 
	{
		Vec2 pos;
	};

	enum class SkillState {
		Launching,
		Cooling,
		OK,
	};

	struct CompSkillComm
	{
		SkillType type;

		entt::entity owner;

		SkillState state = SkillState::OK;

		std::string desc;

		float distance = 0.0f;
	};

	// 技能表现特效名，空字符串表示沿用旧的表现逻辑
	struct CompSkillEffects
	{
		std::string cast;       // 施法前摇/后摇
		std::string projectile; // 投射物飞行过程
		std::string hit;        // 命中目标
		std::string death;      // 目标死亡（可选，目前由 DeadSystem 统一播放）
	};


	struct CompBuffComm 
	{
		std::string cfgid;
		entt::entity owner;
		
		// 功能
		// hp:+10,mp:-10,atk:+10%   加减属性
		// buf:+stun,buf:-slow  加减buf
		std::string func;
		std::string active_effect;
		bool disable_move = false;
		bool disable_attack = false;

		int duration = 0; // 持续时间，ms， -1表示永久
		int period = 0;	// 周期（定时触发）

		int64_t period_ticks = 0;
		int64_t during_ticks = 0;

		std::function<void(int64_t)> onUpdate = nullptr;
	};

	// 基础属性
	struct CompBaseProp
	{
		int lv;  // 等级
		int exp; // 经验

		float rep; // 声望

		float str; // 力量
		float cst; // 体质
		float dex; // 敏捷
		float met; // 心智

		// lua funciton to calc lv up attr
		//std::string lvup_function; 

		// lua function to calc fight prop form base prop
		//std::string calc_function;
	};

	// 收买角色所需物资及数量
	struct CompBribe
	{
		std::string item;
		int count = 0;
	};

	// 战斗属性
	struct CompFightProp
	{
		float hp; // 血量
		float hpm; // 最大血量
		float hpr; // 血量成长率

		float atk; // 攻击力
		float def; // 防御力
		float mvs; // 移动速度
		float ats; // 攻击速度
		float atd; // 攻击距离
		float crt; // 暴击率
		float par; // 躲避率
	};

	// 技能列表
	struct CompSkills {
		std::vector<entt::entity> skills;
	};

	// buf列表
	struct CompBuffs {
		std::list<entt::entity> buffs;
	};

	// 物品列表
	struct CompItems {
		std::list<entt::entity> items;
	};

	// 发射
	struct CompShoot
	{
		tweeny::tween<float, float> tween;
	};

	// 战斗飘字
	struct CompFightTextGlyph
	{
		TexTile* texture = nullptr;
		Vec2 size = { 0.0f, 0.0f };
	};

	struct CompFightText
	{
		std::vector<CompFightTextGlyph> glyphs;
		Vec2 glyph_size = { 0.0f, 0.0f };
		float glyph_gap = 0.0f;
		float glyph_scale = 1.0f;
	};


	inline SkillType getSkillType(const std::string& type) 
	{
		if (type == "combat") return SkillType::Combat;
		if (type == "projectile") return SkillType::Projectile;
		if (type == "trap") return SkillType::Trap;
		if (type == "wave") return SkillType::Wave;
		if (type == "sprint") return SkillType::Sprint;
		if (type == "lightning") return SkillType::Lightning;
		if (type == "other") return SkillType::Other;
		LogError("skill type ({}) NOT support", type);
		return SkillType::Other;
	};

	inline SkillTarget getSkillTarget(const std::string& target) 
	{
		if (target == "role")  return SkillTarget::Role;
		if (target == "pos") return SkillTarget::Pos;
		if (target == "range") return SkillTarget::Range;
		if (target == "dir") return SkillTarget::Dir;
		if (target == "cross") return SkillTarget::CrossMe;
		if (target == "around") return SkillTarget::AroundMe;
		if (target == "other") return SkillTarget::Other;
		LogError("skill target ({}) NOT support", target);
		return SkillTarget::Other;
	};

	inline TweenTransform getTransType(const std::string& trans) 
	{
		if (trans == "motion") return TweenTransform::Motion;
		if (trans == "scale") return TweenTransform::Scale;
		if (trans == "rotate") return TweenTransform::Rotate;
		if (trans == "other") return TweenTransform::Other;
		LogError("tween trans ({}) NOT support", trans);
		return TweenTransform::Other;
	};
}
