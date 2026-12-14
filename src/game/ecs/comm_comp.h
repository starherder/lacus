#pragma once

#include "entt/entt.hpp"
#include "engine/wrapper.h"
#include "engine/texture.h"

#include "utility/dynamic_struct.h"

#include "tweeny/tweeny.h"
#include "particle/particle_manager.h"
#include "bevtree/bevtree.h"
#include <array>

namespace engine
{
    class Animation;
}

namespace game 
{
    using namespace engine;

    enum class ObjectType {
        Item,
        Role,
        Block,
        Spawner,
        StartPoint,

        Other,
        All,
    };

    enum class CampSide {
        None,
        Officer,
        Rebel,
        Gangster,
        Civilian,
    };

    // 身份
    enum class RoleRank {
        Chief, // 头领
        Adviser, // 军师
        Soldier, // 战士
    };

    // 职业
    enum class RoleProfession {
        Warrior, // 武士
        Shooter,// 射手
        Wizard,// 法师
        Knight, //骑士
        Marine,//水兵
        Medic, // 医生
        Artisan, // 技工
    };

    enum class MotionState 
    {
        Moving,
        Resting,
        Paused,
    };

    enum class MotionMode
    {
        Run,
        Swim,
        Ride,
    };

    enum class DisplayLayer
    {
        Bottom,
        Middle,
        Top,
    };

    enum class CoordMode {
        WorldSpace,
        ScreenSpace,
    };

    struct SkyEffectParam
    {
        Color color = Color::Yellow;
        
        int fadeInMs = 500;
        int lastMs = 2000;
        int fadeOutMs = 1000;

        std::string particle;
    };
    
    enum class ShapeType
    {
        Circle,
        Rect,
        Invalid
    };

    struct CompNameId
    {
        entt::entity id;
        std::string name;
        std::string cfg_id;
    };

    struct CompDead 
    {
        entt::entity killer;
        int ticks = 0;
    };

    struct CompRoleEvent
    {
        std::string dead;
        std::string born;

        //std::map<std::string, std::string> role_meet;
    };

    struct CompTriggerArea
    {
        int radius = 0;
        bool once = false;
        bool triggered = false;
        std::string event;
    };

    struct CompDestroy 
    {
    };

    struct CompComm 
    {
        ObjectType type;
        std::string desc;
        CampSide side;
        RoleRank rank = RoleRank::Soldier;
        RoleProfession profession;
    };

    // 可推动的箱子：满足条件的角色从指定方向推动
    struct CompBlock
    {
        // 推动方向：某分量为 0 表示该轴正负方向都可以推动，非 0 表示只允许该方向
        // 如 {1,0}: 向右；{1,1}: 向右或向下；{0,0}: 任意方向
        Vec2i push_dir = { 0, 0 };

        // 推动条件，未配置则忽略
        std::string push_role;       // 角色 cfgid
        int push_profession = -1;    // 角色职业（RoleProfession），-1 忽略
        int push_level = 0;          // 角色最低等级，<=0 忽略
    };

    struct CompTransform
    {
        Vec2 position = { 0.0f, 0.0f };
        Vec2 size = { 0.0f, 0.0f };
        Vec2 visual_offset = { 0.0f, 0.0f };
        Vec2 rotation = { 0.0f, 0.0f };
        Vec2 scale = { 1.0f, 1.0f };

        CoordMode coord_mode = CoordMode::WorldSpace;
    };

    struct CompMoveCfg
    {
        float speed = 150.0f;
        float swim_speed = 150.0f;
    };

    struct CompAutoMotion
    {
        MotionState state = MotionState::Resting;

        Vec2i targetGrid;
        tweeny::tween<float, float> tween;

        std::vector<Vec2i> path;
        std::vector<Vec2i>::reverse_iterator path_iterator;
    };

    struct CompStepMotion
    {
        MotionState state = MotionState::Resting;
        tweeny::tween<float, float> tween;
    };

    enum class TurnState
    {
        Moving,
        Fighting,
    };
        
    struct CompGameTurn
    {
        TurnState turnState = TurnState::Moving;

        bool isMoving() { return turnState == TurnState::Moving; }
        bool isFighting() { return turnState == TurnState::Fighting; }
    };

    struct CompSelection
    {
        int ticks = 0;
        int dir = 1;
    };

    struct CompAutoPick
    {
        int ticks = 0;
    };

    struct CompBindParticle 
    {
        particle::ParticlePtr particle = nullptr;
        bool auto_destroy = false;
    };

    struct CompDisplay
    {
        bool visible = true;
        DisplayLayer layer = DisplayLayer::Middle;

        Color ground_color = Color::Yellow;
        Color border_color = Color::Dark;
        Color font_color = Color::Dark;

