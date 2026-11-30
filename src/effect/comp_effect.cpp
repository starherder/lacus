#include "comp_effect.h"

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

    std::unique_ptr<IEffect> createSubEffect(const std::string& type, entt::entity ent)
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

            if (auto* trans = registry.try_get<CompTransform>(_entity))
            {
                _particle->setOwnerPos(trans->position + trans->visual_offset);
            }

            auto& compParticle = registry.emplace_or_replace<CompBindParticle>(_entity);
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

            if (auto* compParticle = registry.try_get<CompBindParticle>(_entity))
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

        auto* trans = context()->registry().try_get<CompTransform>(_entity);
        if (!trans)
        {
            _finished = true;
            return;
        }

        if (!_started)
        {
            _started = true;
            _startPos = trans->position;

            // 设置了方向时，把局部位移旋转到该方向
            Vec2 delta = _delta;
            if (_hasDirection)
            {
                delta = { _direction.x * _delta.x - _direction.y * _delta.y,
                          _direction.y * _delta.x + _direction.x * _delta.y };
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

    void EffectMotion::setDirection(const Vec2& dir)
    {
        const float len = std::sqrt(dir.x * dir.x + dir.y * dir.y);
        if (len < 1e-6f)
        {
            return;
        }

        _direction = { dir.x / len, dir.y / len };
        _hasDirection = true;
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

        auto* trans = context()->registry().try_get<CompTransform>(_entity);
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

        auto* trans = context()->registry().try_get<CompTransform>(_entity);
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

        auto* tint = registry.try_get<CompEffectTint>(_entity);
        if (!tint)
        {
            tint = &registry.emplace<CompEffectTint>(_entity);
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

        auto* tint = registry.try_get<CompEffectTint>(_entity);
        if (!tint)
        {
            tint = &registry.emplace<CompEffectTint>(_entity);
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

        auto group = std::make_unique<IEffect>(_entity);
        group->setContext(_context);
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

    void IEffect::addSubEffect(const nJson& json)
    {
        if (!json.is_object())
        {
            return;
        }

        const std::string type = json.value("type", std::string());

        if (type == "group")
        {
            if (json.contains("list"))
            {
                addParallelList(json["list"], json.value("during", 0));
            }

            return;
        }

        auto sub = createSubEffect(type, _entity);
        if (!sub)
        {
            LogWarn("Effect: unknown sub effect type ({}).", type);
            return;
        }

        sub->setContext(_context);
        sub->fromJson(json);
        _subEffects.push_back(std::move(sub));
    }
}