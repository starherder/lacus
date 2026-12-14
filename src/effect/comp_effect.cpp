#include "comp_effect.h"

#include "game/ecs/comp_fight.h"
#include "game/scene/game_context.h"
#include "game/scene/game_scene.h"
#include "utility/random.h"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
    using namespace game;

    // 不抛异常的数字解析，解析失败返回默认值
    float toFloat(const std::string& text, float defaultValue = 0.0f)
    {
        if (text.empty())
        {
            return defaultValue;
        }

        char* end = nullptr;
        float value = std::strtof(text.c_str(), &end);
        return (end == text.c_str()) ? defaultValue : value;
    }

    std::vector<float> parseFloats(const std::string& text)
    {
        std::vector<float> result;

        std::string token;
        for (char c : text)
        {
            if (c == ',')
            {
                if (!token.empty())
                {
                    result.push_back(toFloat(token));
                    token.clear();
                }
            }
            else if (c != ' ')
            {
                token.push_back(c);
            }
        }

        if (!token.empty())
        {
            result.push_back(toFloat(token));
        }

        return result;
    }

    // 读取 value：支持数字、数字数组，也兼容旧的 "1,2" 字符串写法
    std::vector<float> valueOf(const nJson& json)
    {
        std::vector<float> result;

        auto it = json.find("value");
        if (it == json.end())
        {
            return result;
        }

        const auto& value = *it;

        if (value.is_number())
        {
            result.push_back(value.get<float>());
            return result;
        }

        if (value.is_string())
        {
            return parseFloats(value.get<std::string>());
        }

        if (value.is_array())
        {
            for (const auto& item : value)
            {
                if (item.is_number())
                {
                    result.push_back(item.get<float>());
                }
                else if (item.is_string())
                {
                    auto sub = parseFloats(item.get<std::string>());
                    result.insert(result.end(), sub.begin(), sub.end());
                }
            }
        }

        return result;
    }

    std::string stringValueOf(const nJson& json)
    {
        auto it = json.find("value");
        if (it == json.end() || !it->is_string())
        {
            return std::string();
        }

        return it->get<std::string>();
    }

    Vec2 toVec2(const std::vector<float>& values, const Vec2& defaultValue = { 0.0f, 0.0f })
    {
        if (values.empty())
        {
            return defaultValue;
        }

        if (values.size() == 1)
        {
            return { values[0], values[0] };
        }

        return { values[0], values[1] };
    }

    Vec2 vec2FieldOf(const nJson& json, const char* name, const Vec2& defaultValue = { 0.0f, 0.0f })
    {
        auto it = json.find(name);
        if (it == json.end())
        {
            return defaultValue;
        }

        nJson field;
        field["value"] = *it;
        return toVec2(valueOf(field), defaultValue);
    }

    Color toColor(const std::vector<float>& values)
    {
        if (values.size() < 3)
        {
            return Color::White;
        }

        int alpha = values.size() >= 4 ? (int)values[3] : 255;
        return Color((int)values[0], (int)values[1], (int)values[2], alpha);
    }

}

namespace game
{
    EffectUniquePtr createEffectByType(const std::string& type, entt::entity ent)
    {
        if (type == "group")
        {
            return std::make_unique<EffectGroup>(ent);
        }

        if (type == "motion")
        {
            return std::make_unique<EffectMotion>(ent);
        }

        if (type == "scale")
        {
            return std::make_unique<EffectScale>(ent);
        }

        if (type == "rotate")
        {
            return std::make_unique<EffectRotate>(ent);
        }

        if (type == "color")
        {
            return std::make_unique<EffectColor>(ent);
        }

        if (type == "random_color")
        {
            return std::make_unique<EffectRandomColor>(ent);
        }

        if (type == "alpha")
        {
            return std::make_unique<EffectAlpha>(ent);
        }

        if (type == "audio")
        {
            return std::make_unique<EffectAudio>(ent);
        }

        if (type == "particle")
        {
            return std::make_unique<EffectParticle>(ent);
        }

        if (type == "lightning")
        {
            return std::make_unique<EffectLightning>(ent);
        }

        return nullptr;
    }

