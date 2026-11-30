#pragma once

#include "entt/entt.hpp"
#include "engine/wrapper.h"
#include "engine/texture.h"

#include "tweeny/tweeny.h"
#include "particle/particle_manager.h"
#include "game/ecs/comm_comp.h"
#include "nlohmann/json_fwd.hpp"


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
        std::string name;
        EffectUniquePtr effect = nullptr;
    };

    // 并发或者顺序渲染
    enum class EffectOrder
    {
        Sequence,
        Parallel,
    };

    // 特效基类：本身是一个特效容器，按 _order 驱动 _subEffects
    // 根节点直接使用基类（只负责组合），具体行为由子类实现
    class IEffect
    {
    public:
        IEffect(entt::entity ent) : _ownerEntity(ent) { }
        virtual ~IEffect() = default;

        IEffect() = delete;
        IEffect(const IEffect&) = delete;
        IEffect& operator=(const IEffect&) = delete;

        // 由 EffectManager 创建后注入上下文
        void setContext(GameContext* context) { _context = context; }
        GameContext* context() const { return _context; }

        // 由 EffectManager 创建后注入目标实体，需要朝向目标的子特效可使用
        void setTarget(entt::entity target);

        // 默认实现：驱动子特效；子类重写时执行自身行为
        virtual void update(float seconds);

        // 默认实现：解析 sub_N 子特效配置；子类重写时解析自身配置
        virtual void fromJson(const nJson& json);

        // 子特效全部结束（或并行组到达 during）时为 true
        virtual bool done() const { return _allDone; }

        // 递归遍历所有指定类型的子特效
        template<typename T, typename Func>
        void forEachSubEffect(Func&& func);

    protected:
        // 按 _order 驱动子特效
        void updateSubEffects(float seconds);

        // 按 type 创建一个子特效挂到当前特效上
        void addSubEffect(const nJson& json);

        // 并行子组：数组或 group.list，duringMs 大于 0 时到点强制结束
        void addParallelList(const nJson& list, int duringMs);

        // 子组：默认并行，配置 order = sequence 时顺序执行
        void addGroup(const nJson& json);

    protected:
        std::vector<EffectUniquePtr> _subEffects;

        EffectOrder _order = EffectOrder::Sequence;

        entt::entity _ownerEntity;
        entt::entity _targetEntity = entt::null;

        GameContext* _context = nullptr;

    private:
        size_t _subIndex = 0;
        int _groupDuring = 0;
        float _groupElapsed = 0.0f;
        bool _allDone = false;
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

    // 音效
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

    // 粒子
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

    // 闪电
    class EffectLightning : public IEffect
    {
    public:
        EffectLightning(entt::entity ent) : IEffect(ent) { }
        ~EffectLightning() override;

        void update(float seconds) override;

        void fromJson(const nJson& json) override;

        bool done() const override { return _finished; }

    private:
        void destroyDisplay();

        Color _color = { 200, 200, 255, 200 };
        float _displace = 50.0f;
        float _thickness = 3.0f;
        int _during = 500;
        float _elapsed = 0.0f;

        bool _started = false;
        bool _finished = false;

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

        bool done() const override { return _finished; }

    private:
        Vec2 _delta;
        Vec2 _startPos;

        int _during = 0;
        std::string _ease;

        bool _started = false;
        bool _finished = false;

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

        bool done() const override { return _finished; }

    private:
        Vec2 _to = {1.0f, 1.0f};

        int _during = 0;
        std::string _ease;

        bool _started = false;
        bool _finished = false;

        tweeny::tween<float, float> _tween;
    };

    // 旋转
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
