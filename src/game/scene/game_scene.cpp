#include "game_scene.h"
#include "game/game_config.h"
#include "game/scene/scene_config.h"
#include "game/scene/game_data.h"
#include "game/logic/game_play_tile_battle.h"
#include "game/logic/game_play_auto_chess.h"

#include <algorithm>

#ifdef _DevelopMode
#include "game/ui/imform_debug.h"
#endif

namespace game 
{

GameScene::GameScene(GameContext& context)
    : engine::Scene(context.applicaton()), _context(context)
{
    _camera.init(&application());

    _camera.setPos(Vec2{0, 0});

    _camera.setSize(Vec2{_context.window().getSize()});

    _context.dispatcher().sink<EvtRoleCrossGrid>().connect<&GameScene::onRoleCrossGrid>(this);
    _context.dispatcher().sink<EvtRoleDestroyed>().connect<&GameScene::onRoleDestroyed>(this);
    _context.dispatcher().sink<EvtMotionStop>().connect<&GameScene::onRoleMotionStop>(this);

    _context.eventDispatcher().onMouseMotion.connect(this, &GameScene::onMouseMotion, -1);

    // default gameplay is BOT
    _gamePlay = std::make_unique<GamePlayTileBattle>(_context);
    _context.setGamePlay(_gamePlay.get());
}

GameScene::~GameScene()
{
}

Vec2 GameScene::sceneSize()
{
    return mapSize() * tileSize();
}

Vec2 GameScene::scenePos()
{
    return {0, 0};
}

Vec2 GameScene::mapSize()
{
    return _tileMap.mapSize();
}

Vec2 GameScene::tileSize()
{
    return _tileMap.tileSize();
}

Vec2i GameScene::getGridFromPos(const Vec2& pos)
{
    Vec2 gridf = pos / tileSize();
    Vec2i grid = { (int)std::ceil(gridf.x) - 1, (int)std::ceil(gridf.y) - 1 };
    return grid;
}

Vec2 GameScene::getGridLeftTopPos(const Vec2i& grid)
{
    return { grid.x * tileSize().x, grid.y * tileSize().y };
}

Vec2 GameScene::getGridCenterPos(const Vec2i& grid)
{
    return { (grid.x + 0.5f) * tileSize().x, (grid.y + 0.5f) * tileSize().y };
}

Vec2i GameScene::getObjectGridSize(const CompTransform& trans)
{
    auto tile = tileSize();
    auto size = trans.size;
    return {
        std::max(1, (int)std::ceil(size.x / tile.x)),
        std::max(1, (int)std::ceil(size.y / tile.y))
    };
}

Vec2i GameScene::getObjectLeftTopGrid(const CompTransform& trans)
{
    auto grid = getGridFromPos(trans.position);
    auto gridSize = getObjectGridSize(trans);
    return {
        grid.x - (gridSize.x % 2 == 0 ? 0 : gridSize.x / 2),
        grid.y - (gridSize.y % 2 == 0 ? 0 : gridSize.y / 2)
    };
}

std::vector<Vec2i> GameScene::getObjectGrids(const CompTransform& trans)
{
    auto leftTopGrid = getObjectLeftTopGrid(trans);
    auto gridSize = getObjectGridSize(trans);

    std::vector<Vec2i> grids;
    grids.reserve(gridSize.x * gridSize.y);
    for (int y = 0; y < gridSize.y; ++y)
    {
        for (int x = 0; x < gridSize.x; ++x)
        {
            grids.push_back({ leftTopGrid.x + x, leftTopGrid.y + y });
        }
    }

    return grids;
}

std::vector<Vec2i> GameScene::getObjectMoveEnterGrids(const CompTransform& trans, const Vec2i& dir)
{
    auto leftTopGrid = getObjectLeftTopGrid(trans);
    auto gridSize = getObjectGridSize(trans);

    std::vector<Vec2i> grids;
    if (dir.x > 0)
    {
        grids.reserve(gridSize.y);
        int x = leftTopGrid.x + gridSize.x;
        for (int y = 0; y < gridSize.y; ++y)
        {
            grids.push_back({ x, leftTopGrid.y + y });
        }
    }
    else if (dir.x < 0)
    {
        grids.reserve(gridSize.y);
        int x = leftTopGrid.x - 1;
        for (int y = 0; y < gridSize.y; ++y)
        {
            grids.push_back({ x, leftTopGrid.y + y });
        }
    }
    else if (dir.y > 0)
    {
        grids.reserve(gridSize.x);
        int y = leftTopGrid.y + gridSize.y;
        for (int x = 0; x < gridSize.x; ++x)
        {
            grids.push_back({ leftTopGrid.x + x, y });
        }
    }
    else if (dir.y < 0)
    {
        grids.reserve(gridSize.x);
        int y = leftTopGrid.y - 1;
        for (int x = 0; x < gridSize.x; ++x)
        {
            grids.push_back({ leftTopGrid.x + x, y });
        }
    }

    return grids;
}

Rect GameScene::getGridAlignedAABB(const CompTransform& trans)
{
    auto tile = tileSize();
    auto leftTopGrid = getObjectLeftTopGrid(trans);
    auto gridSize = getObjectGridSize(trans);
    auto pos = getGridLeftTopPos(leftTopGrid);
    Vec2 sz = { gridSize.x * tile.x, gridSize.y * tile.y };

    return Rect{ pos, sz };
}

Rect GameScene::getDisplayAABB(const CompTransform& trans)
{
    auto tile = tileSize();
    auto gridSize = getObjectGridSize(trans);
    Vec2 offset = {
        gridSize.x % 2 == 0 ? (gridSize.x / 2.0f - 0.5f) * tile.x : 0.0f,
        gridSize.y % 2 == 0 ? (gridSize.y / 2.0f - 0.5f) * tile.y : 0.0f
    };

    // 显示尺寸受 scale 影响（特效缩放用），网格占位仍按 size 计算
    Vec2 scaledSize = { trans.size.x * trans.scale.x, trans.size.y * trans.scale.y };

    return Rect{ trans.position + trans.visual_offset - scaledSize / 2.0f + offset, scaledSize };
}

Vec2 GameScene::normalToGridPos(const Vec2& pos)
{
    return getGridCenterPos(getGridFromPos(pos));
}

void GameScene::normalToGridPos(entt::entity ent)
{
    if(!_context.registry().valid(ent))
    {
        return;
    }

    auto pTrans = _context.registry().try_get<CompTransform>(ent);
    if(!pTrans)
    {
        return;
    }

    auto pos = normalToGridPos(pTrans->position);
    setObjectPos(ent, pos);
}

bool GameScene::load(const std::string& id)
{
    _camera.setPos({ 0, 0 });

    auto mapCfg = _context.sceneConfig().getMapConfig(id);
    if (!mapCfg)
    {
        LogError("load scene ({}) failed, not found.", id);
        return false;
    }

    std::thread loadthread([this, mapCfg]() 
    {
        loadInThread(*mapCfg);
    });

    loadthread.detach();
    return true;
}

bool GameScene::unload()
{
    _state = (int)SceneState::Unloading;

    std::thread unloadthread([this]() 
    {
        unloadInThread();
    });

    unloadthread.detach();
    return true;
}

void GameScene::loadInThread(const MapConfig& mapCfg)
{
    int loop_count = 0;
    while (_state != (int)SceneState::None)
    {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));