    // ------------------------------------------------------------------
    // IEffect
    // ------------------------------------------------------------------

    void IEffect::setContext(GameContext* context)
    {
        _context = context;
        for (auto& sub : _subEffects)
        {
            if (sub)
            {
                sub->setContext(context);
            }
        }
    }

    void IEffect::setTarget(entt::entity target)
    {
        _targetEntity = target;
        for (auto& sub : _subEffects)
        {
            if (sub)
            {
                sub->setTarget(target);
            }
        }
    }

    void IEffect::update(float seconds)
    {
    }

    void IEffect::fromJson(const nJson& json)
    {
        resetState();
        _loop = json.value("loop", false);
        _destroyOwnerOnFinish = json.value("destroy_owner_on_finish", false);

        // 解析事件：[ { "on_launch": 150 }, { "on_finish": 350 } ]
        _events.clear();
        auto eventsIt = json.find("events");
        if (eventsIt != json.end() && eventsIt->is_array())
        {
            for (const auto& item : *eventsIt)
            {
                if (!item.is_object())
                {
                    continue;
                }

                for (auto it = item.begin(); it != item.end(); ++it)
                {
                    if (it.value().is_number())
                    {
                        _events.emplace_back(it.key(), it.value().get<int>());
                    }
                }
            }
        }

        _eventTriggered.assign(_events.size(), false);
        _elapsedMs = 0.0f;
    }

    void IEffect::addEventHandler(const std::string& event, EventHandler func)
    {
        if (!func)
        {
            return;
        }

        _eventHandlers[event].push_back(std::move(func));
}

    void IEffect::tickEvents(float seconds)
    {
        if (_finished || !_started || _events.empty())
        {
            return;
        }

        _elapsedMs += seconds * 1000.0f;

        for (size_t i = 0; i < _events.size(); ++i)
        {
            if (_eventTriggered[i] || _elapsedMs < (float)_events[i].second)
            {
                continue;
            }

            _eventTriggered[i] = true;

            auto handlerIt = _eventHandlers.find(_events[i].first);
            if (handlerIt == _eventHandlers.end())
            {
                continue;
            }

            for (auto& handler : handlerIt->second)
            {
                if (handler)
                {
                    handler(_events[i].first, _events[i].second);
                }
            }
        }
    }

    void IEffect::init()
    {
    }

    void IEffect::start()
    {
        _started = false;
        _finished = false;
        _elapsedMs = 0.0f;
        _eventTriggered.assign(_events.size(), false);

        for (auto& sub : _subEffects)
        {
            if (sub)
            {
                sub->start();
            }
        }
    }

    void IEffect::stop()
    {
        onStop();

        _started = false;
        _finished = true;
    }

    void IEffect::finish()
    {
        if (_finished)
        {
            return;
        }

        onStop();
        _finished = true;
    }

    void IEffect::resetState()
    {
        _subEffects.clear();
        _started = false;
        _finished = false;
        _destroyOwnerOnFinish = false;
    }

    // ------------------------------------------------------------------
    // EffectGroup
    // ------------------------------------------------------------------

    void EffectGroup::fromJson(const nJson& json)
    {
        IEffect::fromJson(json);

        const std::string order = json.value("order", std::string("sequence"));
        _order = (order == "parallel") ? EffectOrder::Parallel : EffectOrder::Sequence;
        _during = std::max(0, json.value("during", 0));
        _elapsed = 0.0f;
        _subIndex = 0;

        auto effectsIt = json.find("effects");
        if (effectsIt == json.end() || !effectsIt->is_array())
        {
            LogWarn("EffectGroup: effect ({}) has no effects array.", json.value("name", std::string()));
            return;
        }

        for (const auto& item : *effectsIt)
        {
            addSubEffect(item);
        }
    }

    void EffectGroup::update(float seconds)
    {
        if (_finished)
        {
            return;
        }

        if (_subEffects.empty())
        {
            finish();
            return;
        }

        _elapsed += seconds * 1000.0f;

        if (_order == EffectOrder::Sequence)
        {
            updateSequence(seconds);
        }
        else
        {
            updateParallel(seconds);
        }

        if (_during > 0 && _elapsed >= (float)_during)
        {
            finish();
        }
    }

