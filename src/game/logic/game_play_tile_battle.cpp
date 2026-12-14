#include "game/logic/game_play_tile_battle.h"
#include "game/ecs/comm_event.h"
#include "game/logic/game_logic.h"
#include "game/scene/game_scene.h"
#include "game/ui/form_result.h"
#include "game/ui/form_obj_prop.h"
#include "ui/gui_manager.h"
#include "magic_enum/magic_enum.h"
#include <algorithm>
#include <iterator>

namespace game
{
	GamePlayTileBattle::GamePlayTileBattle(GameContext& context) : GamePlay(context)
	{
		context.eventDispatcher().onMouseLeftDown.connect(this, &GamePlayTileBattle::onMouseLeftPressed, -1);
		context.eventDispatcher().onMouseLeftUp.connect(this, &GamePlayTileBattle::onMouseLeftRelease, -1);
		context.eventDispatcher().onMouseLeftDrag.connect(this, &GamePlayTileBattle::onMouseLeftDrag, -1);
		context.eventDispatcher().onMouseMotion.connect(this, &GamePlayTileBattle::onMouseMotion, -1);

		context.eventDispatcher().onKeyDown.connect(this, &GamePlayTileBattle::onKeyDown, -1);
		context.eventDispatcher().onKeyUp.connect(this, &GamePlayTileBattle::onKeyUp, -1);
	}

	void GamePlayTileBattle::reset()
	{
		_turnType = TurnState::Moving;
		_isDragSelecting = false;
		_selectRect = Rect{};
		_selectEntities.clear();
		_ctrlPressed = false;
		_movableEntities.clear();
		_pendingEntities.clear();
	}
	
	void GamePlayTileBattle::onKeyDown(KeyCode key)
	{
		switch (key)
		{
		case SDLK_W: return onMoveStep({0, -1});
		case SDLK_S: return onMoveStep({0, 1});
		case SDLK_A: return onMoveStep({-1, 0});
		case SDLK_D: return onMoveStep({1, 0});
		case SDLK_SPACE: return onSkipMove();
		case SDLK_LCTRL:
		case SDLK_RCTRL: return onObjPropKey(true);
		default: return;
		}
	}

	void GamePlayTileBattle::onKeyUp(KeyCode key)
	{
		switch (key)
		{
		case SDLK_LCTRL:
		case SDLK_RCTRL: return onObjPropKey(false);
		default: return;
		}
	}

	void GamePlayTileBattle::onObjPropKey(bool pressed)
	{
		if (pressed)
		{
			// 系统会重复发送按下事件，只有第一次按下才显示
			if (_ctrlPressed)
			{
				return;
			}

			_ctrlPressed = true;
			showObjProp();
			return;
		}

		_ctrlPressed = false;
		hideObjProp();
	}

	void GamePlayTileBattle::showObjProp()
	{
		auto form = ui::GuiManager::inst().showForm<FormObjProp>("form_obj_prop", _context);
		if (form)
		{
			form->showProps();
		}
	}

	void GamePlayTileBattle::hideObjProp()
	{
		auto form = ui::GuiManager::inst().getForm<FormObjProp>("form_obj_prop");
		if (form)
		{
			form->hideProps();
		}
	}

	void GamePlayTileBattle::selectAllEntitiesInRect(const Rect& rect)
	{
		if (rect.size().length() <= 0 )
		{
			auto selent = context().scene().findObjectAtPos(_selectRect.pos());
			if (canSelectEntity(selent))
			{
				onSelectChange({ selent });
			}
			else
			{
				unselectAll();
			}
			return;
		}
		
		EntitySet selents;
		for (auto& entity : context().scene().getObjectsInRect(_selectRect))
		{
			if (canSelectEntity(entity))
			{
				selents.insert(entity);
			}
		}
		onSelectChange(selents);
	}

	void GamePlayTileBattle::onMouseLeftPressed(const Vec2& pos)
	{
		auto scenePos = context().camera().screenToWorld(pos);
		_selectRect = Rect{ scenePos.x, scenePos.y, 0.0f, 0.0f };
		_isDragSelecting = true;

		selectAllEntitiesInRect(_selectRect);
	}
	