        if (loop_count++ > 20000)
        {
            LogError("LOOP wait tooo long. exit");
            return;
        }
    }

    _state = (int)SceneState::Loading;

    LogInfo("load in thread start: map={}", mapCfg.map_path);

    on_load_progress.emit(0.0f);

    if (mapCfg.play_type == GamePlayType::GamePlay_TileBattle)
    {
        _gamePlay = std::make_unique<GamePlayTileBattle>(_context); 
    }
    else if (mapCfg.play_type == GamePlayType::GamePlay_AutoChess)
    {
        _gamePlay = std::make_unique<GamePlayAutoChess>(_context);    
    }
    
    _context.setGamePlay(_gamePlay.get());

    // TODO: remove this
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    on_load_progress(0.2f);

    auto mapPath = _context.resPath() / mapCfg.map_path;
    
    auto res = _tileMap.load(mapPath.string());
    if(!res)
    {
        LogError("load map ({}) failed.", mapPath.string());
        return;
    }

    // TODO: remove this
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    on_load_progress(0.5f);

    _tileMap.bake(application().resourceManager());
    _startPoint = getGridCenterPos({ 0, 0 });

    // TODO: remove this
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    on_load_progress(0.7f);

    initPathFind();

    // TODO: remove this
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    on_load_progress(0.8f);

    initQuadTree();

    // TODO: remove this
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    on_load_progress(0.9f);

    loadObjects();
    spawnHandCardsAtStartPoint();

    // TODO: remove this
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    on_load_progress(1.0f);

    _state = (int)SceneState::Ready;
    LogInfo("load scene (map={}) finished.", mapPath.string());
}

void GameScene::unloadInThread()
{
    LogInfo("unload in thread.");

    auto res = _tileMap.unload();
    if(!res)
    {
        LogError("tile map unload failed.");
        return ;
    }

    unloadObjects();

    _state = (int)SceneState::None;
    LogInfo("unload scene OK.");
}

