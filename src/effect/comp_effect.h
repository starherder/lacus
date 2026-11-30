#pragma once

#include "entt/entt.hpp"
#include "engine/wrapper.h"
#include "engine/texture.h"

#include "tweeny/tweeny.h"
#include "particle/particle_manager.h"
#include "game/ecs/comm_comp.h"
#include "nlohmann/json_fwd.hpp"

/*
readme:

    一个特效(Effect)由多个子特效组成。
    多个子特效按照设定的Order顺序或者并行执行

    每种子特效提供从json配置创建的方法，和update方法，部分特效需要使用tween来插值和定时。

    Effect的json配置类似：
    {
        "name" : "test",
        "order" : "sequence",
        "sub_effects":[
            {
                "name": "sub1",
                "type": "scale",
                "from": 1.0,
                "to": 0.5,
                "during": 500
            },
            {
                "name": "sub2",
                "type": "alpha",
                "from": 1.0,
                "to": 0.5,
                "during": 300
            },
        ]
    }

    意思是将当前entity的尺寸从1.0缩放到0.5，用时500毫秒，然后将alpha从1.0减少到0.5，用时300ms。

    当EffectSystem收到EvtCreateEffect事件时，
    根据name和actor，调用EffectManager中接口，创建出特效组件加到actor上.
    EffectSystem的update方法负责驱动所有特效的update

    子特效类型有 移动、缩放、抖动、旋转、透明度变化、颜色渐变、粒子、声音等等
*/

namespace game
{
    using nJson = nlohmann::json;

    class GameContext;

    enum class EffectOrder
    {
        Sequence,
        Parallel,
    };

    // 特效对实体渲染的覆盖：颜色替换和透明度乘子
    // 由 color/alpha 类特效写入，渲染时叠加，特效结束后由 EffectSystem 移除
    struct CompEffectTint
    {
        bool override_color = false;
        Color color = Color::White;
        float alpha_mul = 1.0f;
    };

    // 特效基类：本身是一个特效容器，按 _order 驱动 _subEffects
    // 根节点直接使用基类（只负责组合），具体行为由子类实现
    class IEffect
    {
    public:
        IEffect(entt::entity ent) : _entity(ent) { }
        virtual ~IEffect() = default;

        IEffect() = delete;
        IEffect(const IEffect&) = delete;
        IEffect& operator=(const IEffect&) = delete;

        // 由 EffectManager 创建后注入上下文
        void setContext(GameContext* context) { _context = context; }
        GameContext* context() const { return _context; }

        // 默认实现：驱动子特效；子类重写时执行自身行为
        virtual void update(float seconds);

        // 默认实现：解析 sub_N 子特效配置；子类重写时解析自身配置
        virtual void fromJson(const nJson& json);

        // 子特效全部结束（或并行组到达 during）时为 true
        virtual bool done() const { return _allDone; }

        // 递归遍历所有指定类型的子特效
        template<typename T, typename Func>
        void forEachSubEffect(Func&& func)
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

    protected:
        // 按 _order 驱动子特效
        void updateSubEffects(float seconds);

        // 按 type 创建一个子特效挂到当前特效上
        void addSubEffect(const nJson& json);

        // 并行子组：数组或 group.list，duringMs 大于 0 时到点强制结束
        void addParallelList(const nJson& list, int duringMs);

    protected:
        std::vector<std::unique_ptr<IEffect>> _subEffects;

        EffectOrder _order = EffectOrder::Sequence;

        entt::entity _entity;

        GameContext* _context = nullptr;

    private:
        size_t _subIndex = 0;
        int _groupDuring = 0;
        float _groupElapsed = 0.0f;
        bool _allDone = false;
    };


    struct CompEffect
    {
        std::string name;
        std::unique_ptr<IEffect> effect = nullptr;
    };


    class EffectAudio : public IEffect
    {
    public:
        EffectAudio(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectAudio() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        bool done() const override { return _finished; }

    private:
        std::string _audioFile;

        bool _started = false;
        bool _finished = false;
    };


    class EffectParticle : public IEffect
    {
    public:
        EffectParticle(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectParticle() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        bool done() const override { return _finished; }

    private:
        std::string _particleName;

        int _during = 0;
        float _elapsed = 0.0f;

        bool _started = false;
        bool _finished = false;

        particle::ParticlePtr _particle = nullptr;
    };


    class EffectMotion : public IEffect
    {
    public:
        EffectMotion(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectMotion() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        bool done() const override { return _finished; }

        // 设置位移方向，位移按该方向旋转
        void setDirection(const Vec2& dir);

    private:
        Vec2 _delta;
        Vec2 _startPos;

        // 位移方向，默认 +x；调用 setDirection 后按给定方向旋转位移
        Vec2 _direction = {1.0f, 0.0f};
        bool _hasDirection = false;

        int _during = 0;
        std::string _ease;

        bool _started = false;
        bool _finished = false;

        tweeny::tween<float, float> _tween;
    };


    class EffectScale : public IEffect
    {
    public:
        EffectScale(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectScale() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        bool done() const override { return _finished; }

    private:
        Vec2 _to = {1.0f, 1.0f};

        int _during = 0;
        std::string _ease;

        bool _started = false;
        bool _finished = false;

        tweeny::tween<float, float> _tween;
    };


    class EffectRotate : public IEffect
    {
    public:
        EffectRotate(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectRotate() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        bool done() const override { return _finished; }

    private:
        // 目标角度（弧度），配置里写单个角度值
        float _to = 0.0f;

        int _during = 0;
        std::string _ease;

        bool _started = false;
        bool _finished = false;

        tweeny::tween<float> _tween;
    };


    // 颜色渐变：value 为 r,g,b,a
    class EffectColor : public IEffect
    {
    public:
        EffectColor(entt::entity ent) : IEffect(ent) { }
        virtual ~EffectColor() { }

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        bool done() const override { return _finished; }

    private:
        Color _to = Color::White;

        int _during = 0;
        std::string _ease;

        bool _started = false;
        bool _finished = false;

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

        bool done() const override { return _finished; }

    private:
        float _to = 1.0f;

        int _during = 0;
        std::string _ease;

        bool _started = false;
        bool _finished = false;

        tweeny::tween<float> _tween;
    };
}