    void EffectGroup::init()
    {
        if (_subEffects.empty())
        {
            return;
        }

        if (_order == EffectOrder::Sequence)
        {
            if (_subEffects[_subIndex])
            {
                _subEffects[_subIndex]->init();
            }
            return;
        }

        for (auto& sub : _subEffects)
        {
            if (sub)
            {
                sub->init();
            }
        }
    }

    void EffectGroup::start()
    {
        _subIndex = 0;
        _elapsed = 0.0f;

        IEffect::start();
    }

    void EffectGroup::onStop()
    {
        for (auto& sub : _subEffects)
        {
            if (sub)
            {
                sub->stop();
            }
        }
    }

    void EffectGroup::addSubEffect(const nJson& json)
    {
        if (!json.is_object())
        {
            return;
        }

        const std::string type = json.value("type", std::string());
        auto sub = createEffectByType(type, _ownerEntity);
        if (!sub)
        {
            LogWarn("EffectGroup: unknown sub effect type ({}).", type);
            return;
        }

        sub->setContext(_context);
        sub->setTarget(_targetEntity);
        sub->fromJson(json);
        _subEffects.push_back(std::move(sub));
    }

    void EffectGroup::updateSequence(float seconds)
    {
        while (_subIndex < _subEffects.size())
        {
            auto& sub = _subEffects[_subIndex];
            if (sub && !sub->isFinished())
            {
                sub->update(seconds);
            }

            if (sub && !sub->isFinished())
            {
                return;
            }

            _subIndex++;
        }

        finish();
    }

    void EffectGroup::updateParallel(float seconds)
    {
        bool allDone = true;
        for (auto& sub : _subEffects)
        {
            if (!sub || sub->isFinished())
            {
                continue;
            }

            sub->update(seconds);

            if (!sub->isFinished())
            {
                allDone = false;
            }
        }

        if (allDone)
        {
            finish();
        }
    }

    // ------------------------------------------------------------------
    // EffectAudio
    // ------------------------------------------------------------------

    void EffectAudio::fromJson(const nJson& json)
    {
        IEffect::fromJson(json);
        _audioFile = stringValueOf(json);
    }

    void EffectAudio::update(float seconds)
    {
        if (_started)
        {
            return;
        }

        _started = true;

        if (context() && !_audioFile.empty())
        {
            const HashString key(_audioFile.c_str());

            // 音效需要先由资源加载进 AudioManager，没加载就跳过，避免刷错误日志
            if (context()->audioMgr().getSound(key))
            {
                context()->audioPlayer().playSound(key);
            }
            else
            {
                LogWarn("EffectAudio: sound ({}) NOT loaded.", _audioFile);
            }
        }

        _finished = true;
    }

    // ------------------------------------------------------------------
    // EffectParticle
    // ------------------------------------------------------------------

    void EffectParticle::fromJson(const nJson& json)
    {
        IEffect::fromJson(json);
        _particleName = stringValueOf(json);
        _during = std::max(0, json.value("during", 0));
        _elapsed = 0.0f;
    }

    void EffectParticle::update(float seconds)
    {
        if (_finished || !context())
        {
            _finished = true;
            return;
        }

        auto& registry = context()->registry();

        if (!_started)
        {
            _started = true;

            if (_particleName.empty())
            {
                _finished = true;
                return;
            }

            _particle = particle::ParticleManager::inst().createParticle(_particleName);
            if (!_particle)
            {
                LogError("EffectParticle: particle ({}) NOT found.", _particleName);
                _finished = true;
                return;
            }

            if (auto* trans = registry.try_get<CompTransform>(_ownerEntity))
            {
                _particle->setOwnerPos(trans->position + trans->visual_offset);
            }

            auto& compParticle = registry.emplace_or_replace<CompBindParticle>(_ownerEntity);
            compParticle.particle = _particle;
            compParticle.auto_destroy = false;

            _particle->start();
        }

        _elapsed += seconds * 1000.0f;

        // 粒子自然播完，或到达配置的持续时间
        if (_particle && !_particle->isPlaying())
        {
            finish();
        }

        if (_during > 0 && _elapsed >= (float)_during)
        {
            finish();
        }

        if (_finished && _particle)
        {
            _particle->stop();

            if (auto* compParticle = registry.try_get<CompBindParticle>(_ownerEntity))
            {
                if (compParticle->particle.get() == _particle.get())
                {
                    compParticle->particle.reset();
                }
            }

            _particle.reset();
        }
    }