	void GamePlayTileBattle::onMouseLeftRelease(const Vec2& pos)
	{
		_selectRect = { 0,0,0,0 };
		_isDragSelecting = true;
	}
	
	void GamePlayTileBattle::onMouseLeftDrag(const Vec2& pos, const Vec2& offset)
	{
		if (!_isDragSelecting)
		{
			return;
		}

		auto scenePos = context().camera().screenToWorld(pos);
		_selectRect.w = scenePos.x - _selectRect.x;
		_selectRect.h = scenePos.y - _selectRect.y;

		selectAllEntitiesInRect(_selectRect);
	}

	void GamePlayTileBattle::onMouseMotion(const Vec2& pos, const Vec2& offset )
	{
	}
	
	void GamePlayTileBattle::onMoveStep(const Vec2i& dir)
	{
		if (!isMoveStage())
		{
			return;
		}

		// dir 只支持 4 个方向
		if (dir.x * dir.x + dir.y * dir.y != 1)
		{
		    return;
		}

		// 获取可移动的对象
		getMovableSelectedEntities(dir);

		// 移动摄像机跟随头领
		auto newView = moveCameraFollowLeader(dir);
		
		// 检查是否会离开视野
		checkInViewMovableEntities(dir, newView);

		// 可移动的对象开始移动
		for(auto& entity : _movableEntities)
		{
			uint8_t moveGrids = 1;
			context().dispatcher().trigger(EvtStepMove{ entity, dir, moveGrids });
		}
	}

	MoveCheckResult GamePlayTileBattle::checkEnterGrid(entt::entity entity, const Vec2i& grid)
	{
		if (context().scene().getGridWalkType(grid) == (int)tilemap::WalkType::Collision)
		{
			return MoveCheckResult::Blocked;
		}

		MoveCheckResult result = MoveCheckResult::Clear;
		for (auto& obj : context().scene().getObjectsInGrid(grid))
		{
			if (obj == entity)
			{
				continue;
			}

			auto pComm = context().registry().try_get<CompComm>(obj);
			if (!pComm || pComm->type != ObjectType::Role)
			{
				continue;
			}

			if (_movableEntities.contains(obj))
			{
				continue;
			}

			if (_pendingEntities.contains(obj))
			{
				result = MoveCheckResult::Pending;
				continue;
			}

			return MoveCheckResult::Blocked;
		}

		return result;
	};

	bool GamePlayTileBattle::checkEntityMove(entt::entity entity, const Vec2i& dir)
	{
		if (!_pendingEntities.contains(entity))
		{
			return false;
		}

		auto transform = context().registry().try_get<CompTransform>(entity);
		if (!transform)
		{
			return false;
		}
	
		MoveCheckResult result = MoveCheckResult::Clear;
		auto enterGrids = context().scene().getObjectMoveEnterGrids(*transform, dir);
		for (auto& grid : enterGrids)
		{
			auto gridResult = checkEnterGrid(entity, grid);
			if (gridResult == MoveCheckResult::Blocked)
			{
				return false;
			}

			if (gridResult == MoveCheckResult::Pending)
			{
				result = MoveCheckResult::Pending;
			}
		}
		
		if (result != MoveCheckResult::Clear)
		{
			return false;
		}

		_movableEntities.insert(entity);
		_pendingEntities.erase(entity);
		return true;
	}
		
	void GamePlayTileBattle::checkInViewMovableEntities(const Vec2i& dir, const Rect& viewRect)
	{
		for (auto it=_movableEntities.begin(); it!=_movableEntities.end(); )
		{
			auto transform = context().registry().try_get<CompTransform>(*it);
			if (transform)
			{
				Rect newObjRect{ transform->position, transform->size };
				newObjRect.x += dir.x * context().scene().tileSize().x;
				newObjRect.y += dir.y * context().scene().tileSize().y;

				if (!viewRect.contains(newObjRect))
				{
					// 会离开视野，不能移动
					it = _movableEntities.erase(it);
				}
				else
				{
					++it;
				}
			}
		}
	}