void GameScene::onUpdate(float deltaTime)
{
    _camera.update(deltaTime);

    _gamePlay->update(deltaTime);
}

void GameScene::onDraw() 
{
    auto& renderer = application().renderer();

    _tileMap.draw(renderer, _camera);

    _gamePlay->draw();

}

void GameScene::onStart()
{
    LogInfo("========================= GameScene::onStart =========================");
}

void GameScene::onStop()
{
    LogInfo("========================= GameScene::onStop =========================");
}

void GameScene::setDebugInfo(bool show)
{
    _context.setDebugMode(show);
}

void GameScene::initQuadTree()
{
    auto sceneSize = _tileMap.mapSize() * _tileMap.tileSize();
    auto scenebox = BoxType(0.0f, 0.0f, (float)sceneSize.x, (float)sceneSize.y);
    _quadBoxes.clear();

    auto getAABB = [this](const entt::entity ent)
    {
        auto iter = _quadBoxes.find(ent);
        if (iter != _quadBoxes.end())
        {
            return iter->second;
        }

        auto comp = _context.registry().try_get<CompTransform>(ent);
        if (comp)
        {
            auto rect = getGridAlignedAABB(*comp);
            return BoxType{ rect.x, rect.y, rect.w, rect.h };
        }

        return BoxType{0, 0, 0, 0};
    };

    _quadtree = std::make_unique<QuadTreeType>(scenebox, getAABB);
    //_quadtree->setQueryMode(quadtree::QueryMode::ContainCenter);
    _quadtree->setQueryMode(quadtree::QueryMode::Intersect);
}

GameScene::BoxType GameScene::getObjectQuadBox(entt::entity id)
{
    auto comp = _context.registry().try_get<CompTransform>(id);
    if (!comp)
    {
        return BoxType{ 0, 0, 0, 0 };
    }

    auto rect = getGridAlignedAABB(*comp);
    return BoxType{ rect.x, rect.y, rect.w, rect.h };
}

void GameScene::initPathFind()
{
    _context.pathFinder().clear();
    _context.pathFinder().setWorldSize(_tileMap.mapSize());
    _context.pathFinder().setHeuristic(AStar::Heuristic::euclidean);
    _context.pathFinder().setDiagonalMovement(false);

    _context.landPathFinder().clear();
    _context.landPathFinder().setWorldSize(_tileMap.mapSize());
    _context.landPathFinder().setHeuristic(AStar::Heuristic::euclidean);
    _context.landPathFinder().setDiagonalMovement(false);

    for(auto& grid : _tileMap.collisionPoints()) 
    {
        _context.pathFinder().addCollision(grid);
        _context.landPathFinder().addCollision(grid);
    }

    for (auto& grid : _tileMap.waterPoints())
    {
        _context.landPathFinder().addCollision(grid);
    }

    // -------------- show collision info ------------------
    auto& tileSize = _tileMap.tileSize();
    for(auto& grid : _tileMap.collisionPoints())
    {
        _collisionDebugRects.push_back({grid.x*tileSize.x, grid.y*tileSize.y, tileSize.x, tileSize.y});
    }
}

void GameScene::loadObjects()
{
    auto layer = _tileMap.getObjectLayer();
    if (layer) 
    {
        for (auto& [id, obj] : layer->objects) 
        {
            createMapObject(obj);
        }
    }
}