        Font* font = nullptr;
        TexTile* texture = nullptr;
        TexTile* ground_texture = nullptr;
    };

    struct CompMarkDisplay
    {
        ShapeType shape_type = ShapeType::Rect;

        Color ground_color = Color::Yellow;
        Color border_color = Color::Dark;

        Texture* texture = nullptr;
        Rect tex_rect;
    };

    struct CompBubble
    {
        std::string text;                    // 气泡文字（已译文）
        Font* font = nullptr;                // 文字字体
        TexTile* emotion_tex = nullptr;      // 静态表情纹理
        Animation* emotion_anim = nullptr;   // 动态表情动画
        std::string emotion_anim_inst;       // 动态表情动画实例名
        Color bg_color = Color::White;
        Color border_color = Color::Dark;
        Color text_color = Color::Dark;
        uint8_t alpha = 255;                 // 当前不透明度
        int lifetime = 3000;                 // 剩余毫秒
    };

    struct CompStoryPlayer
    {
        std::string story_name;
        std::map<std::string, entt::entity> actors;
        size_t dialogue_index = 0;
        int dialogue_ticks = 0;
        bool camera_follow = false;
        bool game_pause = false;
        entt::entity camera_target = entt::null;
        Vec2 camera_target_pos = { 0.0f, 0.0f };
    };

    struct CompDialogPlayer
    {
        std::string dialog_name;
        size_t dialogue_index = 0;
        int dialogue_ticks = 0;
        bool game_pause = false;
    };

    struct CompRolePick 
    {
        float range = 100.0f;
        std::vector<std::string> pick_types;
    };

    struct CompNpcPatrol 
    {
        Vec2 origin_pos;
        float patrol_radius;
    };

    struct CompBehavior
    {
        float vision_dis = 300.0f;
        std::shared_ptr<bevtree::BehaviorTree> bevtree = nullptr;
    };

    struct CompPickable 
    {
        int amount = 0;
        std::string effect;
        std::string funcs;
        int use_ticks = 1000;
        bool pick_use = false;

        bool picked = false;
        tweeny::tween<float, float> tween;
    };

    struct CompDragging 
    {
        Vec2 origin_pos;
        Vec2 tip_pos;
        Vec2 tip_size;
        Color ground_color = Color::LightRed;
        Color border_color = Color::Red;
        float border_size = 1.0f;
    };

    struct CompSkyEffect
    {
        Color color;

        tweeny::tween<float> tween;
    };

    struct CompSpawner
    {
        std::string npc;

        float radius = 100.0f;
        int interval = 1000;

        int min_count = 1; // spawn immediately when npc_count < min_count
        int max_count = 3; // stop spawn where npc_count >= max_count

        int64_t cur_tick = 0;
        std::set<entt::entity> npc_set;
    };
    
    struct CompSpawnMe
    {
        entt::entity who_spawn_me;
    };

    struct CompCameraFollow
    {
        Vec2i dir;
    };

    inline ObjectType getObjectType(const std::string& npctype) 
    {
        if (npctype == "item") return ObjectType::Item;
        if (npctype == "npc") return ObjectType::Role;
        if (npctype == "block") return ObjectType::Block;
        if (npctype == "spawner") return ObjectType::Spawner;
        if (npctype == "StartPoint" || npctype == "starter") return ObjectType::StartPoint;
        if (npctype == "other") return ObjectType::Other;

        return ObjectType::Other;
    };

    inline RoleRank getRoleRank(const std::string& rank)
    {
        if (rank == "chief") return RoleRank::Chief;
        if (rank == "adviser") return RoleRank::Adviser;

        return RoleRank::Soldier;
    };

    inline const char* getRoleRankName(RoleRank rank)
    {
        if (rank == RoleRank::Chief) return "chief";
        if (rank == RoleRank::Adviser) return "adviser";

        return "soldier";
    };

    inline RoleProfession getRoleProfession(const std::string& profession)
    {
        if (profession == "warrior") return RoleProfession::Warrior;
        if (profession == "shooter") return RoleProfession::Shooter;
        if (profession == "wizard") return RoleProfession::Wizard;
        if (profession == "knight") return RoleProfession::Knight;
        if (profession == "marine") return RoleProfession::Marine;
        if (profession == "medic") return RoleProfession::Medic;
        if (profession == "artisan") return RoleProfession::Artisan;

        return RoleProfession::Warrior;
    };

    inline CampSide getCampSide(const std::string& side)
    {
        if (side == "official") return CampSide::Officer;
        if (side == "civilian") return CampSide::Civilian;
        if (side == "rebel") return CampSide::Rebel;
        if (side == "gangster") return CampSide::Gangster;

        return CampSide::None;
    };

}
