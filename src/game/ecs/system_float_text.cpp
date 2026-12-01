#include "system_float_text.h"
#include "comp_fight.h"
#include "effect/effect_manager.h"
#include "game/game_config.h"

#include <algorithm>
#include <utility>

namespace game
{
    DeclareEcsSystem(FloatTextSystem, EcsPriority::Middle);

    FloatTextSystem::FloatTextSystem(GameContext& context) : EcsSystem(context)
    {
        _context.dispatcher().sink<EvtShowFloatText>().connect<&FloatTextSystem::onFloatTextStart>(this);
    }

    FloatTextSystem::~FloatTextSystem()
    {
    }

    std::vector<CompFightTextGlyph> FloatTextSystem::getFloatGlyphs(const EvtShowFloatText& e, Vec2& size)
    {
        std::vector<CompFightTextGlyph> glyphs;
        size = { 0.0f, 0.0f };

        std::string label;
        switch (e.type)
        {
        case FloatTextType::HP:
            label = "hp";
            break;
        case FloatTextType::LV:
            label = "exp";
            break;
        case FloatTextType::BUF:
            label = "buff";
            break;
        default:
            LogError("FloatTextSystem: unsupported float text type ({}).", (int)e.type);
            return glyphs;
        }

        const std::string prefix = e.val < 0 ? "red_" : "green_";
        const float gap = 2.0f;

        auto addGlyph = [&](const std::string& name) {
            const std::string tileName = "gizmo:" + prefix + name;
            auto* tile = _context.textureMgr().getCfgTexTile(tileName);
            if (!tile)
            {
                LogError("FloatTextSystem: glyph ({}) NOT found.", tileName);
                glyphs.clear();
                size = { 0.0f, 0.0f };
                return false;
            }

            const auto glyphSize = tile->rect().size();
            if (!glyphs.empty())
            {
                size.x += gap;
            }

            glyphs.push_back(CompFightTextGlyph{ tile, glyphSize });
            size.x += glyphSize.x;
            size.y = std::max(size.y, glyphSize.y);
            return true;
        };

        if (!addGlyph(label))
        {
            return glyphs;
        }

        const bool showValue = e.type != FloatTextType::BUF || e.val != 0;
        if (!showValue)
        {
            return glyphs;
        }

        if (e.val > 0 && !addGlyph("plus"))
        {
            return glyphs;
        }

        if (e.val < 0 && !addGlyph("minus"))
        {
            return glyphs;
        }

        int value = e.val < 0 ? -e.val : e.val;
        for (char ch : std::to_string(value))
        {
            if (!addGlyph(std::format("digit_{}", ch)))
            {
                return glyphs;
            }
        }

        return glyphs;
    }

    void FloatTextSystem::onFloatTextStart(const EvtShowFloatText& e)
    {
        const auto& effect = _context.gameConfig().float_text.effect;
        if (effect.empty())
        {
            LogError("FloatTextSystem: float_text.effect is empty.");
            return;
        }

        auto* targetTrans = _context.registry().try_get<CompTransform>(e.actor);
        if (!targetTrans)
        {
            LogError("FloatTextSystem: actor ({}) has no CompTransform.", (int)e.actor);
            return;
        }

        Vec2 glyphSize;
        auto glyphs = getFloatGlyphs(e, glyphSize);
        if (glyphs.empty())
        {
            return;
        }

        auto word = _context.registry().create();
        _context.registry().emplace<CompTransform>(word, *targetTrans);
        _context.registry().emplace<CompFightText>(word, CompFightText{});

        auto& ft = _context.registry().get<CompFightText>(word);

        ft.glyph_gap = 2.0f;
        ft.glyph_scale = 1.0f;
        ft.glyph_size = glyphSize;
        ft.glyphs = std::move(glyphs);

        if (!EffectManager::inst().createEffectOnEntity(word, effect))
        {
            LogError("FloatTextSystem: create effect ({}) failed.", effect);
            _context.registry().destroy(word);
        }
    }
}