void GameScene::spawnHandCardsAtStartPoint()
{
    auto handCards = _context.gameData().getHandCards();
    if (handCards.empty())
    {
        return;
    }

    std::vector<std::pair<std::string, HandCard>> spawnCards;
    spawnCards.reserve(handCards.size());
    for (const auto& [cfgid, handCard] : handCards)
    {
        spawnCards.emplace_back(cfgid, handCard);
    }

    auto chiefIt = std::find_if(spawnCards.begin(), spawnCards.end(), [](const auto& card)
    {
        return card.second.rank == RoleRank::Chief;
    });

    if (chiefIt != spawnCards.end())
    {
        std::iter_swap(spawnCards.begin(), chiefIt);
    }

    auto originGrid = getGridFromPos(_startPoint);
    auto hasChief = !spawnCards.empty() && spawnCards.front().second.rank == RoleRank::Chief;
    std::optional<Vec2i> chiefGrid;
    auto offsets = getStartPointPlacementOffsets(hasChief ? spawnCards.size() - 1 : spawnCards.size());

    for (size_t index = 0; index < spawnCards.size(); ++index)
    {
        const auto& [cfgid, handCard] = spawnCards[index];
        auto ent = createObjectEntity(cfgid, CampSide::Gangster);
        if (!_context.registry().valid(ent))
        {
            LogError("GameScene::spawnHandCardsAtStartPoint create actor ({}) failed.", cfgid);
            continue;
        }

        auto trans = _context.registry().try_get<CompTransform>(ent);
        if (!trans)
        {
            LogError("GameScene::spawnHandCardsAtStartPoint actor ({}) has no transform.", cfgid);
            ObjectManager::inst().destroyObject(ent);
            continue;
        }

        Vec2i placeOriginGrid = originGrid;
        if (hasChief)
        {
            if (index > 0 && chiefGrid)
            {
                auto offsetIndex = index - 1;
                if (offsetIndex < offsets.size())
                {
                    placeOriginGrid = { chiefGrid->x + offsets[offsetIndex].x, chiefGrid->y + offsets[offsetIndex].y };
                }
            }
        }
        else if (index < offsets.size())
        {
            placeOriginGrid = { originGrid.x + offsets[index].x, originGrid.y + offsets[index].y };
        }

        auto grid = findPlaceGridNear(placeOriginGrid, *trans);
        if (!grid)
        {
            LogError("GameScene::spawnHandCardsAtStartPoint no valid grid for actor ({}).", cfgid);
            ObjectManager::inst().destroyObject(ent);
            continue;
        }

        auto comm = _context.registry().try_get<CompComm>(ent);
        if (comm)
        {
            comm->rank = handCard.rank;
        }

        placeObjectInScene(ent, getGridCenterPos(grid.value()));

        if (hasChief && index == 0)
        {
            chiefGrid = grid.value();
        }
    }
}

void GameScene::unloadObjects()
{
    if (_quadtree)
    {
        _quadtree->clear();
    }
    _quadBoxes.clear();

    _context.registry().clear();

    _sceneObjects.clear();

    _collisionDebugRects.clear();

    // 重置玩法状态（选中、回合等）
    if (_gamePlay)
    {
        _gamePlay->reset();
    }
}

entt::entity GameScene::findObjectAtPos(const Vec2& pos)
{
    auto grid = getGridFromPos(pos);
    const auto& objset = getObjectsInGrid(grid);
    if (objset.empty()) 
    {
        return entt::null;
    }

    for (auto& obj : objset)
    {
        if (_context.registry().valid(obj)) 
        {
            const auto& transComp = _context.registry().get<CompTransform>(obj);
            auto rect = Rect{ transComp.position - transComp.size / 2.0f, transComp.size };
            if (rect.contains(pos)) 
            {
                return obj;
            }
        }
    }

    return entt::null;
}

entt::entity GameScene::createMapObject(const tilemap::MapObject& mapObj)
{
    // 起始点只是地图标记，不需要创建实体。
    auto objType = getObjectType(mapObj.type);
    if(objType == ObjectType::StartPoint)
    {
        auto grid = getGridFromPos(mapObj.pos);
        auto map = _tileMap.mapSize();
        grid.x = std::clamp(grid.x, 0, std::max(0, map.x - 1));
        grid.y = std::clamp(grid.y, 0, std::max(0, map.y - 1));
        _startPoint = getGridCenterPos(grid);
        return entt::null;
    }

    auto optSide = _tileMap.getObjectProperty<int>(mapObj.id, "side");
    auto side = optSide ? (CampSide)optSide.value() : CampSide::None;

    // 地图上的对象坐标统一吸附到格子中心，保证箱子/角色都在 grid 上
    auto pos = normalToGridPos(mapObj.pos);
    auto ent = createObjectInScene(mapObj.name, pos, side);
    if(ent==entt::null)
    {
        return ent;
    }

    return ent;
}

entt::entity GameScene::createObjectInScene(const std::string& cfgid, const Vec2& pos, CampSide side)
{
    auto ent = createObjectEntity(cfgid, side);
    if(ent==entt::null)
    {
        return ent;
    }

    placeObjectInScene(ent, pos);
    return ent;
}

entt::entity GameScene::createObjectEntity(const std::string& cfgid, CampSide side)
{
    auto ent = ObjectManager::inst().createObject(cfgid);
    if(ent==entt::null)
    {
        return ent;
    }

    auto* btree = _context.registry().try_get<CompBehavior>(ent);
    if (btree && btree->bevtree)
    {
        btree->bevtree->getBlackboard()->set("context", &_context);
        btree->bevtree->getBlackboard()->set("actor", ent);
    }

    auto pcomm = _context.registry().try_get<CompComm>(ent);
    if (pcomm)
    {
        pcomm->side = side;
        if (pcomm->side == CampSide::Gangster)
        {
            _context.registry().emplace<CompAutoPick>(ent);
        }
    }

    return ent;
}