    void EffectParticle::onStop()
    {
        if (!_particle)
        {
            return;
        }

        _particle->stop();

        if (context())
        {
            auto& registry = context()->registry();
            if (auto* compParticle = registry.try_get<CompBindParticle>(_ownerEntity))
            {
                if (compParticle->particle.get() == _particle.get())
                {
                    compParticle->particle.reset();
                }
            }
        }

        _particle.reset();
        _finished = true;
    }

    // ------------------------------------------------------------------
    // EffectLightning
    // ------------------------------------------------------------------

    EffectLightning::~EffectLightning()
    {
        destroyDisplay();
    }

    void EffectLightning::fromJson(const nJson& json)
    {
        IEffect::fromJson(json);
        _color = Color::parseHexString(json.value("color", std::string("#CCCCFFFF")));
        _displace = json.value("displace", 50.0f);
        _thickness = json.value("thickness", 3.0f);
        _during = std::max(1, json.value("during", 500));
        _elapsed = 0.0f;
        _displayEntity = entt::null;
    }

    void EffectLightning::update(float seconds)
    {
        if (_finished || !context())
        {
            destroyDisplay();
            _finished = true;
            return;
        }

        auto& registry = context()->registry();

        if (!_started)
        {
            _started = true;

            if (_targetEntity == entt::null || !registry.valid(_targetEntity))
            {
                _finished = true;
                return;
            }

            auto* ownerTrans = registry.try_get<CompTransform>(_ownerEntity);
            auto* targetTrans = registry.try_get<CompTransform>(_targetEntity);
            if (!ownerTrans || !targetTrans)
            {
                _finished = true;
                return;
            }

            _displayEntity = registry.create();

            CompLightningDisplay disp;
            disp.color = _color;
            disp.during = _during;
            disp.thickness = _thickness;
            context()->painter().makeLightningData(disp.data, ownerTrans->position, targetTrans->position, _displace);
            disp.source = _ownerEntity;
            disp.begin = ownerTrans->position;
            registry.emplace<CompLightningDisplay>(_displayEntity, disp);
        }

        _elapsed += seconds * 1000.0f;

        if (_displayEntity != entt::null && registry.valid(_displayEntity))
        {
            auto* display = registry.try_get<CompLightningDisplay>(_displayEntity);
            if (display)
            {
                const float ratio = std::clamp(1.0f - _elapsed / (float)_during, 0.0f, 1.0f);
                display->color = _color;
                display->color.a = (int)((float)_color.a * ratio);
            }
        }

        if (_elapsed >= (float)_during)
        {
            finish();
        }
    }

    void EffectLightning::onStop()
    {
        destroyDisplay();
        _finished = true;
    }

    void EffectLightning::destroyDisplay()
    {
        if (!context() || _displayEntity == entt::null)
        {
            _displayEntity = entt::null;
            return;
        }

        auto& registry = context()->registry();
        if (registry.valid(_displayEntity))
        {
            registry.destroy(_displayEntity);
        }

        _displayEntity = entt::null;
    }

    // ------------------------------------------------------------------
    // EffectMotion
    // ------------------------------------------------------------------

    void EffectMotion::fromJson(const nJson& json)
    {
        IEffect::fromJson(json);
        _delta = toVec2(valueOf(json));
        _during = std::max(1, json.value("during", 500));
        _ease = json.value("tween", std::string());
    }

