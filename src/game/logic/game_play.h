#pragma once

#include "game/scene/game_context.h"

#include <set>

namespace game
{
	enum GamePlayType : int8_t
	{
		GamePlay_TileBattle = 0,
		GamePlay_AutoChess = 1,
	};

	class GamePlay
	{
	public:
		GamePlay() = delete;
		GamePlay(const GamePlay&) = delete;
		GamePlay(GamePlay&&) = delete;

		GamePlay(GameContext& context) : _context(context) {}
		virtual ~GamePlay() = default;

		virtual GamePlayType getType() = 0;

		GameContext& context() { return _context; }

		virtual entt::entity getSelectEntity() { return entt::null; }
		virtual std::set<entt::entity> getSelectEntities()
		{
			auto entity = getSelectEntity();
			return entity == entt::null ? std::set<entt::entity>{} : std::set<entt::entity>{ entity };
		}

	public:
		virtual void update(float deltaTime) = 0;
		virtual void draw() = 0;

		// 重置玩法状态（切换/重新加载场景时调用）
		virtual void reset() {}

		virtual bool isTileBattle() { return false; }
		virtual bool isAutoChess() { return false; }
		
		virtual bool isMoveStage() { return true; }
		virtual bool isFightStage() { return true; } 

		virtual void onActorCreate(entt::entity actor) {}
		virtual void onActorDestroy(entt::entity actor) {}
		
		virtual void onFightStart(entt::entity actor) {}
		virtual void onFightFinish(entt::entity actor) {}
		
		virtual void onMotionStart(entt::entity actor) {}
		virtual void onMotionFinish(entt::entity actor) {}
		virtual void onMotionUpdate() {}
		
	protected:	
		GameContext& _context;
	};
	
}