	Rect GamePlayTileBattle::moveCameraFollowLeader(const Vec2i& dir)
	{
		const auto& cameraPos = context().camera().getPos();
		Rect viewRect { cameraPos, context().camera().getSize() };
		
		// get moving leader
		entt::entity leader = entt::null;
		for (auto& entity : _movableEntities)
		{
			const auto& compComm = context().registry().get<CompComm>(entity);
			if (compComm.type == ObjectType::Role &&
				compComm.side == CampSide::Gangster &&
				compComm.rank == RoleRank::Chief)
			{
				leader = entity;
			}
		}

		// leader not on moving 
		if (!context().registry().valid(leader))
		{
			return viewRect;
		}

		// get grid of leader
		const auto& compTrans = context().registry().get<CompTransform>(leader);
		const auto& leaderGrid = context().scene().getGridFromPos(compTrans.position);
		
		// get grid of center
		Vec2f centerPos = viewRect.pos() + viewRect.size()/2.0f;
		const auto& centerGrid = context().scene().getGridFromPos(centerPos);

		// will camera still in scene ?
		Rect sceneRect = {Vec2{0.0f,0.0f}, context().scene().sceneSize()};
		Rect newViewRect = {viewRect.pos() + Vec2(dir)*context().scene().tileSize(), viewRect.size()};
		bool cameraInScene = sceneRect.contains(newViewRect);
		
		// 沿移动方向越过/到达中央格就保持跟随
		const bool inCenterX = (dir.x > 0) ? (leaderGrid.x >= centerGrid.x)
			: (dir.x < 0) ? (leaderGrid.x <= centerGrid.x)
			: false;
		const bool inCenterY = (dir.y > 0) ? (leaderGrid.y >= centerGrid.y)
			: (dir.y < 0) ? (leaderGrid.y <= centerGrid.y)
			: false;

		// leader at horizonal center
		if (cameraInScene && inCenterX && dir.x != 0)
		{
			CompCameraFollow compCamFollow{dir};
			context().registry().emplace_or_replace<CompCameraFollow>(leader, compCamFollow);

			return Rect{viewRect.pos() + Vec2(dir) * context().scene().tileSize(), viewRect.size()};
		}
		else
		{
			context().registry().remove<CompCameraFollow>(leader);
		}
		
		// leader at vertical center
		if (cameraInScene && inCenterY && dir.y != 0)
		{
			CompCameraFollow compCamFollow{dir};
			context().registry().emplace_or_replace<CompCameraFollow>(leader, compCamFollow);
			
			return Rect{viewRect.pos() + Vec2(dir) * context().scene().tileSize(), viewRect.size()};
		}
		else
		{
			context().registry().remove<CompCameraFollow>(leader);
		}
		
		return viewRect;
	}
		
	bool GamePlayTileBattle::getMovableSelectedEntities(const Vec2i& dir)
	{
		_movableEntities.clear();
		_pendingEntities.clear();

		// dir 只支持 4 个方向
		if (dir.x * dir.x + dir.y * dir.y != 1)
		{
			return false;
		}

		bool mvHorizonal = (dir.x != 0);
		bool mvForward = (dir.x + dir.y) > 0;
		std::map<int, std::map<int, entt::entity>> sortEntitiyLines;

		for (auto& entity : _selectEntities)
		{
			if (!canControlEntity(entity) ||
				context().registry().try_get<CompMoveCfg>(entity) == nullptr)
			{
				continue;
			}

			auto transform = context().registry().try_get<CompTransform>(entity);
			if (transform == nullptr)
			{
				continue;
			}

			_pendingEntities.insert(entity);
			auto grid = context().scene().getGridFromPos(transform->position);
			if (mvHorizonal)
			{
				sortEntitiyLines[grid.y].insert({ grid.x, entity });
			}
			else
			{
				sortEntitiyLines[grid.x].insert({ grid.y, entity });
			}
		}

		bool progress = true;
		while (progress)
		{
			progress = false;
			for (auto& [c1, others] : sortEntitiyLines)
			{
				if (mvForward)
				{
					for (auto it = others.rbegin(); it != others.rend(); ++it)
					{
						progress = checkEntityMove(it->second, dir) || progress;
					}
				}
				else
				{
					for (auto& [c2, entity] : others)
					{
						progress = checkEntityMove(entity, dir) || progress;
					}
				}
			}
		}

		return true;
	}

