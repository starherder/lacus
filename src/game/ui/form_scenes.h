#pragma once

#include "game/ui/form_logic_base.h"

namespace game 
{
    struct MapConfig;

    using namespace ui;

    class FormScenes : public FormLogicBase
    {
    public:
        FormScenes(const std::string& name) = delete;
        FormScenes(const std::string& name, GameContext& context);
        ~FormScenes() override;

    private:
        void onUpdate(float delta) override;

        void onSizeChanged() override;

        void onSelectScene(ui::Button* btn);

        void onShowCards(ui::Button* btn);

        void loadScenes();

        void addSceneCard(const MapConfig& config);

        bool isSceneUnlocked(const MapConfig& config) const;

        void copyWidgetStyle(ui::Widget* dst, ui::Widget* src);

        void copyLabelStyle(ui::Label* dst, ui::Label* src);

    private:
        ui::Button* _btnClose = nullptr;
        ui::ExpandGroup* _sceneGroup = nullptr;
        ui::Group* _sceneCardTemplate = nullptr;
        engine::Vec2 _sceneCardSize = { 260.0f, 250.0f };
    };
}
