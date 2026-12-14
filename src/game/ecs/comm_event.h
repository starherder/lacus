#pragma once

#include "game/scene/game_context.h"
#include "game/ecs/comp_fight.h"

#include <memory>
#include <set>


namespace game 
{
	struct EvtStepMove {
		entt::entity actor;
		Vec2i dir;
		uint8_t grid;
	};

	struct EvtRoleStopMotion {
		entt::entity actor;
	};

	struct EvtRoleDead {
		entt::entity actor;
		entt::entity killer;
		std::string event;
	};

	struct EvtRoleDestroyed {
		entt::entity actor;
	};

	struct EvtRolePropAlter {
		entt::entity actor;
		bool reset_hp = false;
	};

	struct EvtRoleLevelAlter {
		entt::entity actor;
		int level = 0;
	};

	struct EvtEnemyKilled {
		entt::entity actor;
		entt::entity enemy;
	};

	struct EvtRolHpAlter {
		entt::entity actor;
		float diff = 0;
	};

	struct EvtMoveToGrid {
		entt::entity actor;
		Vec2i dest;
		bool findPath = false;
	};

	struct EvtMotionStop {
		entt::entity actor;
	};

	struct EvtMotionSwitchState {
		entt::entity actor;
		MotionState new_state;
	};

	struct EvtRoleCrossGrid {
		entt::entity actor;
		Vec2i lst_grid;
		Vec2i cur_grid;
	};

	struct EvtRoleEnterTriggerArea {
		entt::entity actor;
		entt::entity trigger;
		Vec2i lst_grid;
		Vec2i cur_grid;
	};

	struct EvtRoleLeaveTriggerArea {
		entt::entity actor;
		entt::entity trigger;
		Vec2i lst_grid;
		Vec2i cur_grid;
	};

	struct EvtExecTriggerEvent {
		entt::entity actor;
		entt::entity trigger;
		std::string event;
	};

	struct EvtRolePickItemStart {
		entt::entity actor;
		entt::entity item;
	};

	struct EvtRolePickItemFinish {
		entt::entity actor;
		entt::entity item;
	};

	struct EvtObjectSelection {
		entt::entity object;
	};
	struct EvtObjectUnselect {
		entt::entity object;
	};

	struct EvtCastSkillToObject {
		entt::entity source;
		entt::entity target;
		entt::entity skill;
	};

	struct EvtCastSkillOver {
		entt::entity source;
		entt::entity skill;
		bool success = false;
	};

	struct EvtCastSkillToPos {
		entt::entity source;
		Vec2 targetPos;
		entt::entity skill;
	};

	struct EvtAddBuff {
		entt::entity source;
		entt::entity target;
		std::string cfgid;
	};

	struct EvtRemoveBuff {
		entt::entity target;
		std::string cfgid;
	};

	struct EvtRoleAutoAttack {
		entt::entity actor;
	};
	
	struct EvtRoleOnAttack {
		entt::entity source;
		entt::entity target;
		entt::entity skill;
	};

	struct EvtRoleOnDrop {
		entt::entity actor;
		Vec2 pos;
	};

	struct EvtBribeRole {
		entt::entity actor;
	};

	struct EvtSkillHitPos {
		entt::entity source;
		entt::entity skill;
		Vec2 pos;
		std::shared_ptr<std::set<entt::entity>> hit_targets;
	};

	struct EvtSkillHitTarget
	{
		entt::entity source;
		entt::entity skill;
		entt::entity target;
	};

	struct EvtExecSkillEvent {
		entt::entity source;
		entt::entity skill;
		std::string event;
	};

	struct EvtExecPropFuncs {
		entt::entity source;
		entt::entity target;
		std::string funcs;
	};

	enum FloatTextType
	{
		HP,
		LV,
		BUF,
		CRI,
		PAR,

		OTHER,
	};

	struct EvtShowFloatText {
		entt::entity actor;

		FloatTextType type;

		int val = 0;

	};

	struct EvtShowBubble {
		entt::entity actor;
		std::string text;     // 气泡文字（可选，会用 Trans 译文）
		std::string emotion;  // 表情名称（可选，如 "sad"、"love"）
	};

	struct EvtStartStory {
		std::string name;
		std::map<std::string, entt::entity> actors;
	};

	struct EvtStartDialog {
		std::string name;
	};

	struct EvtDialogNext {
	};

	struct EvtCreateEffect{
		std::string name;
		entt::entity actor;
		entt::entity target = entt::null;
	};

	struct EvtRemoveEffect{
		std::string name;
		entt::entity actor;
	};

	// 系统提示（显示在 FormMain 的 txt_system_tip 上）
	struct EvtSystemTip {
		std::string tip;
	};

	// 技能特效事件（由特效在配置的时间点触发，如 on_launch / on_finish）
	struct EvtSkillEffectEvent {
		entt::entity skill;
		std::string event;
	};
}