	void GamePlayTileBattle::unselectAll()
	{
		auto selviews = context().registry().view<CompSelection>();
		for (auto& ent : selviews)
		{
			if (canControlEntity(ent))
			{
				setBehaviorTreeEnabled(ent, true);
			}
			context().registry().remove<CompSelection>(ent);
		}

		_selectEntities.clear();
	}
	
	void GamePlayTileBattle::onSelectChange(const EntitySet& selectEntities)
	{
		std::set<entt::entity> intersetVec;
		std::set_intersection(_selectEntities.begin(), _selectEntities.end(),
								selectEntities.begin(), selectEntities.end(),
								std::inserter(intersetVec, intersetVec.begin()));

		for (auto& ent : selectEntities)
		{
			if (!intersetVec.contains(ent))
			{
				// not selected, select now
				context().registry().emplace_or_replace<CompSelection>(ent, CompSelection{});
				if (canControlEntity(ent))
				{
					setBehaviorTreeEnabled(ent, false);
				}
			}
		}
		
		for (auto& ent : _selectEntities)
		{
			if (!intersetVec.contains(ent))
			{
				// not select now, unselect
				if (canControlEntity(ent))
				{
					setBehaviorTreeEnabled(ent, true);
				}
				context().registry().remove<CompSelection>(ent);
			}
		}

		_selectEntities = selectEntities;
	}

	bool GamePlayTileBattle::canSelectEntity(entt::entity entity)
	{
		if (!context().registry().valid(entity))
		{
			return false;
		}

		auto comm = context().registry().try_get<CompComm>(entity);
		return comm && (comm->type == ObjectType::Role || comm->type == ObjectType::Item);
	}

	bool GamePlayTileBattle::canControlEntity(entt::entity entity)
	{
		if (!context().registry().valid(entity))
		{
			return false;
		}

		auto comm = context().registry().try_get<CompComm>(entity);
		return comm && comm->type == ObjectType::Role && comm->side == CampSide::Gangster;
	}

	bool GamePlayTileBattle::isSelectedEntity(entt::entity entity) const
	{
		return _selectEntities.contains(entity);
	}

	bool GamePlayTileBattle::isControlledSelectedEntity(entt::entity entity)
	{
		return isSelectedEntity(entity) && canControlEntity(entity);
	}

	bool GamePlayTileBattle::hasStepBattleBehavior(entt::entity entity)
	{
		auto behavior = context().registry().try_get<CompBehavior>(entity);
		return behavior && behavior->bevtree && behavior->bevtree->name() == "npc_step_battle";
	}

	void GamePlayTileBattle::setBehaviorTreeEnabled(entt::entity entity, bool enabled)
	{
		auto behavior = context().registry().try_get<CompBehavior>(entity);
		if (!behavior || !behavior->bevtree)
		{
			return;
		}

		if (enabled)
		{
			behavior->bevtree->start();
		}
		else
		{
			behavior->bevtree->stop();
		}
	}

	void GamePlayTileBattle::onSkipMove()
	{
		auto turnViews = context().registry().view<CompGameTurn>();
		for(auto& ent : turnViews)
		{
			auto& compTurn = context().registry().get<CompGameTurn>(ent);
			compTurn.turnState = TurnState::Fighting;
		}
	}
	
	bool GamePlayTileBattle::isMoveStage()
	{
		return _turnType == TurnState::Moving;
	}
	
	bool GamePlayTileBattle::isFightStage()
	{
		return _turnType == TurnState::Fighting;
	}
	
	bool GamePlayTileBattle::isFightTurnOver()
	{
		auto entviews = context().registry().view<CompGameTurn>();
		for (auto& actor : entviews)
		{
			auto& gameTurn = entviews.get<CompGameTurn>(actor);
			if (gameTurn.isMoving())
			{
				return false;
			}
		}

		return true;
	}

	bool GamePlayTileBattle::isMotionTurnOver()
	{
		auto entviews = context().registry().view<CompGameTurn>();
		for (auto& actor : entviews)
		{
			auto& gameTurn = entviews.get<CompGameTurn>(actor);
			if (!gameTurn.isMoving())
			{
				return true;
			}
		}

		return false;
	}

