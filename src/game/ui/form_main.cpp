#include "form_main.h"
#include "form_bag.h"
#include "form_scenes.h"
#include "form_config.h"
#include "form_start.h"
#include "form_tip.h"

#include "game/logic/game_play.h"
#include "game/scene/object_manager.h"
#include "game/scene/game_camera.h"
#include "game/scene/game_data.h"
#include "game/scene/game_scene.h"
#include "game/ui/form_utils.h"
#include "game/ui/form_scenes.h"
#include "game/ui/ui_logic_events.h"
#include "utility/translator.h"

#include <format>

namespace game 
{

FormMain::FormMain(const std::string& name, GameContext& context) : FormLogicBase(name, context)
{
    load(_context.resPath() / "ui/form_main.xml");

    auto btnClose = getWidget<Button>("btn_close");
    if (btnClose)
    {
        btnClose->on_click.connect(this, &FormMain::onLeaveScene);
    }

    auto btnScenes = getWidget<Button>("btn_scenes");
    if (btnScenes)
    {
        btnScenes->on_click.connect(this, &FormMain::onShowScenes);
    }

    auto btnConfig = getWidget<Button>("btn_config");
    if (btnConfig)
    {
        btnConfig->on_click.connect(this, &FormMain::onShowConfig);
    }

    auto btnBag = getWidget<Button>("btn_bag");
    if (btnBag)
    {
        btnBag->on_click.connect(this, &FormMain::onShowBag);
    }

    _hlayTools = getWidget<Group>("hlay_tools");
    _vlayBribe = getWidget<Group>("vlay_bribe");
    _lblObjIcon = getWidget<Label>("lbl_obj_icon");
    _lblObjName = getWidget<Label>("lbl_obj_name");
    _lblObjDesc = getWidget<Label>("lbl_obj_desc");
    _lblObjLevel = getWidget<Label>("lbl_obj_level");
    _lblObjRep = getWidget<Label>("lbl_obj_rep");
    _lblObjStr = getWidget<Label>("lbl_obj_str");
    _lblObjCst = getWidget<Label>("lbl_obj_cst");
    _lblObjDex = getWidget<Label>("lbl_obj_dex");
    _lblObjMet = getWidget<Label>("lbl_obj_met");
    _lblBribePrice = getWidget<Label>("lbl_bribe_price");
    _btnBribe = getWidget<Button>("btn_bribe");
    if (_btnBribe)
    {
        _btnBribe->on_click.connect(this, &FormMain::onBribeRole);
    }
    hideObjectTools();

/*
    ui::GuiManager::inst().on_drop.connect(this, &FormMain::onDropCard);

    _cardGroup = getWidget<CardGroup>("card_group");
    assert(_cardGroup);

    for (const auto& [cfg, handCard] : _context.gameData().getHandCards())
    {
        auto& props = _context.objectManager().getObjectCfgProperties(cfg);
        auto card = _cardGroup->addCard(props);
        FormUtils::addRankMarker(card, handCard.rank);
    }

    _cardGroup->setVisible(false);
*/
}

FormMain::~FormMain()
{
}

void FormMain::onUpdate(float delta)
{
    refreshObjectTools();
}

void FormMain::refreshObjectTools()
{
    auto selected = _context.gamePlay().getSelectEntity();
    if (selected != entt::null && !_context.registry().valid(selected))
    {
        selected = entt::null;
    }

    if (selected == _selectedObject)
    {
        return;
    }

    _selectedObject = selected;
    if (_selectedObject == entt::null ||  !_context.registry().valid(_selectedObject))
    {
        hideObjectTools();
        return;
    }

    refreshObjectTools(_selectedObject);
}

void FormMain::refreshObjectTools(entt::entity obj)
{
    _hlayTools->setVisible(true);

    auto nameId = _context.registry().try_get<CompNameId>(obj);
    auto comm = _context.registry().try_get<CompComm>(obj);
    auto base = _context.registry().try_get<CompBaseProp>(obj);
    auto display = _context.registry().try_get<CompDisplay>(obj);

    if (_lblObjIcon)
    {
        _lblObjIcon->setText(display && display->texture ? "" : Trans("ui_obj_icon"));
        _lblObjIcon->setTexTile(display ? display->texture : nullptr);
    }

    setLabelText(_lblObjName, nameId ? nameId->name : "");
    setLabelText(_lblObjDesc, comm ? comm->desc : "");
    setLabelText(_lblObjLevel, base ? std::vformat(Trans("ui_obj_prop_int_fmt"), std::make_format_args(Trans("LV"), base->lv)) : Trans("LV"));
    setLabelText(_lblObjRep, base ? std::vformat(Trans("ui_obj_prop_float_fmt"), std::make_format_args(Trans("REP"), base->rep)) : Trans("REP"));
    setLabelText(_lblObjStr, base ? std::vformat(Trans("ui_obj_prop_float_fmt"), std::make_format_args(Trans("STR"), base->str)) : Trans("STR"));
    setLabelText(_lblObjCst, base ? std::vformat(Trans("ui_obj_prop_float_fmt"), std::make_format_args(Trans("CST"), base->cst)) : Trans("CST"));
    setLabelText(_lblObjDex, base ? std::vformat(Trans("ui_obj_prop_float_fmt"), std::make_format_args(Trans("DEX"), base->dex)) : Trans("DEX"));
    setLabelText(_lblObjMet, base ? std::vformat(Trans("ui_obj_prop_float_fmt"), std::make_format_args(Trans("MET"), base->met)) : Trans("MET"));

    updateBribeTools(obj);
}

void FormMain::hideObjectTools()
{
    if (_hlayTools)
    {
        _hlayTools->setVisible(false);
    }

    if (_vlayBribe)
    {
        _vlayBribe->setVisible(false);
    }
}

void FormMain::updateBribeTools(entt::entity obj)
{
    auto bribe = _context.registry().try_get<CompBribe>(obj);
    const bool showBribe = bribe != nullptr;
    if (_vlayBribe)
    {
        _vlayBribe->setVisible(showBribe);
    }

    if (bribe)
    {
        setLabelText(_lblBribePrice, getBribePriceText(*bribe));
    }
}

void FormMain::setLabelText(ui::Label* label, const std::string& text)
{
    if (label)
    {
        label->setText(text);
    }
}

std::string FormMain::getItemDisplayName(const std::string& cfgid)
{
    if (cfgid.empty() || !_context.objectManager().findObjectCfg(cfgid))
    {
        return cfgid;
    }

    const auto& props = _context.objectManager().getObjectCfgProperties(cfgid);
    if (auto name = props.get<std::string>("name"))
    {
        return name.value();
    }
    return cfgid;
}

std::string FormMain::getBribePriceText(const CompBribe& bribe)
{
    return std::vformat(Trans("ui_item_amount_fmt"), std::make_format_args(getItemDisplayName(bribe.item), bribe.count));
}

std::string FormMain::getObjectDisplayName(entt::entity obj)
{
    auto nameId = _context.registry().try_get<CompNameId>(obj);
    return nameId ? nameId->name : Trans("ui_obj_target");
}

void FormMain::onBribeRole(Button* btn)
{
    if (_selectedObject == entt::null || !_context.registry().valid(_selectedObject))
    {
        return;
    }

    auto bribe = _context.registry().try_get<CompBribe>(_selectedObject);
    if (!bribe)
    {
        return;
    }

    auto bagItem = _context.gameData().getBagItem(bribe->item);
    if (!bagItem || bagItem->amount < bribe->count)
    {
        auto tip = ui::GuiManager::inst().showForm<FormTip>("form_tip", _context);
        if (tip)
        {
            tip->setTipMode(TipMode::Ok);
            tip->setText(Trans("ui_bribe_lack_material"));
        }
        return;
    }

    _pendingBribeObject = _selectedObject;
    auto tip = ui::GuiManager::inst().showForm<FormTip>("form_tip_bribe", _context);
    if (!tip)
    {
        return;
    }

    tip->on_confirm.disconnect();
    tip->on_confirm.connect(this, &FormMain::onConfirmBribe);

    tip->setTipMode(TipMode::ConfirmCancel);
    tip->setText(std::vformat(Trans("ui_confirm_bribe"),
        std::make_format_args(getBribePriceText(*bribe), getObjectDisplayName(_selectedObject))));
}

void FormMain::onConfirmBribe()
{
    auto obj = _pendingBribeObject;
    _pendingBribeObject = entt::null;

    if (obj == entt::null || !_context.registry().valid(obj))
    {
        return;
    }

    auto bribe = _context.registry().try_get<CompBribe>(obj);
    if (!bribe)
    {
        return;
    }

    _context.dispatcher().trigger(EvtBribeRole{ obj });
    refreshObjectTools(obj);
}

void FormMain::onSizeChanged()
{
}

void FormMain::onWindowResized(const Vec2& sz)
{
    FormLogicBase::onWindowResized(sz);
}

void FormMain::onLeaveScene(Button* btn)
{
    _context.scene().unload();

    ui::GuiManager::inst().showForm<FormStart>("form_start", _context);
}

void FormMain::onShowScenes(Button* btn)
{
    ui::GuiManager::inst().showForm<FormScenes>("form_scenes", _context);
}

void FormMain::onShowConfig(Button* btn)
{
    ui::GuiManager::inst().showForm<FormConfig>("form_config", _context);
}

void FormMain::onShowBag(Button* btn)
{
    auto formBag = ui::GuiManager::inst().showForm<FormBag>("form_bag", _context);
    if (formBag)
    {
        formBag->refreshBag();
    }
}


}
