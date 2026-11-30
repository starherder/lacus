#include "comp_effect.h"

#include "game/ecs/comp_fight.h"
#include "game/scene/game_context.h"
#include "game/scene/game_scene.h"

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

    Color toColor(const std::vector<float>& values)
    {
        if (values.size() < 3)
        {
            return Color::White;
        }

        int alpha = values.size() >= 4 ? (int)values[3] : 255;
        return Color((int)values[0], (int)values[1], (int)values[2], alpha);
    }

    EffectUniquePtr createSubEffect(const std::string& type, entt::entity ent)
    {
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
}

namespace game
{
    // ------------------------------------------------------------------
    // EffectAudio
    // ------------------------------------------------------------------

    void EffectAudio::fromJson(const nJson& json)
    {
        _audioFile = stringValueOf(json);
        _started = false;
        _finished = false;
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
        _particleName = stringValueOf(json);
        _during = std::max(0, json.value("during", 0));
        _started = false;
        _finished = false;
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
            _finished = true;
        }

        if (_during > 0 && _elapsed >= (float)_during)
        {
            _finished = true;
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

    // ------------------------------------------------------------------
    // EffectLightning
    // ------------------------------------------------------------------

    EffectLightning::~EffectLightning()
    {
        destroyDisplay();
    }

    void EffectLightning::fromJson(const nJson& json)
    {
        _color = Color::parseHexString(json.value("color", std::string("#CCCCFFFF")));
        _displace = json.value("displace", 50.0f);
        _thickness = json.value("thickness", 3.0f);
        _during = std::max(1, json.value("during", 500));
        _elapsed = 0.0f;
        _started = false;
        _finished = false;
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
            context()->painter().makeLightningData(disp.data, targetTrans->position, ownerTrans->position, _displace);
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
            destroyDisplay();
            _finished = true;
        }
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
        _delta = toVec2(valueOf(json));
        _during = std::max(1, json.value("during", 500));
        _ease = json.value("tween", std::string());
        _started = false;
        _finished = false;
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
            _startPos = trans->position;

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
        trans->position = _startPos + Vec2{ dx, dy };

        if (_tween.progress() >= 1.0f)
        {
            _finished = true;
        }
    }

    // ------------------------------------------------------------------
    // EffectScale
    // ------------------------------------------------------------------