void GameScene::placeObjectInScene(entt::entity ent, const Vec2& pos)
{
    auto* trans = _context.registry().try_get<CompTransform>(ent);
    if(trans)
    {
        trans->position = pos;
    }

    auto* patrol = _context.registry().try_get<CompNpcPatrol>(ent);
    if(patrol)
    {
        patrol->origin_pos = pos;
    }

    _context.gamePlay().onActorCreate(ent);
    addObjectToScene(ent);
}

std::vector<Vec2i> GameScene::getStartPointPlacementOffsets(size_t count)
{
    std::vector<Vec2i> offsets;
    offsets.reserve(count);
    if (count == 0)
    {
        return offsets;
    }

    auto pushOffset = [&offsets, count](int x, int y)
    {
        if (offsets.size() < count)
        {
            offsets.push_back({ x, y });
        }
    };

    if (count < 8)
    {
        for (int radius = 1; offsets.size() < count; ++radius)
        {
            pushOffset(radius, 0);
            pushOffset(0, radius);
            for (int i = 1; i < radius; ++i)
            {
                pushOffset(radius, i);
                pushOffset(i, radius);
            }
            pushOffset(radius, radius);
        }

        return offsets;
    }

    for (int radius = 1; offsets.size() < count; ++radius)
    {
        pushOffset(radius, 0);
        pushOffset(0, radius);
        pushOffset(radius, radius);
        pushOffset(-radius, 0);
        pushOffset(0, -radius);
        pushOffset(-radius, -radius);
        pushOffset(radius, -radius);
        pushOffset(-radius, radius);

        for (int i = 1; i < radius && offsets.size() < count; ++i)
        {
            pushOffset(radius, i);
            pushOffset(i, radius);
            pushOffset(radius, -i);
            pushOffset(-i, radius);
            pushOffset(-radius, i);
            pushOffset(i, -radius);
            pushOffset(-radius, -i);
            pushOffset(-i, -radius);
        }
    }

    return offsets;
}

std::optional<Vec2i> GameScene::findPlaceGridNear(const Vec2i& originGrid, const CompTransform& trans)
{
    auto map = _tileMap.mapSize();
    int maxRadius = std::max(map.x, map.y);

    for (int radius = 0; radius <= maxRadius; ++radius)
    {
        std::vector<Vec2i> offsets;
        offsets.reserve(radius == 0 ? 1 : radius * 8);

        auto pushOffset = [&offsets](int x, int y)
        {
            offsets.push_back({ x, y });
        };

        if (radius == 0)
        {
            pushOffset(0, 0);
        }
        else
        {
            pushOffset(radius, 0);
            pushOffset(0, radius);
            pushOffset(radius, radius);
            pushOffset(-radius, 0);
            pushOffset(0, -radius);
            pushOffset(-radius, -radius);
            pushOffset(radius, -radius);
            pushOffset(-radius, radius);

            for (int i = 1; i < radius; ++i)
            {
                pushOffset(radius, i);
                pushOffset(i, radius);
                pushOffset(radius, -i);
                pushOffset(-i, radius);
                pushOffset(-radius, i);
                pushOffset(i, -radius);
                pushOffset(-radius, -i);
                pushOffset(-i, -radius);
            }
        }

        for (auto& offset : offsets)
        {
            Vec2i grid{ originGrid.x + offset.x, originGrid.y + offset.y };
            if (canPlaceActorAtGrid(grid, trans))
            {
                return grid;
            }
        }
    }

    return std::nullopt;
}

bool GameScene::canPlaceActorAtGrid(const Vec2i& grid, const CompTransform& trans)
{
    auto map = _tileMap.mapSize();
    CompTransform testTrans = trans;
    testTrans.position = getGridCenterPos(grid);

    for (auto& actorGrid : getObjectGrids(testTrans))
    {
        if (actorGrid.x < 0 || actorGrid.y < 0 || actorGrid.x >= map.x || actorGrid.y >= map.y)
        {
            return false;
        }

        if (getGridWalkType(actorGrid) == (int)tilemap::WalkType::Collision)
        {
            return false;
        }

        if (hasObjectInGrid(actorGrid, ObjectType::Role))
        {
            return false;
        }
    }

    return true;
}

void GameScene::destroyObject(entt::entity id)
{
    if (!_registry.valid(id))
    {
        LogWarn("entity {} not exist.", (int32_t)id);
        return;
    }

    _context.gamePlay().onActorDestroy(id);
    
    _registry.emplace_or_replace<CompDestroy>(id);
}


void GameScene::addObjectToScene(entt::entity id)
{
    auto [iter, inserted] = _sceneObjects.insert(id);
    if (inserted && _quadtree)
    {
        _quadBoxes[id] = getObjectQuadBox(id);
        _quadtree->add(id);
    }
}