    void EffectMotion::update(float seconds)
    {
        if (_finished || !context())
        {
            _finished = true;
            return;
        }

        auto* trans = context()->registry().try_get<CompTransform>(_ownerEntity);
        if (!trans)
        {
            _finished = true;
            return;
        }

        if (!_started)
        {
            _started = true;
            _applied = { 0.0f, 0.0f };

            Vec2 delta = _delta;

            if (_targetEntity != entt::null && context()->registry().valid(_targetEntity))
            {
                if (auto* targetTrans = context()->registry().try_get<CompTransform>(_targetEntity))
                {
                    Vec2 direction = targetTrans->position - trans->position;
                    const float len = std::sqrt(direction.x * direction.x + direction.y * direction.y);
                    if (len >= 1e-6f)
                    {
                        direction = { direction.x / len, direction.y / len };
                        delta = { direction.x * _delta.x - direction.y * _delta.y,
                                  direction.y * _delta.x + direction.x * _delta.y };
                    }
                }
            }

            _tween = tweeny::from(0.0f, 0.0f).to(delta.x, delta.y).during(_during);
            if (!_ease.empty())
            {
                _tween.via(_ease.c_str());
            }
        }

        _tween.step((int)(seconds * 1000.0f));

        auto [dx, dy] = _tween.peek();
        const Vec2 target = { dx, dy };

        // 增量叠加：只加本特效相对上一帧的增量，多个 motion 可以共存且与更新顺序无关
        // 逻辑坐标留给移动/寻路系统，这里只改视觉偏移
        trans->visual_offset += target - _applied;
        _applied = target;

        if (_tween.progress() >= 1.0f)
        {
            // 把自己加过的量减回去，避免留下残余位移
            trans->visual_offset -= _applied;
            _applied = { 0.0f, 0.0f };

            if (_loop)
            {
                _started = false;
            }
            else
            {
                finish();
            }
        }
    }

    void EffectMotion::onStop()
    {
        if (!_started || _finished)
        {
            return;
        }

        // 提前移除时把自己加过的视觉偏移减回去
        if (context())
        {
            if (auto* trans = context()->registry().try_get<CompTransform>(_ownerEntity))
            {
                trans->visual_offset -= _applied;
                _applied = { 0.0f, 0.0f };
            }
        }
    }

    // ------------------------------------------------------------------
    // EffectScale
    // ------------------------------------------------------------------

    void EffectScale::fromJson(const nJson& json)
    {
        IEffect::fromJson(json);
        _from = vec2FieldOf(json, "from", Vec2{ 1.0f, 1.0f });
        _to = vec2FieldOf(json, "to", Vec2{ 1.0f, 1.0f });
        _during = std::max(1, json.value("during", 500));
        _ease = json.value("tween", std::string());
    }

    void EffectScale::start()
    {
        if (context())
        {
            if (auto* trans = context()->registry().try_get<CompTransform>(_ownerEntity))
            {
                _origin = trans->scale;
            }
        }

        IEffect::start();
    }

    void EffectScale::onStop()
    {
        if (!context())
        {
            return;
        }

        auto* trans = context()->registry().try_get<CompTransform>(_ownerEntity);
        if (trans)
        {
            trans->scale = _origin;
        }
    }

    void EffectScale::update(float seconds)
    {
        if (_finished || !context())
        {
            _finished = true;
            return;
        }

        auto* trans = context()->registry().try_get<CompTransform>(_ownerEntity);
        if (!trans)
        {
            _finished = true;
            return;
        }

        if (!_started)
        {
            _started = true;

            trans->scale = _from;
            _tween = tweeny::from(_from.x, _from.y)
                         .to(_to.x, _to.y)
                         .during(_during);
            if (!_ease.empty())
            {
                _tween.via(_ease.c_str());
            }
        }

        _tween.step((int)(seconds * 1000.0f));

        auto [sx, sy] = _tween.peek();
        trans->scale = { sx, sy };

        if (_tween.progress() >= 1.0f)
        {
            if (_loop)
            {
                _started = false;
            }
            else
            {
                finish();
            }
        }
    }

    // ------------------------------------------------------------------
    // EffectRotate
    // ------------------------------------------------------------------