    void EffectScale::fromJson(const nJson& json)
    {
        _to = toVec2(valueOf(json), Vec2{ 1.0f, 1.0f });
        _during = std::max(1, json.value("during", 500));
        _ease = json.value("tween", std::string());
        _started = false;
        _finished = false;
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

            _tween = tweeny::from(trans->scale.x, trans->scale.y)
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
            _finished = true;
        }
    }

    // ------------------------------------------------------------------
    // EffectRotate
    // ------------------------------------------------------------------

    void EffectRotate::fromJson(const nJson& json)
    {
        // 配置里按角度写单个值，内部统一用弧度（与 drawTexTile 的 radian 一致）
        auto values = valueOf(json);
        const float degrees = values.empty() ? 0.0f : values[0];
        _to = glm::radians(degrees);
        _during = std::max(1, json.value("during", 500));
        _ease = json.value("tween", std::string());
        _started = false;
        _finished = false;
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

            _tween = tweeny::from(trans->rotation.x)
                         .to(_to)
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
            _finished = true;
        }
    }

    // ------------------------------------------------------------------
    // EffectColor
    // ------------------------------------------------------------------

    void EffectColor::fromJson(const nJson& json)
    {
        _to = toColor(valueOf(json));
        _during = std::max(1, json.value("during", 500));
        _ease = json.value("tween", std::string());
        _started = false;
        _finished = false;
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
            _finished = true;
        }
    }

    // ------------------------------------------------------------------
    // EffectAlpha
    // ------------------------------------------------------------------

    void EffectAlpha::fromJson(const nJson& json)
    {
        // value 为 0~255 的目标透明度
        auto values = valueOf(json);
        float alpha = values.empty() ? 255.0f : values[0];
        _to = std::clamp(alpha, 0.0f, 255.0f) / 255.0f;

        _during = std::max(1, json.value("during", 500));
        _ease = json.value("tween", std::string());
        _started = false;
        _finished = false;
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
            _finished = true;
        }
    }

    // ------------------------------------------------------------------

    // ------------------------------------------------------------------
    // IEffect：组合与调度
    // ------------------------------------------------------------------

    void IEffect::update(float seconds)
    {
        updateSubEffects(seconds);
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

    void IEffect::updateSubEffects(float seconds)
    {
        if (_allDone)
        {
            return;
        }

        if (_subEffects.empty())
        {
            _allDone = true;
            return;
        }

        if (_order == EffectOrder::Sequence)
        {
            // 依次执行：当前子特效完成后才开始下一个
            while (_subIndex < _subEffects.size())
            {
                auto& sub = _subEffects[_subIndex];
                sub->update(seconds);

                if (!sub->done())
                {
                    return;
                }

                _subIndex++;
            }

            _allDone = true;
            return;
        }

        // 并行执行：所有子特效同时更新，全部完成或到 during 结束
        _groupElapsed += seconds * 1000.0f;

        bool allDone = true;
        for (auto& sub : _subEffects)
        {
            if (sub->done())
            {
                continue;
            }

            sub->update(seconds);

            if (!sub->done())
            {
                allDone = false;
            }
        }

        if (allDone)
        {
            _allDone = true;
        }

        if (_groupDuring > 0 && _groupElapsed >= (float)_groupDuring)
        {
            _allDone = true;
        }
    }

    void IEffect::fromJson(const nJson& json)
    {
        if (!json.is_object())
        {
            return;
        }

        const std::string order = json.value("order", std::string());
        if (order == "parallel")
        {
            _order = EffectOrder::Parallel;
        }

        // 顶层：sub_N 之间按 _order 执行；数组内部或 group 内部并行
        for (auto& [key, value] : json.items())
        {
            if (key == "name" || key == "desc" || key == "order" || key == "during")
            {
                continue;
            }

            if (value.is_array())
            {
                addParallelList(value, 0);
            }
            else if (value.is_object())
            {
                addSubEffect(value);
            }
        }
    }

    void IEffect::addParallelList(const nJson& list, int duringMs)
    {
        if (!list.is_array())
        {
            return;
        }

        auto group = std::make_unique<IEffect>(_ownerEntity);
        group->setContext(_context);
        group->setTarget(_targetEntity);
        group->_order = EffectOrder::Parallel;
        group->_groupDuring = duringMs;

        for (auto& item : list)
        {
            group->addSubEffect(item);
        }

        if (group->_subEffects.empty())
        {
            return;
        }

        _subEffects.push_back(std::move(group));
    }

    void IEffect::addGroup(const nJson& json)
    {
        if (!json.is_object() || !json.contains("list") || !json["list"].is_array())
        {
            return;
        }

        auto group = std::make_unique<IEffect>(_ownerEntity);
        group->setContext(_context);
        group->setTarget(_targetEntity);
        group->_groupDuring = json.value("during", 0);

        const std::string order = json.value("order", std::string("parallel"));
        group->_order = (order == "sequence") ? EffectOrder::Sequence : EffectOrder::Parallel;

        for (auto& item : json["list"])
        {
            if (item.is_array())
            {
                group->addParallelList(item, 0);
            }
            else if (item.is_object())
            {
                group->addSubEffect(item);
            }
        }

        if (group->_subEffects.empty())
        {
            return;
        }

        _subEffects.push_back(std::move(group));
    }

    void IEffect::addSubEffect(const nJson& json)
    {
        if (!json.is_object())
        {
            return;
        }

        const std::string type = json.value("type", std::string());

        if (type == "group")
        {
            addGroup(json);
            return;
        }

        auto sub = createSubEffect(type, _ownerEntity);
        if (!sub)
        {
            LogWarn("Effect: unknown sub effect type ({}).", type);
            return;
        }

        sub->setContext(_context);
        sub->setTarget(_targetEntity);
        sub->fromJson(json);
        _subEffects.push_back(std::move(sub));
    }
}
