#include "system_float_text.h"
#include "comp_fight.h"
#include "game/game_config.h"

#include <algorithm>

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

    std::string FloatTextSystem::getFloatText(const EvtShowFloatText& e)
    {
        if (e.type == FloatTextType::HP)
        {
            return std::format("Hp{}{}", e.val > 0 ? "+" : "", e.val);
        }

        if (e.type == FloatTextType::LV)
        {
            return std::format("Exp{}{}", e.val > 0 ? "+" : "", e.val);
        }

        if (e.type == FloatTextType::BUF)
        {
            return "Buff";
        }

        return "OOO";
    }

    Color FloatTextSystem::getFloatColor(const EvtShowFloatText& e)
    {
        auto& colorinc = _context.gameConfig().float_text.color_inc;
        auto& colordec = _context.gameConfig().float_text.color_dec;

        return (e.val >= 0) ? colorinc : colordec;
    }

    Font* FloatTextSystem::getFloatFont(const EvtShowFloatText& e)
    {
        auto& fontname = _context.gameConfig().float_text.font_name;
        auto& fontsize = _context.gameConfig().float_text.font_size;

        return _context.fontMgr().get(HashString(fontname.c_str()), fontsize);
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
            return glyphs;
        }

        const std::string prefix = e.val < 0 ? "red_" : "green_";
        const float gap = 2.0f;

        auto addGlyph = [&](const std::string& name) {
            auto* tile = _context.textureMgr().getCfgTexTile("gizmo:" + prefix + name);
            if (!tile)
            {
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
        auto& targetTrans = _context.registry().get<CompTransform>(e.actor);

        auto word = _context.registry().create();
        _context.registry().emplace<CompTransform>(word, targetTrans);
        _context.registry().emplace<CompFightText>(word, CompFightText{});

        auto& ft = _context.registry().get<CompFightText>(word);

        ft.font = getFloatFont(e);
        ft.color = getFloatColor(e);

        ft.text = getFloatText(e);
        ft.glyph_gap = 2.0f;
        ft.glyph_scale = 1.0f;
        ft.glyphs = getFloatGlyphs(e, ft.glyph_size);

        _context.dispatcher().trigger(EvtCreateEffect{ "fx_float_text", word });
    }
}