void GameScene::removeObjectFromScene(entt::entity id)
{
    auto iter = _sceneObjects.find(id);
    if (iter == _sceneObjects.end())
    {
        return;
    }

    if (_quadtree && _quadtree->has(id))
    {
        _quadtree->remove(id);
        _quadBoxes.erase(id);
    }

    _sceneObjects.erase(iter);
}

void GameScene::onRoleDestroyed(const EvtRoleDestroyed& e)
{
    removeObjectFromScene(e.actor);
}

Vec2i GameScene::getObjectGrid(entt::entity id)
{
    auto comp = _registry.try_get<CompTransform>(id);
    assert(comp && "CompTransform NOT found.");

    return getGridFromPos(comp->position);
}

Vec2 GameScene::getObjectPos(entt::entity id)
{
    auto comp = _registry.try_get<CompTransform>(id);
    assert(comp && "CompTransform NOT found.");

    return comp->position;
}

void GameScene::setObjectPos(entt::entity id, const Vec2& pos)
{
    auto comp = _registry.try_get<CompTransform>(id);
    if (!comp)
    {
        return;
    }

    bool updateQuadTree = false;
    if (_quadtree && _quadtree->has(id))
    {
        const auto oldBoxIter = _quadBoxes.find(id);
        const auto oldBox = oldBoxIter != _quadBoxes.end() ? oldBoxIter->second : getObjectQuadBox(id);

        auto newTransform = *comp;
        newTransform.position = pos;

        const auto newBox = getGridAlignedAABB(newTransform);
        const auto newQuadBox = BoxType{ newBox.x, newBox.y, newBox.w, newBox.h };
        updateQuadTree = oldBox.left != newQuadBox.left || oldBox.top != newQuadBox.top
            || oldBox.width != newQuadBox.width || oldBox.height != newQuadBox.height;

        if (updateQuadTree)
        {
            _quadtree->remove(id);
            _quadBoxes.erase(id);
        }
    }

    comp->position = pos;

    if (updateQuadTree)
    {
        _quadBoxes[id] = getObjectQuadBox(id);
        _quadtree->add(id);
    }
}