	bool GamePlayTileBattle::isLeaderDead()
	{
		auto entviews = context().registry().view<CompComm, CompDead>();
		for (auto& actor : entviews)
		{
			auto& comm = entviews.get<CompComm>(actor);
			if (comm.type == ObjectType::Role && comm.side == CampSide::Gangster && comm.rank == RoleRank::Chief)
			{
				return true;
			}
		}

		return false;
	}

	void GamePlayTileBattle::draw()
	{
		if (ui::GuiManager::inst().isDragging() || (_selectRect.w == 0.0f && _selectRect.h == 0.0f))
		{
			return;
		}

		auto rect = context().camera().projectRect(_selectRect);
		context().painter().drawRect(Color::Red, rect, 0, 2);
	}

	void GamePlayTileBattle::update(float deltaTime)
	{
		// 失焦等原因收不到 Ctrl 松开事件时，用键盘状态兜底关闭属性窗口
		if (_ctrlPressed && !context().eventDispatcher().isCtrlKeyDown())
		{
			_ctrlPressed = false;
			hideObjProp();
		}

		// TileBattle 中首领是玩家队伍核心，首领死亡立即判定失败。
		if (isLeaderDead())
		{
			context().gameLogic().finishGame(GameResult::Failed);
			return;
		}

		bool isTurnOver = false;

		if (_turnType == TurnState::Fighting)
		{
			isTurnOver = isFightTurnOver();
		}
		else
		{
			isTurnOver = isMotionTurnOver();
		}

		if (isTurnOver)
		{
			switchGameTurn();
		}
	}

	void GamePlayTileBattle::switchGameTurn()
	{
		if (_turnType == TurnState::Moving) 
		{
			_turnType = TurnState::Fighting;

		}
		else 
		{
			_turnType = TurnState::Moving;
		}

		LogInfo("swith turn to : {}", MagicEnumText(TurnState, _turnType));

		auto entviews = context().registry().view<CompGameTurn>();
		for (auto& actor : entviews)
		{
			auto& gameTurn = entviews.get<CompGameTurn>(actor);
			gameTurn.turnState = _turnType;

			if (_turnType == TurnState::Fighting)
			{
				//if (isControlledSelectedEntity(actor) || !hasStepBattleBehavior(actor))
				//{
					startAutoFightFlow(actor);
				//}
			}
		}
	}

	void GamePlayTileBattle::onActorCreate(entt::entity actor)
	{
		auto compComm = context().registry().try_get<CompComm>(actor);
		if(compComm && compComm->type == ObjectType::Role)
		{
			if (compComm->side == CampSide::Gangster && context().registry().all_of<CompBehavior>(actor))
			{
				// Player-side roles are moved by TileBattle input, not by behavior trees.
				context().registry().remove<CompBehavior>(actor);
			}

			context().registry().emplace<CompGameTurn>(actor, CompGameTurn{ _turnType });
		}
	}
	
	void GamePlayTileBattle::onActorDestroy(entt::entity actor)
	{
	}
	
	void GamePlayTileBattle::onFightStart(entt::entity actor)
	{
	}
	
	void GamePlayTileBattle::onFightFinish(entt::entity actor)
	{
		auto& turn = context().registry().get<CompGameTurn>(actor);
		turn.turnState = TurnState::Fighting;
	}
		
	void GamePlayTileBattle::onMotionStart(entt::entity actor)
	{
	}
	
	void GamePlayTileBattle::onMotionFinish(entt::entity actor)
	{
		if (_turnType == TurnState::Moving)
		{
			if (!isControlledSelectedEntity(actor) && hasStepBattleBehavior(actor))
			{
				return;
			}
		}

		auto& turn = context().registry().get<CompGameTurn>(actor);
		turn.turnState = TurnState::Fighting;

		// 跟随组件不在这里移除，由 moveCameraFollowLeader 在头领离开条件时移除
	}

	void GamePlayTileBattle::onMotionUpdate()
	{
	}

	void GamePlayTileBattle::startAutoFightFlow(entt::entity actor)
	{
		context().dispatcher().trigger(EvtRoleAutoAttack{ actor });
	}
	
}
