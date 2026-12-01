#pragma once


#include "comp_fight.h"
#include "system_utils.h"


namespace game {

class FloatTextSystem : public EcsSystem
{
public:
    FloatTextSystem(GameContext& context);
    ~FloatTextSystem();

private:
    void onFloatTextStart(const EvtShowFloatText& e);

    std::vector<CompFightTextGlyph> getFloatGlyphs(const EvtShowFloatText& e, Vec2& size);
};

    
}