void GameScene::onRoleCrossGrid(const EvtRoleCrossGrid& e)
{
    const auto pActorTrans = _registry.try_get<CompTransform>(e.actor);
    if (!pActorTrans || !_sceneObjects.contains(e.actor))
    {
        return;
    }

    const auto tile = tileSize();
    const auto actorGridSize = getObjectGridSize(*pActorTrans);

    // 事件派发时机并不统一：step_motion 先 setObjectPos 再派发，auto_motion 先派发再 setObjectPos，
    // 所以移动前后的位置一律用网格和占格尺寸推算，不依赖实时的 transform.position
    auto getGridFootprintBox = [&](const Vec2i& grid, const Vec2i& gridSize) -> Rect
    {
        // 奇偶规则和 getObjectLeftTopGrid 保持一致
        const Vec2i leftTopGrid = {
            grid.x - (gridSize.x % 2 == 0 ? 0 : gridSize.x / 2),
            grid.y - (gridSize.y % 2 == 0 ? 0 : gridSize.y / 2) };

        return Rect{ getGridLeftTopPos(leftTopGrid), Vec2{ gridSize.x * tile.x, gridSize.y * tile.y } };
    };

    auto boxCenter = [](const Rect& box) -> Vec2
    {
        return { box.x + box.w / 2.0f, box.y + box.h / 2.0f };
    };

    // 方框 target 是否在触发区内
    // radius > 0 时是以 center 为圆心、radius 像素为半径的圆；radius == 0 时触发区就是 areaBox 自身占格
    auto isInTriggerArea = [](const Rect& target, const Rect& areaBox, const Vec2& areaCenter, float areaRadius)
    {
        if (areaRadius <= 0.0f)
        {
            return areaBox.isIntersect(target);
        }

        const Vec2 nearest = {
            std::clamp(areaCenter.x, target.x, target.x + target.w),
            std::clamp(areaCenter.y, target.y, target.y + target.h) };

        return glm::distance(areaCenter, nearest) <= areaRadius;
    };

    const auto lastBox = getGridFootprintBox(e.lst_grid, actorGridSize);
    const auto curBox = getGridFootprintBox(e.cur_grid, actorGridSize);

    // ---------------- 我进入了哪些角色的触发区 ----------------
    EntityVector triggerEntities;
    for (auto triggerEntity : _registry.view<CompTriggerArea>())
    {
        triggerEntities.push_back(triggerEntity);
    }

    for (auto triggerEntity : triggerEntities)
    {
        // 事件处理过程中可能销毁对象，所以每次都要重新校验
        if (triggerEntity == e.actor || !_sceneObjects.contains(triggerEntity)
            || _registry.any_of<CompDead, CompDestroy>(triggerEntity))
        {
            continue;
        }

        const auto pTriggerTrans = _registry.try_get<CompTransform>(triggerEntity);
        const auto pTrigger = _registry.try_get<CompTriggerArea>(triggerEntity);
        if (!pTriggerTrans || !pTrigger)
        {
            continue;
        }

        // 圆心统一用占格中心，和下面"触发区主人自己移动"的算法保持一致；
        // 偶数尺寸物体的 position 落在左上格，和占格中心差半格，不能直接用 position
        const auto triggerBox = getGridAlignedAABB(*pTriggerTrans);
        const auto triggerCenter = boxCenter(triggerBox);
        const float triggerRadius = std::max(0.0f, (float)pTrigger->radius);

        const bool insideBefore = isInTriggerArea(lastBox, triggerBox, triggerCenter, triggerRadius);
        const bool insideNow = isInTriggerArea(curBox, triggerBox, triggerCenter, triggerRadius);
        if (insideBefore == insideNow)
        {
            continue;
        }

        if (insideNow)
        {
            _context.dispatcher().trigger(EvtRoleEnterTriggerArea{ e.actor, triggerEntity, e.lst_grid, e.cur_grid });
        }
        else
        {
            _context.dispatcher().trigger(EvtRoleLeaveTriggerArea{ e.actor, triggerEntity, e.lst_grid, e.cur_grid });
        }
    }

    // ---------------- 哪些角色新进入了我的触发区 ----------------
    const auto pActorTrigger = _registry.try_get<CompTriggerArea>(e.actor);
    if (!pActorTrigger)
    {
        return;
    }

    // 我自己带着触发区移动，没有移动前的位置，圆心用移动前后的占格中心推算
    const float actorRadius = std::max(0.0f, (float)pActorTrigger->radius);
    const auto lastCenter = boxCenter(lastBox);
    const auto curCenter = boxCenter(curBox);

    auto inflateBox = [](const Rect& box, float margin) -> Rect
    {
        return Rect{ box.x - margin, box.y - margin, box.w + margin * 2.0f, box.h + margin * 2.0f };
    };

    auto unionBox = [](const Rect& lval, const Rect& rval) -> Rect
    {
        const float x = std::min(lval.x, rval.x);
        const float y = std::min(lval.y, rval.y);

        return Rect{ x, y, std::max(lval.x + lval.w, rval.x + rval.w) - x, std::max(lval.y + lval.h, rval.y + rval.h) - y };
    };

    // 只查询移动前后两段触发范围的外接框，不遍历全场
    const auto queryBox = unionBox(inflateBox(lastBox, actorRadius), inflateBox(curBox, actorRadius));

    const auto nearbyObjects = getObjectsInRect(queryBox);
    for (auto role : nearbyObjects)
    {
        // 事件处理过程中可能销毁对象，所以每次都要重新校验
        if (role == e.actor || !_sceneObjects.contains(role)
            || _registry.any_of<CompDead, CompDestroy>(role))
        {
            continue;
        }

        const auto pRoleTrans = _registry.try_get<CompTransform>(role);
        const auto pRoleComm = _registry.try_get<CompComm>(role);
        if (!pRoleTrans || !pRoleComm || pRoleComm->type != ObjectType::Role)
        {
            continue;
        }

        const auto roleBox = getGridAlignedAABB(*pRoleTrans);

        const bool insideBefore = isInTriggerArea(roleBox, lastBox, lastCenter, actorRadius);
        const bool insideNow = isInTriggerArea(roleBox, curBox, curCenter, actorRadius);
        if (insideBefore == insideNow)
        {
            continue;
        }

        if (insideNow)
        {
            _context.dispatcher().trigger(EvtRoleEnterTriggerArea{ role, e.actor, e.lst_grid, e.cur_grid });
        }
        else
        {
            _context.dispatcher().trigger(EvtRoleLeaveTriggerArea{ role, e.actor, e.lst_grid, e.cur_grid });
        }
    }
}

void GameScene::onRoleMotionStop(const EvtMotionStop& e)
{
}

int GameScene::getGridWalkType(const Vec2i& grid)
{
    if (grid.x < 0 || grid.x > _tileMap.mapSize().x 
        || grid.y<0 || grid.y > _tileMap.mapSize().y)
    {
        return (int)tilemap::WalkType::Collision;
    }

    auto optType = mapInfo().getTileProperty<int>(grid.x, grid.y, "walktype");
    if (!optType) return (int)tilemap::WalkType::Collision;

    return optType.value();
}

