#pragma once

#include "game_play.h"

#include <optional>

namespace game
{
	enum class GameTurnType 
	{
		Fighting,
		Moving,
	};

	class GamePlayTileBattle : public GamePlay, public signals::SlotHandler
	{
		using EntitySet = std::set<entt::entity>;
		
	public:
		GamePlayTileBattle(GameContext& context);
		~GamePlayTileBattle() = default;

		GamePlayType getType() override { return GamePlayType::GamePlay_TileBattle; };
		GameTurnType getTurn() { return _turnType; }

		void update(float deltaTime) override;
		void draw() override;
		
		entt::entity getSelectEntity() override;
		std::set<entt::entity> getSelectEntities() override { return _selectEntities; }

	public:
		bool isMoveStage() override;
		bool isFightStage() override; 
		
		bool isTileBattle() override { return true; }

		void onActorCreate(entt::entity actor) override;
		void onActorDestroy(entt::entity actor) override;

		void onFightStart(entt::entity actor) override;
		void onFightFinish(entt::entity actor) override;
		
		void onMotionStart(entt::entity actor) override;  
		void onMotionFinish(entt::entity actor) override;
		void onMotionUpdate() override;

		void onMouseLeftPressed(const Vec2& pos);
		void onMouseLeftRelease(const Vec2& pos);
		void onMouseLeftDrag(const Vec2& pos, const Vec2& offset);
		void onMouseMotion(const Vec2& pos, const Vec2& offset);
		
		void onKeyDown(KeyCode key);
		void onKeyUp(KeyCode key);
		
	private:
		void switchGameTurn();

		// Ctrl 按下/松开时显示和隐藏对象属性窗口
		void onObjPropKey(bool pressed);
		void showObjProp();
		void hideObjProp();

		bool isFightTurnOver();
		bool isMotionTurnOver();
		bool isLeaderDead();
		
		void onMoveStep(const Vec2i& dir);
		void onSkipMove();

		void unselectAll();
		void onSelectChange(const EntitySet& selectEntities);
		bool canSelectEntity(entt::entity entity);
		bool canControlEntity(entt::entity entity);
		bool isSelectedEntity(entt::entity entity) const;
		bool isControlledSelectedEntity(entt::entity entity);
		entt::entity getControlLeaderEntity();
		bool hasStepBattleBehavior(entt::entity entity);
		void setBehaviorTreeEnabled(entt::entity entity, bool enabled);

		void startAutoFightFlow(entt::entity actor);

		EntitySet getMovableSelectedEntities(const Vec2i& dir, const Rect* viewRect = nullptr);
		bool hasMovingSelectedEntity();
		bool isLeaderAtViewCenter();
		bool hasLeaderReachedViewCenter(entt::entity leader);
		bool willLeaderReachViewCenter(entt::entity leader, const Vec2i& dir);
		Rect getEntityMoveAABB(entt::entity entity, const Vec2i& dir);
		bool arePlayerRolesInsideView(const Vec2& cameraPos);
		bool arePlayerRolesInsideView(const Vec2& cameraPos, const EntitySet& movingEntities, const Vec2i& dir);
		std::optional<Vec2> getSelectedEntitiesCenter();
		Vec2 clampCameraPos(const Vec2& pos);
		void followMovingSelection();
		
	private:
		GameTurnType _turnType = GameTurnType::Moving;
		Rect _selectRect;
		EntitySet _selectEntities;
		Vec2i _leaderMoveDir = { 0, 0 };
		bool _followLeaderCamera = false;

		// Ctrl 是否处于按下状态，用于忽略系统重复发送的按下事件
		bool _ctrlPressed = false;
	};
}
