#pragma once

#include "entt/entt.hpp"
#include "engine/wrapper.h"
#include "engine/texture.h"

#include "tweeny/tweeny.h"
#include "particle/particle_manager.h"
#include "game/ecs/comm_comp.h"
#include "nlohmann/json_fwd.hpp"

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace game
{
    using nJson = nlohmann::json;
    class GameContext;
    class IEffect;
    using EffectUniquePtr = std::unique_ptr<IEffect>;

    // 特效对实体渲染的覆盖：颜色替换和透明度乘子
    // 由 color/alpha 类特效写入，渲染时叠加，特效结束后由 EffectSystem 移除
    struct CompEffectTint
    {
        bool override_color = false;
        Color color = Color::White;
        float alpha_mul = 1.0f;
    };

    // 特效组件
    struct CompEffect
    {
        // 每个元素是一个特效实例，名字保存在 IEffect::name() 里
        std::vector<std::shared_ptr<IEffect>> effects;
    };


    // 特效基类：保存通用上下文、目标和生命周期状态
    class IEffect
    {
        using EventHandler = std::function<void(const std::string&, int)>;
        using EventHandlerList = std::vector<EventHandler>;
    public:
        IEffect(entt::entity ent) : _ownerEntity(ent) { }
        virtual ~IEffect() = default;

        IEffect() = delete;
        IEffect(const IEffect&) = delete;
        IEffect& operator=(const IEffect&) = delete;

        void setContext(GameContext* context);
        GameContext* context() const { return _context; }

        void setTarget(entt::entity target);

        void setName(std::string name) { _name = std::move(name); }
        const std::string& name() const { return _name; }

        // 开始播放（重置运行状态）
        virtual void start();

        // 强制结束：回滚到初值并标记完成
        virtual void stop();

        void load(const nJson& json) { fromJson(json); init(); }

        virtual void update(float seconds);

        bool isLoop() const { return _loop; }
        virtual bool isFinished() const { return _finished; }

        bool destroyOwnerOnFinish() const { return _destroyOwnerOnFinish; }

        template<typename T, typename Func>
        void forEachSubEffect(Func&& func);

        // 加事件回调
        void addEventHandler(const std::string& event, EventHandler func);

        // 推进事件计时并触发到点的事件（由 EffectSystem 每帧调用）
        void tickEvents(float seconds);

    protected:
        virtual void fromJson(const nJson& json);
        virtual void init();

        // 回滚自身状态（stop / 提前移除时调用）
        virtual void onStop() { }

        void resetState();
        void finish();

        friend class EffectGroup;

    protected:
        std::vector<EffectUniquePtr> _subEffects;

        // 配置的事件（事件名 + 触发时间 ms）及已触发标记
        std::vector<std::pair<std::string, int>> _events;
        std::vector<bool> _eventTriggered;
        float _elapsedMs = 0.0f;

        std::map<std::string, EventHandlerList> _eventHandlers;

        std::string _name;

        entt::entity _ownerEntity;
        entt::entity _targetEntity = entt::null;

        GameContext* _context = nullptr;
        bool _loop = false;
        bool _destroyOwnerOnFinish = false;

        bool _started = false;
        bool _finished = false;
    };

    template<typename T, typename Func>
    void IEffect::forEachSubEffect(Func&& func)
    {
        for (auto& sub : _subEffects)
        {
            if (!sub)
            {
                continue;
            }

            if (auto* found = dynamic_cast<T*>(sub.get()))
            {
                func(found);
            }

            sub->forEachSubEffect<T>(func);
        }
    }

    EffectUniquePtr createEffectByType(const std::string& type, entt::entity ent);

    // 特效组
    class EffectGroup : public IEffect
    {
    public:
        // 并发或者顺序渲染
        enum class EffectOrder
        {
            Sequence,
            Parallel,
        };

    public:
        EffectGroup(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectGroup() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;
        void init() override;

        void start() override;

        void onStop() override;

    private:
        void addSubEffect(const nJson& json);
        void updateSequence(float seconds);
        void updateParallel(float seconds);

        EffectOrder _order = EffectOrder::Sequence;
        size_t _subIndex = 0;
        int _during = 0;
        float _elapsed = 0.0f;
    };

    // 音效
    class EffectAudio : public IEffect
    {
    public:
        EffectAudio(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectAudio() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

    private:
        std::string _audioFile;
    };

    // 粒子
    class EffectParticle : public IEffect
    {
    public:
        EffectParticle(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectParticle() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        void onStop() override;

    private:
        std::string _particleName;

        int _during = 0;
        float _elapsed = 0.0f;

        particle::ParticlePtr _particle = nullptr;
    };

    // 闪电
    class EffectLightning : public IEffect
    {
    public:
        EffectLightning(entt::entity ent) : IEffect(ent) { }
        ~EffectLightning() override;

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        void onStop() override;

    private:
        void destroyDisplay();

        Color _color = { 200, 200, 255, 200 };
        float _displace = 50.0f;
        float _thickness = 3.0f;
        int _during = 500;
        float _elapsed = 0.0f;

        entt::entity _displayEntity = entt::null;
    };

    // 移动
    class EffectMotion : public IEffect
    {
    public:
        EffectMotion(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectMotion() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        // 提前移除时把视觉偏移回滚到起始值
        void onStop() override;

    private:
        Vec2 _delta;

        // 本特效已经加到 visual_offset 上的量，用于增量叠加和回滚
        Vec2 _applied;

        int _during = 0;
        std::string _ease;

        tweeny::tween<float, float> _tween;
    };

    // 缩放
    class EffectScale : public IEffect
    {
    public:
        EffectScale(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectScale() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;
        void start() override;

        void onStop() override;

    private:
        Vec2 _origin = {1.0f, 1.0f};
        Vec2 _from = {1.0f, 1.0f};
        Vec2 _to = {1.0f, 1.0f};

        int _during = 0;
        std::string _ease;

        tweeny::tween<float, float> _tween;
    };

    // 旋转
    class EffectRotate : public IEffect
    {
    public:
        EffectRotate(entt::entity ent) : IEffect(ent) { }
        ~EffectRotate() override;

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        void start() override;

        void onStop() override;

    private:
        // 目标角度（弧度），配置里写单个角度值
        float _to = 0.0f;
        bool _relative = false;
        bool _reset = false;
        float _origin = 0.0f;
        bool _hasOrigin = false;

        int _during = 0;
        std::string _ease;

        tweeny::tween<float> _tween;
    };


    // 随机染色
    class EffectRandomColor : public IEffect
    {
    public:
        EffectRandomColor(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectRandomColor() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        void start() override;

        void onStop() override;

    private:
        Color _originColor = Color::White;
        bool _originOverride = false;

        int _interval = 120;
        int _during = 0;
        float _elapsed = 0.0f;
        float _intervalElapsed = 0.0f;
        int _alpha = 255;
    };


    // 颜色渐变：value 为 r,g,b,a
    class EffectColor : public IEffect
    {
    public:
        EffectColor(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectColor() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        void start() override;

        void onStop() override;

    private:
        Color _originColor = Color::White;
        bool _originOverride = false;

        Color _to = Color::White;

        int _during = 0;
        std::string _ease;

        tweeny::tween<float, float, float, float> _tween;
    };


    // 透明度渐变：value 为 0~255 的目标透明度
    class EffectAlpha : public IEffect
    {
    public:
        EffectAlpha(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectAlpha() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        void start() override;

        void onStop() override;

    private:
        float _originAlpha = 1.0f;

        float _to = 1.0f;

        int _during = 0;
        std::string _ease;

        tweeny::tween<float> _tween;
    };
}