    EffectRotate::~EffectRotate()
    {
        if (!_reset || !context())
        {
            return;
        }

        auto* trans = context()->registry().try_get<CompTransform>(_ownerEntity);
        if (trans)
        {
            trans->rotation.x = _origin;
        }
    }

    void EffectRotate::start()
    {
        if (context())
        {
            if (auto* trans = context()->registry().try_get<CompTransform>(_ownerEntity))
            {
                _origin = trans->rotation.x;
                _hasOrigin = true;
            }
        }

        IEffect::start();
    }

    void EffectRotate::onStop()
    {
        if (!context() || !_hasOrigin)
        {
            return;
        }

        auto* trans = context()->registry().try_get<CompTransform>(_ownerEntity);
        if (trans)
        {
            trans->rotation.x = _origin;
        }
    }

    void EffectRotate::fromJson(const nJson& json)
    {
        IEffect::fromJson(json);
        _relative = json.value("relative", false);
        _reset = json.value("reset", false);
        _origin = 0.0f;
        _hasOrigin = false;

        // 配置里按角度写单个值，内部统一用弧度（与 drawTexTile 的 radian 一致）
        auto values = valueOf(json);
        const float degrees = values.empty() ? 0.0f : values[0];
        _to = glm::radians(degrees);
        _during = std::max(1, json.value("during", 500));
        _ease = json.value("tween", std::string());
    }

    void EffectRotate::update(float seconds)
    {
        if (_finished || !context())
        {
            _finished = true;
            return;
        }

        auto* trans = context()->registry().try_get<CompTransform>(_ownerEntity);
        if (!trans)
        {
            _finished = true;
            return;
        }

        if (!_started)
        {
            _started = true;
            if (!_hasOrigin)
            {
                _origin = trans->rotation.x;
                _hasOrigin = true;
            }

            const float to = _relative ? trans->rotation.x + _to : _to;
            _tween = tweeny::from(trans->rotation.x)
                         .to(to)
                         .during(_during);
            if (!_ease.empty())
            {
                _tween.via(_ease.c_str());
            }
        }

        _tween.step((int)(seconds * 1000.0f));

        trans->rotation.x = _tween.peek();

        if (_tween.progress() >= 1.0f)
        {
            if (_loop)
            {
                _started = false;
            }
            else
            {
                finish();
            }
        }
    }

    // ------------------------------------------------------------------
    // EffectRandomColor
    // ------------------------------------------------------------------

    void EffectRandomColor::fromJson(const nJson& json)
    {
        IEffect::fromJson(json);
        _loop = json.value("loop", true);
        _interval = std::max(1, json.value("interval", 120));
        _during = std::max(0, json.value("during", 0));
        _alpha = std::clamp(json.value("alpha", 255), 0, 255);
        _elapsed = 0.0f;
        _intervalElapsed = (float)_interval;
    }

    void EffectRandomColor::start()
    {
        if (context())
        {
            if (auto* tint = context()->registry().try_get<CompEffectTint>(_ownerEntity))
            {
                _originColor = tint->color;
                _originOverride = tint->override_color;
            }
        }

        IEffect::start();
    }

    void EffectRandomColor::onStop()
    {
        if (!context())
        {
            return;
        }

        auto* tint = context()->registry().try_get<CompEffectTint>(_ownerEntity);
        if (tint)
        {
            tint->color = _originColor;
            tint->override_color = _originOverride;
        }
    }

    void EffectRandomColor::update(float seconds)
    {
        if (_finished || !context())
        {
            _finished = true;
            return;
        }

        _elapsed += seconds * 1000.0f;
        _intervalElapsed += seconds * 1000.0f;

        auto& registry = context()->registry();
        auto* tint = registry.try_get<CompEffectTint>(_ownerEntity);
        if (!tint)
        {
            tint = &registry.emplace<CompEffectTint>(_ownerEntity);
        }

        if (_intervalElapsed >= (float)_interval)
        {
            _intervalElapsed = 0.0f;
            tint->override_color = true;
            tint->color = Color(utility::random(80, 255), utility::random(80, 255), utility::random(80, 255), _alpha);
        }

        if (_during > 0 && _elapsed >= (float)_during)
        {
            if (_loop)
            {
                _elapsed = 0.0f;
            }
            else
            {
                finish();
            }
        }
    }

