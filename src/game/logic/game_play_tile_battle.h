#pragma once

#include "game_play.h"
#include "game/ecs/comm_comp.h"

#include <optional>

namespace game
{
	enum class MoveCheckResult
	{
		Clear,
		Pending,
		Blocked,
	};
	
	class GamePlayTileBattle : public GamePlay, public signals::SlotHandler
	{
		using EntitySet = std::set<entt::entity>;
		
	public:
		GamePlayTileBattle(GameContext& context);
		~GamePlayTileBattle() = default;

		GamePlayType getType() override { return GamePlayType::GamePlay_TileBattle; };
		TurnState getTurn() { return _turnType; }

		void update(float deltaTime) override;

		void reset() override;
		void draw() override;
		
		std::set<entt::entity> getSelectEntities() override { return _selectEntities; }

		entt::entity getSelectEntity() override
		{
			return _selectEntities.empty() ? entt::null : *_selectEntities.begin();
		}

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
		bool isSelectedEntity(entt::entity entity) const;
		
		bool canControlEntity(entt::entity entity);
		bool isControlledSelectedEntity(entt::entity entity);
		
		bool hasStepBattleBehavior(entt::entity entity);
		void setBehaviorTreeEnabled(entt::entity entity, bool enabled);

		// 开始自动战斗
		void startAutoFightFlow(entt::entity actor);

		// 获取已选中的对象里可移动的部分
		bool getMovableSelectedEntities(const Vec2i& dir);

		// 检查不会离开视野的可移动对象
		void checkInViewMovableEntities(const Vec2i& dir, const Rect& viewRect);
				
		// 选择所有矩形框内的对象
		void selectAllEntitiesInRect(const Rect& rect);

		// 对象能否进入此格
		MoveCheckResult checkEnterGrid(entt::entity entity, const Vec2i& grid);

		// 检查对象能否向dir方向移动一格
		bool checkEntityMove(entt::entity entity, const Vec2i& dir);

		// 摄像机跟随头领
		Rect moveCameraFollowLeader(const Vec2i& dir);
		
	private:
		TurnState _turnType = TurnState::Moving;
		bool _isDragSelecting = false;
		
		Rect _selectRect;
		EntitySet _selectEntities;

		// Ctrl 是否处于按下状态，用于忽略系统重复发送的按下事件
		bool _ctrlPressed = false;

		// 检测移动的临时数据
		EntitySet _movableEntities;
		EntitySet _pendingEntities;
	};
}
