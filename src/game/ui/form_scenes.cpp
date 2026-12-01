#include "form_scenes.h"
#include "game/ui/ui_logic_events.h"
#include "form_entry.h"
#include "ui/gui_manager.h"
#include "form_cards.h"
#include "game/scene/game_data.h"
#include "game/scene/scene_config.h"
#include "utility/translator.h"


namespace game 
{

FormScenes::FormScenes(const std::string& name, GameContext& context) : FormLogicBase(name, context)
{
    load(_context.resPath() / "ui/form_scenes.xml");

    auto btnClose = getWidget<ui::Button>("btn_close");
    if (btnClose)
    {
        btnClose->on_click.connect([this](ui::Button* btn) { close(); });
    }

    auto btnCards = getWidget<ui::Button>("btn_cards");
    if (btnCards)
    {
        btnCards->on_click.connect(this, &FormScenes::onShowCards);
    }

    _sceneGroup = getWidget<ExpandGroup>("exgroup_scenes");
    _sceneCardTemplate = getWidget<Group>("scene_card_template");
    if (_sceneCardTemplate)
    {
        _sceneCardSize = _sceneCardTemplate->size();
        _sceneCardTemplate->setVisible(false);
        _sceneCardTemplate->setAcceptEvent(false);
    }

    loadScenes();
}

FormScenes::~FormScenes()
{
}

void FormScenes::onUpdate(float delta)
{
}

void FormScenes::onSizeChanged()
{
    auto group = getWidget<ExpandGroup>("exgroup_scenes");
    if (group)
    {
        group->setPos({ 0, 0 });
        group->setSize(size());
    }

    auto btnClose = getWidget<ui::Button>("btn_close");
    if (btnClose)
    {
        btnClose->setPos({ 20, 20 });
    }

    auto btnCards = getWidget<ui::Button>("btn_cards");
    if (btnCards)
    {
        btnCards->setPos({ size().x - 210, 50 });
    }
}

void FormScenes::loadScenes()
{
    if (!_sceneGroup || !_sceneCardTemplate)
    {
        return;
    }

    std::vector<std::string> oldCards;
    for (auto item : _sceneGroup->items())
    {
        if (item && item != _sceneCardTemplate && item->name().starts_with("scene_card_"))
        {
            oldCards.push_back(item->name());
        }
    }
    for (const auto& name : oldCards)
    {
        _sceneGroup->removeChild(name);
    }

    for (const auto& item : _context.sceneConfig().getMapConfigs())
    {
        addSceneCard(item.second);
    }
}

void FormScenes::addSceneCard(const MapConfig& config)
{
    if (!_sceneGroup || !_sceneCardTemplate)
    {
        return;
    }

    auto card = dynamic_cast<ui::Group*>(_sceneCardTemplate->clone(_sceneGroup, "scene_card_" + config.id));
    if (!card)
    {
        return;
    }

    card->setVisible(true);
    card->setPos(config.ui_pos);
    card->setSize(_sceneCardSize);
    card->setAcceptEvent(false);

    if (auto icon = card->getChild<ui::Label>("img_icon"))
    {
        icon->setText("");
        icon->setAcceptEvent(false);
        if (!config.icon.empty())
        {
            icon->setTexTile(config.icon);
        }
    }

    if (auto name = card->getChild<ui::Label>("txt_name"))
    {
        name->setText(config.name);
        name->setAcceptEvent(false);
    }

    if (auto level = card->getChild<ui::Label>("txt_level"))
    {
        level->setText(Trans("LV") + std::to_string(config.level));
        level->setAcceptEvent(false);
    }

    if (auto desc = card->getChild<ui::Label>("txt_desc"))
    {
        desc->setText(config.desc);
        desc->setAcceptEvent(false);
    }

    const bool occupied = _context.gameData().isSceneOccupied(config.id);
    const bool unlocked = isSceneUnlocked(config);

    if (occupied)
    {
        card->removeChild("btn_enter");
        if (auto status = card->getChild<ui::Label>("txt_status"))
        {
            status->setText(Trans("ui_scene_occupied"));
            status->setTextColor(Color{ 70, 180, 80, 255 });
            status->setAcceptEvent(false);
        }
    }
    else if (!unlocked)
    {
        card->removeChild("btn_enter");
        if (auto status = card->getChild<ui::Label>("txt_status"))
        {
            status->setText(Trans("ui_scene_locked"));
            status->setTextColor(Color{ 210, 70, 60, 255 });
            status->setAcceptEvent(false);
        }
    }
    else
    {
        card->removeChild("txt_status");
        if (auto button = card->getChild<ui::Button>("btn_enter"))
        {
            button->setText(Trans("ui_scene_enter"));
            button->setData("scene", config.id);
            button->on_click.connect(this, &FormScenes::onSelectScene);
        }
    }
}

bool FormScenes::isSceneUnlocked(const MapConfig& config) const
{
    if (config.pre_scenes.empty())
    {
        return true;
    }

    for (const auto& preScene : config.pre_scenes)
    {
        if (!_context.gameData().isSceneOccupied(preScene))
        {
            return false;
        }
    }

    return true;
}

void FormScenes::onSelectScene(ui::Button* btn)
{
    auto name = btn->getData<std::string>("scene");

    auto form = ui::GuiManager::inst().showForm<FormEntry>("form_entry", _context);
    if (form)
    {
        form->selectScene(name);
    }
}

void FormScenes::onShowCards(ui::Button* btn)
{
    auto formCards = ui::GuiManager::inst().getForm<FormCards>("form_cards");
    if (formCards)
    {
        ui::GuiManager::inst().closeForm("form_cards");
    }
    else
    {
        ui::GuiManager::inst().showForm<FormCards>("form_cards", _context);
    }
}


}