void GameScene::swichCoord(CompTransform& trans, CoordMode coordmode)
{
    if (trans.coord_mode == coordmode) return;

    if (coordmode == CoordMode::ScreenSpace)
    {
        trans.position = _camera.worldToScreen(trans.position);
    }
    else
    {
        trans.position = _camera.screenToWorld(trans.position);
    }

    trans.coord_mode = coordmode;
}

GameScene::EntitySet GameScene::getObjectsInGrid(const Vec2i& grid)
{
    auto pos = getGridLeftTopPos(grid);
    auto sz = _tileMap.tileSize();
    BoxType box = {pos.x, pos.y, (float)sz.x, (float)sz.y};

    EntitySet result;
    
    if (_quadtree)
    {
        auto queryResult = _quadtree->query(box);
        std::copy(queryResult.begin(), queryResult.end(), std::inserter(result, result.begin()));
    }

    return result;
}
    
entt::entity GameScene::getOneObjectInGrid(const Vec2i& grid, ObjectType type)
{
    auto objects = getObjectsInGrid(grid);
    if (objects.empty())
    {
        return entt::null;
    }
    
    for (auto& obj : objects)
    {
        auto typeComp = _registry.try_get<CompComm>(obj);
        if (typeComp && typeComp->type == type)
        {
            return obj;
        }
    }
    
    return entt::null;
}
    
bool GameScene::hasObjectInGrid(const Vec2i& grid, ObjectType type)
{
    auto objects = getObjectsInGrid(grid);
    if (type == ObjectType::All)
    {
        return !objects.empty();
    }
    
    for (auto& obj : objects)
    {
        auto typeComp = _registry.try_get<CompComm>(obj);
        if (typeComp && typeComp->type == type)
        {
            return true;
        }
    }
    return false;
}
    
GameScene::EntitySet GameScene::getObjectsInRect(const Rect& rect)
{
    BoxType box = { rect.x, rect.y, rect.w, rect.h };

    box.left = box.width < 0 ? box.left + box.width : box.left;
    box.top = box.height < 0 ? box.top + box.height : box.top;
    box.width = std::fabs(box.width);
    box.height = std::fabs(box.height);

    EntitySet result;
    if (_quadtree)
    {
        auto qureyResult = _quadtree->query(box);
        std::copy(qureyResult.begin(), qureyResult.end(), std::inserter(result, result.begin()));
    }
    return result;
}

const GameScene::EntityDisMap& GameScene::getObjectsInCircle(const Vec2& center, float radius)
{
    static std::multimap<float, entt::entity> result;
    result.clear();

    if (radius == 0)
    {
        auto grid = getGridFromPos(center);
        auto objects = getObjectsInGrid(grid);
        for (auto& obj : objects)
        {
            result.insert({ 0.0f, obj });
        }
        return result;
    }

    auto objects = _quadtree->query(quadtree::Circle<float>{ quadtree::Vector2{ center.x, center.y }, radius });
    for (auto& obj : objects)
    {
        auto trans = _registry.try_get<CompTransform>(obj);
        if (trans)
        {
            float dis = glm::distance(trans->position, center);
            result.insert({ dis, obj });
        }
    }

    return result;
}

void GameScene::onMouseMotion(const Vec2& pos, const Vec2& offset)
{
    auto scenePos = camera().screenToWorld(pos);
    
#ifdef _DevelopMode
    auto grid = _context.scene().getGridFromPos(scenePos);
    auto objs = _context.scene().getObjectsInGrid(grid);
    auto form = imgui::ImFormManager::inst().getForm<ImFormDebug>("ImFormDebug");
    if (form)
    {
        form->showGridInfo(grid, objs);
    }
#endif
    
    auto hoverEntity = findObjectAtPos(scenePos);
    if (hoverEntity == _hoverEntity)
    {
        return;
    }

    if (hoverEntity == entt::null) 
    {
        onLeaveObject(_hoverEntity);
    }
    else
    {
        onHoverObject(hoverEntity);
    }

    _hoverEntity = hoverEntity;
}

void GameScene::onHoverObject(entt::entity obj)
{
    //LogInfo("hover object: {}", obj);
    on_hover_object.emit(obj);
}

void GameScene::onLeaveObject(entt::entity obj)
{
    //LogInfo("leave object: {}", obj);
    on_leave_object.emit(obj);
}

void GameScene::drawQuadTree()
{
    drawQuadNode(_quadtree->getRoot());
}
        
void GameScene::drawQuadNode(QuadTreeType::Node* node)
{
    if (!node) return;

    Vec2 pos = camera().projectPoint({node->box.left, node->box.top});
    Vec2 size = { node->box.width, node->box.height };

    _context.painter().drawRect(Color::White, {pos, size}, 0.0f, 2.0f);

    for (auto& child : node->children)
    {
        drawQuadNode(child.get());
    }
}


} 