    // ------------------------------------------------------------------
    // EffectColor
    // ------------------------------------------------------------------

    void EffectColor::fromJson(const nJson& json)
    {
        IEffect::fromJson(json);
        _to = toColor(valueOf(json));
        _during = std::max(1, json.value("during", 500));
        _ease = json.value("tween", std::string());
    }

    void EffectColor::start()
    {
        if (context())
        {
            if (auto* tint = context()->registry().try_get<CompEffectTint>(_ownerEntity))
            {
                _originColor = tint->color;
                _originOverride = tint->override_color;
            }
        }

        IEffect::start();
    }

    void EffectColor::onStop()
    {
        if (!context())
        {
            return;
        }

        auto* tint = context()->registry().try_get<CompEffectTint>(_ownerEntity);
        if (tint)
        {
            tint->color = _originColor;
            tint->override_color = _originOverride;
        }
    }

    void EffectColor::update(float seconds)
    {
        if (_finished || !context())
        {
            _finished = true;
            return;
        }

        auto& registry = context()->registry();

        auto* tint = registry.try_get<CompEffectTint>(_ownerEntity);
        if (!tint)
        {
            tint = &registry.emplace<CompEffectTint>(_ownerEntity);
        }

        if (!_started)
        {
            _started = true;

            const Color from = tint->color;
            _tween = tweeny::from((float)from.r, (float)from.g, (float)from.b, (float)from.a)
                         .to((float)_to.r, (float)_to.g, (float)_to.b, (float)_to.a)
                         .during(_during);
            if (!_ease.empty())
            {
                _tween.via(_ease.c_str());
            }
        }

        _tween.step((int)(seconds * 1000.0f));

        auto [r, g, b, a] = _tween.peek();
        tint->override_color = true;
        tint->color = Color((int)r, (int)g, (int)b, (int)a);

        if (_tween.progress() >= 1.0f)
        {
            if (_loop)
            {
                _started = false;
            }
            else
            {
                finish();
            }
        }
    }

    // ------------------------------------------------------------------
    // EffectAlpha
    // ------------------------------------------------------------------

    void EffectAlpha::fromJson(const nJson& json)
    {
        IEffect::fromJson(json);
        // value 为 0~255 的目标透明度
        auto values = valueOf(json);
        float alpha = values.empty() ? 255.0f : values[0];
        _to = std::clamp(alpha, 0.0f, 255.0f) / 255.0f;

        _during = std::max(1, json.value("during", 500));
        _ease = json.value("tween", std::string());
    }

    void EffectAlpha::start()
    {
        if (context())
        {
            if (auto* tint = context()->registry().try_get<CompEffectTint>(_ownerEntity))
            {
                _originAlpha = tint->alpha_mul;
            }
        }

        IEffect::start();
    }

    void EffectAlpha::onStop()
    {
        if (!context())
        {
            return;
        }

        auto* tint = context()->registry().try_get<CompEffectTint>(_ownerEntity);
        if (tint)
        {
            tint->alpha_mul = _originAlpha;
        }
    }

    void EffectAlpha::update(float seconds)
    {
        if (_finished || !context())
        {
            _finished = true;
            return;
        }

        auto& registry = context()->registry();

        auto* tint = registry.try_get<CompEffectTint>(_ownerEntity);
        if (!tint)
        {
            tint = &registry.emplace<CompEffectTint>(_ownerEntity);
        }

        if (!_started)
        {
            _started = true;

            _tween = tweeny::from(tint->alpha_mul).to(_to).during(_during);
            if (!_ease.empty())
            {
                _tween.via(_ease.c_str());
            }
        }

        _tween.step((int)(seconds * 1000.0f));

        tint->alpha_mul = _tween.peek();

        if (_tween.progress() >= 1.0f)
        {
            if (_loop)
            {
                _started = false;
            }
            else
            {
                finish();
            }
        }
    }

}
