#include "system_render.h"
#include "game/game_config.h"
#include "engine/animation.h"
#include "effect/comp_effect.h"

#include <algorithm>

namespace game 
{

DeclareEcsSystem(RenderSystem, EcsPriority::Middle);

Color RenderSystem::getBorderColor(CampSide side)
{
    return _context.gameConfig().display.chess_border_color;
    
    //switch (side)
    //{
    //case CampSide::Officer: return _context.gameConfig().display.chess_officer_ground_color;
    //case CampSide::Rebel: return _context.gameConfig().display.chess_rebel_ground_color;
    //case CampSide::Gangster: return _context.gameConfig().display.chess_gangster_ground_color;
    //case CampSide::Civilian: return _context.gameConfig().display.chess_civil_ground_color;
    //default: return _context.gameConfig().display.chess_border_color;
    //}
}

Color RenderSystem::getFontColor(CampSide side)
{
    return _context.gameConfig().display.chess_font_color;
}

Color RenderSystem::getGroundColor(CampSide side)
{
    switch (side)
    {
    case CampSide::Officer: return _context.gameConfig().display.chess_officer_ground_color;
    case CampSide::Rebel: return _context.gameConfig().display.chess_rebel_ground_color;
    case CampSide::Gangster: return _context.gameConfig().display.chess_gangster_ground_color;
    case CampSide::Civilian: return _context.gameConfig().display.chess_civil_ground_color;
    default: return Color::White;
    } 
    return Color::White;
}

Color RenderSystem::getForeColor(CampSide side)
{
    return Color::White;
}

void RenderSystem::update(float delta)
{
    auto delta_tick = _context.frameTicker().deltaMs();

    auto par_view = _context.registry().view<CompTransform, CompBindParticle>();
    for (auto& ent : par_view)
    {
        auto& compTransform = par_view.get<CompTransform>(ent);
        auto& compParticle = par_view.get<CompBindParticle>(ent);
        if (compParticle.particle)
        {
            compParticle.particle->setOwnerPos(compTransform.position + compTransform.visual_offset);
            compParticle.particle->update(delta);
        }

        if (compParticle.auto_destroy && (!compParticle.particle || !compParticle.particle->isPlaying()))
        {
            _context.scene().destroyObject(ent);
        }
    }

    auto sky_view = _context.registry().view<CompSkyEffect>();
    for (auto ent : sky_view)
    {
        auto& skyEffect = sky_view.get<CompSkyEffect>(ent);

        skyEffect.tween.step(delta_tick);
    }

    auto sel_view = _context.registry().view<CompSelection>();
    for (auto ent : sel_view)
    {
        auto& select = sel_view.get<CompSelection>(ent);
        if(select.ticks >= _context.gameConfig().selection.period || select.ticks <= 0)
        {
            select.ticks = std::clamp(select.ticks, 0, 255);
            select.dir *= -1;
        }
        select.ticks += delta_tick * select.dir;
    }

}

void RenderSystem::draw()
{
    drawObjects(DisplayLayer::Bottom);

    drawMarker();

    drawObjects(DisplayLayer::Middle);

    drawRank();

    drawSkillEffect();

    drawParticles();

    drawSkyEffect();

    drawObjects(DisplayLayer::Top);

    drawFightText();

    drawBubble();

    if (_context.debugMode())
    {
        drawSceneDebug();

        drawMotionDebug();

        drawSceneQuadTree();
    }
}

void RenderSystem::drawSkyEffect()
{
    auto sz = _context.applicaton().window().getSize();

    auto ent_view = _context.registry().view<CompSkyEffect>();
    for (auto ent : ent_view)
    {
        auto& skyEffect = _context.registry().get<CompSkyEffect>(ent);
        _context.painter().fillRect(skyEffect.color, { {0,0}, sz });
        return;
    }
}

void RenderSystem::drawFightText()
{
    auto ent_view = _context.registry().view<CompTransform, CompFightText>();
    for (auto& ent : ent_view)
    {
        auto& compTrans = ent_view.get<CompTransform>(ent);
        auto& compFt = ent_view.get<CompFightText>(ent);

        auto pos = _context.camera().projectPoint(compTrans.position);
        float alphaMul = 1.0f;
        if (auto* tint = _context.registry().try_get<CompEffectTint>(ent))
        {
            alphaMul = std::clamp(tint->alpha_mul, 0.0f, 1.0f);
        }

        if (compFt.glyphs.empty())
        {
            LogError("RenderSystem: fight text entity ({}) has no glyphs.", (int)ent);
            continue;
        }

        {
            const Vec2 scale = compTrans.scale * compFt.glyph_scale;
            const float gap = compFt.glyph_gap * scale.x;
            const Vec2 totalSize = {
                compFt.glyph_size.x * scale.x,
                compFt.glyph_size.y * scale.y
            };
            Vec2 glyphPos = {
                pos.x - totalSize.x / 2.0f,
                pos.y - totalSize.y / 2.0f
            };

            Color glyphColor = Color::White;
            glyphColor.a = (uint8_t)std::clamp(255.0f * alphaMul, 0.0f, 255.0f);
            for (const auto& glyph : compFt.glyphs)
            {
                if (!glyph.texture)
                {
                    continue;
                }

                Vec2 glyphSize = {
                    glyph.size.x * scale.x,
                    glyph.size.y * scale.y
                };
                _context.painter().drawTexTile(glyph.texture, { glyphPos, glyphSize }, 0.0f, 0.0f, glyphColor);
                glyphPos.x += glyphSize.x + gap;
            }
        }
    }
}

void RenderSystem::drawBubble()
{
    auto& painter = _context.painter();
    auto& camera = _context.camera();
    auto& renderer = _context.renderer();

    auto view = _context.registry().view<CompTransform, CompBubble>();
    for (auto& ent : view)
    {
        auto& trans = view.get<CompTransform>(ent);
        auto& bubble = view.get<CompBubble>(ent);

        if (bubble.alpha == 0)
        {
            continue;
        }

        // 实体头顶位置（世界坐标），投影到屏幕
        Vec2 entityTop = trans.position - Vec2(0, trans.size.y / 2.0f);
        Vec2 screenPos = camera.projectPoint(entityTop);

        // 测量文字
        Vec2 textSize = {0, 0};
        if (!bubble.text.empty() && bubble.font)
        {
            textSize = renderer.getTextSize(bubble.text, bubble.font);
        }

        TexTile* emotionTex = bubble.emotion_tex;
        if (bubble.emotion_anim)
        {
            emotionTex = bubble.emotion_anim->getCurrentTexture();
        }

        // 表情尺寸
        Vec2 iconSize = {0, 0};
        if (emotionTex)
        {
            iconSize = emotionTex->rect().size();
        }

        // 布局常量
        const float padding = 8.0f;
        const float tailHeight = 10.0f;
        const float corner = 5.0f;
        const float iconTextGap = 5.0f;
        const float gapAboveEntity = 5.0f;

        // 计算内容尺寸
        float contentWidth = textSize.x;
        float contentHeight = textSize.y;
        if (emotionTex)
        {
            contentWidth += iconSize.x + iconTextGap;
            contentHeight = std::max(contentHeight, iconSize.y);
        }
        contentWidth = std::max(contentWidth, 20.0f); // 最小宽度

        float bubbleWidth = contentWidth + padding * 2;
        float bubbleHeight = contentHeight + padding * 2;

        // 气泡左上角（屏幕坐标）
        float bubbleLeft = screenPos.x - bubbleWidth / 2.0f;
        float bubbleTop = screenPos.y - bubbleHeight - tailHeight - gapAboveEntity;

        Rect bubbleRect = {Vec2{bubbleLeft, bubbleTop}, Vec2{bubbleWidth, bubbleHeight}};

        // 气泡背景色 + alpha
        Color bgColor = bubble.bg_color;
        bgColor.a = bubble.alpha;

        // 气泡边框色 + alpha
        Color borderColor = bubble.border_color;
        borderColor.a = bubble.alpha;

        // 1. 填充气泡主体（圆角矩形）
        painter.fillRect(bgColor, bubbleRect, corner);

        // 2. 绘制气泡边框
        painter.drawRect(borderColor, bubbleRect, corner);

        // 3. 绘制气泡尾部（三角形）
        float tailCenterX = screenPos.x;
        float tailBaseY = bubbleTop + bubbleHeight;
        float tailTipY = tailBaseY + tailHeight;
        Vec2 tailTip = {tailCenterX, tailTipY};
        Vec2 tailBaseLeft = {tailCenterX - 8.0f, tailBaseY};
        Vec2 tailBaseRight = {tailCenterX + 8.0f, tailBaseY};

        painter.fillTriangle(bgColor, tailBaseLeft, tailBaseRight, tailTip);
        painter.drawLine(borderColor, tailBaseLeft, tailTip);
        painter.drawLine(borderColor, tailBaseRight, tailTip);

        // 4. 绘制表情图标
        float contentX = bubbleLeft + padding;
        if (emotionTex)
        {
            Rect iconRect = {Vec2{contentX, bubbleTop + padding}, iconSize};
            Color iconColor = Color::White;
            iconColor.a = bubble.alpha;
            painter.drawTexTile(emotionTex, iconRect, 0.0f, 0.0f, iconColor);
            contentX += iconSize.x + iconTextGap;
        }

        // 5. 绘制文字
        if (!bubble.text.empty() && bubble.font)
        {
            float textX = contentX;
            float textY = bubbleTop + padding + (contentHeight - textSize.y) / 2.0f;
            Color textColor = bubble.text_color;
            textColor.a = bubble.alpha;
            painter.drawText(bubble.text, bubble.font, {textX, textY}, textColor);
        }
    }
}

void RenderSystem::drawSkillEffect()
{
    auto& painter = _context.painter();
    auto& camera = _context.camera();
    
    auto lightning_view = _context.registry().view<CompLightningDisplay>();
    for(auto& ent : lightning_view)
    {
        auto& disp = lightning_view.get<CompLightningDisplay>(ent);

        // 跟随源实体的当前位置（含视觉偏移）
        Vec2 delta = { 0.0f, 0.0f };
        if (disp.source != entt::null)
        {
            if (auto* srcTrans = _context.registry().try_get<CompTransform>(disp.source))
            {
                delta = (srcTrans->position + srcTrans->visual_offset) - disp.begin;
            }
        }

        // data 存的是世界坐标，绘制前逐点做相机投影
        std::vector<Vec2> screenData;
        screenData.reserve(disp.data.size());
        for (const auto& point : disp.data)
        {
            screenData.push_back(camera.projectPoint(point + delta));
        }

        painter.drawLightningData(disp.color, Vec2{ 0.0f, 0.0f }, screenData, disp.thickness);
    }

    auto projectile_view = _context.registry().view<CompTransform, CompProjectileDisplay>();
    for (auto& ent : projectile_view)
    {
        auto& trans = projectile_view.get<CompTransform>(ent);
        auto& disp = projectile_view.get<CompProjectileDisplay>(ent);
        if(disp.texture)
        {
            Rect dstrect = { trans.position+disp.offset, disp.texture->rect().size()};
            dstrect = camera.projectRect(dstrect);
            painter.drawTexTile(disp.texture, dstrect, disp.orient, 0.0f, disp.color);   
        }
    }
}

void RenderSystem::drawMarker()
{
    auto& painter = _context.painter();
    auto& camera = _context.camera();

    // draw objects
    auto ent_view = _context.registry().view<CompNameId, CompTransform, CompMarkDisplay>();
    for (auto& ent : ent_view)
    {
        auto& nameid = ent_view.get<CompNameId>(ent);
        auto& transform = ent_view.get<CompTransform>(ent);
        auto& display = ent_view.get<CompMarkDisplay>(ent);

        float corner = _context.gameConfig().display.chess_corner;

        if (display.texture != nullptr)
        {
            Rect srcrect = display.tex_rect;
            Rect dstrect = Rect{ transform.position - transform.size / 2.0f, transform.size };
            if (transform.coord_mode == CoordMode::WorldSpace)
            {
                dstrect = camera.projectRect(dstrect);
            }
            painter.drawTexture(display.texture, srcrect, dstrect, corner, display.ground_color);
        }
        else
        {
            auto ground_color = display.ground_color;
            auto border_color = display.border_color;

            if (display.shape_type == ShapeType::Circle)
            {
                auto center = camera.projectPoint(transform.position);
                float radius = transform.size.x;

                painter.fillCircle(ground_color, center, radius, 50);
                painter.drawCircle(border_color, center, radius, 50);
            }
            else
            {
                auto rect = Rect{ transform.position - transform.size / 2.0f, transform.size };
                auto dstrect = camera.projectRect(rect);
                painter.fillRect(ground_color, dstrect, corner);
                painter.drawRect(border_color, dstrect, corner);
            }
        }
    }
}

void RenderSystem::drawRank()
{
    auto& rankIconConfig = _context.gameConfig().display.rank_icon;
    auto chiefIcon = _context.textureMgr().getCfgTexTile(rankIconConfig.chief);
    auto adviserIcon = _context.textureMgr().getCfgTexTile(rankIconConfig.adviser);

    auto& painter = _context.painter();
    auto& camera = _context.camera();

    auto ent_view = _context.registry().view<CompTransform, CompComm, CompDisplay>();
    for (auto ent : ent_view)
    {
        const auto& transform = ent_view.get<CompTransform>(ent);
        const auto& comm = ent_view.get<CompComm>(ent);
        const auto& display = ent_view.get<CompDisplay>(ent);
        if (comm.type != ObjectType::Role || !display.visible)
        {
            continue;
        }

        TexTile* rankIcon = nullptr;
        switch (comm.rank)
        {
        case RoleRank::Chief:
            rankIcon = chiefIcon;
            break;
        case RoleRank::Adviser:
            rankIcon = adviserIcon;
            break;
        default:
            break;
        }

        if (!rankIcon)
        {
            continue;
        }

        auto roleRect = _context.scene().getDisplayAABB(transform);
        if (transform.coord_mode == CoordMode::WorldSpace)
        {
            roleRect = camera.projectRect(roleRect);
        }

        const auto iconSize = rankIcon->rect().size();
        const Rect iconRect = {
            { roleRect.x + roleRect.w - iconSize.x/2, roleRect.y-iconSize.y/2 },
            iconSize
        };
        painter.drawTexTile(rankIcon, iconRect);
    }
}

void RenderSystem::drawObjects(DisplayLayer layer)
{ 
    auto& painter = _context.painter();
    auto& camera = _context.camera();

    // draw objects
    auto ent_view = _context.registry().view<CompNameId, CompTransform, CompDisplay>();
    for (auto& ent : ent_view)
    {
        auto pCompComm = _context.registry().try_get<CompComm>(ent);
        if (!pCompComm)
        {
            continue;
        }
        
        const auto& nameid = ent_view.get<CompNameId>(ent);
        const auto& transform = ent_view.get<CompTransform>(ent);
        const auto& display = ent_view.get<CompDisplay>(ent);
        if (!display.visible) 
        {
            continue;
        }

        if (display.layer != layer)
        {
            continue;
        }

        float corner = _context.gameConfig().display.chess_corner;

        auto dstrect = _context.scene().getDisplayAABB(transform);
        if(transform.coord_mode == CoordMode::WorldSpace)
        {
            dstrect = camera.projectRect(dstrect);
        }

        int alpha = 255;

        // dragging tip
        auto dragComp = _context.registry().try_get<CompDragging>(ent);
        if (dragComp)
        {
            auto dstrect = Rect{ dragComp->tip_pos - dragComp->tip_size / 2.0f, dragComp->tip_size };
            if (transform.coord_mode == CoordMode::WorldSpace) {
                dstrect = camera.projectRect(dstrect);
            }

            painter.fillRect(dragComp->ground_color, dstrect, corner);
            painter.drawRect(dragComp->border_color, dstrect, corner, dragComp->border_size);
        }

        // 死亡表现由 effect 负责，这里不再按 CompDead 淡出或换死亡配色
        Color ground_color = getGroundColor(pCompComm->side);
        Color border_color = getBorderColor(pCompComm->side);
        Color font_color = getFontColor(pCompComm->side);

        // 特效的颜色/透明度覆盖
        float alpha_mul = 1.0f;
        if (auto* tint = _context.registry().try_get<CompEffectTint>(ent))
        {
            if (tint->override_color)
            {
                ground_color = tint->color;
                border_color = tint->color;
                font_color = tint->color;
            }

            alpha_mul = std::clamp(tint->alpha_mul, 0.0f, 1.0f);
        }

        // draw back_ground
        {
            ground_color.a = (uint8_t)std::clamp((float)alpha * alpha_mul, 0.0f, 255.0f);
            border_color.a = (uint8_t)std::clamp((float)alpha * alpha_mul, 0.0f, 255.0f);

            if (display.ground_texture != nullptr)
            { 
                painter.drawTexTile(display.ground_texture, dstrect, transform.rotation.x, corner, ground_color);
                painter.drawRect(border_color, dstrect, corner, 3.0f, transform.rotation.x);
            }
            else
            {
                painter.fillRect(ground_color, dstrect, corner, transform.rotation.x);

                // draw border
                {
                    painter.drawRect(border_color, dstrect, corner, 1.0f, transform.rotation.x);
                }
            }
        }

        // draw fore_ground
        {
            font_color.a = (uint8_t)std::clamp((float)font_color.a * alpha_mul, 0.0f, 255.0f);

            auto fore_color = getForeColor(pCompComm->side);
            if (display.texture != nullptr)
            {
                painter.drawTexTile(display.texture, dstrect, transform.rotation.x, corner, fore_color);
            }
            else
            {
                // draw text
                {
                    painter.drawText(nameid.name.c_str(), display.font, dstrect.pos() + Vec2{ 10,10 }, font_color);
                }
            }
        }


        // fight hp
        auto pFight = _context.registry().try_get<CompFightProp>(ent);
        if(pFight)
        {
            if (pFight->hpm > 0.0f) 
            {
                float ratio = pFight->hp/pFight->hpm;

                Rect bgrect = {dstrect.x+5, dstrect.y+dstrect.w-10, dstrect.w-10, 5.0f};
                Rect ftrect = {bgrect.x, bgrect.y, bgrect.w*ratio, bgrect.h};

                Color bk_color = Color::Light; bk_color.a = alpha;
                Color font_color = Color::Red; font_color.a = alpha;

                painter.fillRect(bk_color, bgrect);
                painter.fillRect(font_color, ftrect);
            }
        }

        // selection
        auto pSelectComp = _context.registry().try_get<CompSelection>(ent);
        if (pSelectComp)
        {
            auto& selection = _context.gameConfig().selection;

            float alpha = (float)pSelectComp->ticks / (float)selection.period;

            auto border_color = selection.border_color;
            border_color.a = (int8_t)(alpha * 255);

            //painter.fillRect(selection.ground_color, dstrect, corner);
            painter.drawRect(border_color, dstrect, corner, selection.border_size);
        }
    }
}

void RenderSystem::drawParticles()
{
    auto& painter = _context.painter();
    auto& camera = _context.camera();

    // draw particles
    auto parEnts = _context.registry().view<CompTransform, CompBindParticle>();
    for (auto& ent : parEnts)
    {
        auto& compTransform = parEnts.get<CompTransform>(ent);
        auto& compParticle = parEnts.get<CompBindParticle>(ent);

        auto& particle = compParticle.particle;
        if (particle)
        {
            particle->draw(painter, &camera, compTransform.coord_mode == CoordMode::ScreenSpace);
        }
    }
}

void RenderSystem::drawMotionDebug()
{ 
    auto& painter = _context.painter();
    auto& camera = _context.camera();

    auto ent_view = _context.registry().view<CompTransform, CompAutoMotion>();
    for (auto& ent : ent_view)
    {
        auto& transform = ent_view.get<CompTransform>(ent);
        auto& motion = ent_view.get<CompAutoMotion>(ent);
        
        if (motion.state == MotionState::Moving && motion.path.size() > 0)
        {
            auto lstPos = camera.projectPoint(transform.position);

            for (auto it = motion.path_iterator; it != motion.path.rend(); ++it)
            {
                auto grid_center = _context.scene().getGridCenterPos(*it);
                auto grid_pos = camera.projectPoint(grid_center);
                painter.drawLine(Color::Red, lstPos, grid_pos);

                auto rect = Rect{ grid_center - Vec2{10,10}, Vec2{20,20} };
                rect = camera.projectRect(rect);
                painter.drawRect(Color::Red, rect);

                lstPos = grid_pos;
            }
        }
    }
}

void RenderSystem::drawSceneQuadTree()
{
    _context.scene().drawQuadTree();
}

void RenderSystem::drawSceneDebug()
{
    if (!_context.debugMode())
    {
        return;
    }

    auto& renderer = _context.renderer();
    auto& painter = _context.painter();

    // -------------- show collision info ------------------
    auto& _collisionDebugRects = _context.scene().getCollisionDebugRects();

    static std::vector<Rect> rects;
    rects.clear();
    rects.reserve(_collisionDebugRects.size());
    rects.insert(rects.begin(), _collisionDebugRects.begin(), _collisionDebugRects.end());
    _context.camera().projectRects(rects.data(), (int)rects.size());

    renderer.setDrawColor(Color{ 255, 0, 0, 100 });
    renderer.drawFillRects(rects.data(), (int)rects.size());

    // -------------- show grids ------------------
    auto mapSize = _context.scene().mapSize(); 
    auto tileSize = _context.scene().tileSize();
    for (int x = 0; x <= mapSize.x; ++x)
    {
        auto srcPos = _context.camera().projectPoint({ x * tileSize.x, 0 });
        auto dstPos = _context.camera().projectPoint({ x * tileSize.x, mapSize.y * tileSize.y });
        renderer.drawLine(srcPos, dstPos);
    }

    for (int y = 0; y <= mapSize.y; ++y)
    {
        auto srcPos = _context.camera().projectPoint({ 0, y * tileSize.y });
        auto dstPos = _context.camera().projectPoint({ tileSize.x * mapSize.x, y * tileSize.y });
        renderer.drawLine(srcPos, dstPos);
    }

    renderer.setDrawColor({ 0, 0, 255, 255 });
}


}

