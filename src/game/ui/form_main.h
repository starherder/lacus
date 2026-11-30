#pragma once

#include "game/ui/form_logic_base.h"

#include "ui/game_widgets.h"
#include "game/ecs/comp_fight.h"

namespace game {
    using namespace ui;

    class FormMain : public FormLogicBase
    {
    public:
        FormMain(const std::string& name, GameContext& context);
        ~FormMain();

    private:
        void onSizeChanged() override;
        void onWindowResized(const Vec2& size);

        void onUpdate(float delta) override;

        void onLeaveScene(Button* btn);
        void onShowScenes(Button* btn);
        void onShowConfig(Button* btn);
        void onShowBag(Button* btn);

        void onBribeRole(Button* btn);
        void onConfirmBribe();

        void refreshObjectTools();
        void refreshObjectTools(entt::entity obj);

        void hideObjectTools();
        void updateBribeTools(entt::entity obj);

        void setLabelText(ui::Label* label, const std::string& text);
        std::string getItemDisplayName(const std::string& cfgid);
        std::string getBribePriceText(const CompBribe& bribe);
        std::string getObjectDisplayName(entt::entity obj);

    private:
        ui::Button* _btnScenes = nullptr;
        ui::Button* _btnConfig = nullptr;
        ui::Button* _btnBag = nullptr;
        ui::Button* _btnBribe = nullptr;

        ui::Group* _hlayTools = nullptr;
        ui::Group* _vlayBribe = nullptr;

        ui::Label* _lblObjIcon = nullptr;
        ui::Label* _lblObjName = nullptr;
        ui::Label* _lblObjDesc = nullptr;
        ui::Label* _lblObjLevel = nullptr;
        ui::Label* _lblObjRep = nullptr;
        ui::Label* _lblObjStr = nullptr;
        ui::Label* _lblObjCst = nullptr;
        ui::Label* _lblObjDex = nullptr;
        ui::Label* _lblObjMet = nullptr;
        ui::Label* _lblBribePrice = nullptr;

        ui::CardGroup* _cardGroup = nullptr;

        entt::entity _selectedObject = entt::null;
        entt::entity _pendingBribeObject = entt::null;
    };
}
