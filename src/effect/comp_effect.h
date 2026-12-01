#pragma once

#include "entt/entt.hpp"
#include "engine/wrapper.h"
#include "engine/texture.h"

#include "tweeny/tweeny.h"
#include "particle/particle_manager.h"
#include "game/ecs/comm_comp.h"
#include "nlohmann/json_fwd.hpp"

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

    struct EffectInstance
    {
        EffectInstance() = default;
        EffectInstance(std::string effectName, std::shared_ptr<IEffect> effectPtr)
            : name(std::move(effectName)), effect(std::move(effectPtr))
        {
        }

        EffectInstance(const EffectInstance&) = default;
        EffectInstance& operator=(const EffectInstance&) = default;
        EffectInstance(EffectInstance&&) noexcept = default;
        EffectInstance& operator=(EffectInstance&&) noexcept = default;

        std::string name;
        std::shared_ptr<IEffect> effect = nullptr;
    };

    // 特效组件
    struct CompEffect
    {
        std::vector<EffectInstance> effects;
    };


    // 特效基类：保存通用上下文、目标和生命周期状态
    class IEffect
    {
    public:
        IEffect(entt::entity ent) : _ownerEntity(ent) { }
        virtual ~IEffect() = default;

        IEffect() = delete;
        IEffect(const IEffect&) = delete;
        IEffect& operator=(const IEffect&) = delete;

        void setContext(GameContext* context);
        GameContext* context() const { return _context; }

        void setTarget(entt::entity target);

        virtual void update(float seconds);

        virtual void fromJson(const nJson& json);
        virtual void applyInitialState();

        virtual bool done() const { return _finished; }

        bool loop() const { return _loop; }
        bool destroyOwnerOnFinish() const { return _destroyOwnerOnFinish; }

        template<typename T, typename Func>
        void forEachSubEffect(Func&& func);

    protected:
        void resetState();
        void finish() { _finished = true; }

    protected:
        std::vector<EffectUniquePtr> _subEffects;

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
        void applyInitialState() override;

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

    private:
        Vec2 _delta;
        Vec2 _startPos;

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
        void applyInitialState() override;

    private:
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

    private:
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

    private:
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

    private:
        float _to = 1.0f;

        int _during = 0;
        std::string _ease;

        tweeny::tween<float> _tween;
    };
}
