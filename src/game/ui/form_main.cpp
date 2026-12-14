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
    _hlayObjDetail = getWidget<Group>("hlay_obj_detail");
    _vlayBribe = getWidget<Group>("vlay_bribe");
    _gridSelectedObjs = getWidget<GridGroup>("grid_selected_objs");
    _wgtToolsSpace = getWidget<Widget>("wgt_tools_space");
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
    _lblSystemTip = getWidget<Label>("txt_system_tip");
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
    auto selectedObjects = _context.gamePlay().getSelectEntities();
    for (auto it = selectedObjects.begin(); it != selectedObjects.end();)
    {
        if (*it == entt::null || !_context.registry().valid(*it))
        {
            it = selectedObjects.erase(it);
            continue;
        }
        ++it;
    }

    if (selectedObjects == _selectedObjects)
    {
        return;
    }

    _selectedObjects = selectedObjects;
    _selectedObject = _selectedObjects.empty() ? entt::null : *_selectedObjects.begin();
    if (_selectedObjects.empty())
    {
        hideObjectTools();
        return;
    }

    refreshObjectTools(_selectedObjects);
}

void FormMain::refreshObjectTools(entt::entity obj)
{
    if (!_hlayTools || obj == entt::null || !_context.registry().valid(obj))
    {
        hideObjectTools();
        return;
    }

    _hlayTools->setVisible(true);
    showSingleObjectTools();

    auto nameId = _context.registry().try_get<CompNameId>(obj);
    auto comm = _context.registry().try_get<CompComm>(obj);
    auto base = _context.registry().try_get<CompBaseProp>(obj);

    if (_lblObjIcon)
    {
        auto icon = getEntityIcon(obj);
        _lblObjIcon->setText(icon ? "" : Trans("ui_obj_icon"));
        _lblObjIcon->setTexTile(icon);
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

void FormMain::refreshObjectTools(const std::set<entt::entity>& objs)
{
    if (objs.size() == 1)
    {
        refreshObjectTools(*objs.begin());
        return;
    }

    if (!_hlayTools)
    {
        return;
    }

    _hlayTools->setVisible(true);
    showMultiObjectTools();
    refreshSelectedObjectsGrid(objs);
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

    if (_gridSelectedObjs)
    {
        _gridSelectedObjs->clear();
        _gridSelectedObjs->setVisible(false);
    }
}

void FormMain::showSingleObjectTools()
{
    if (_hlayObjDetail)
    {
        _hlayObjDetail->setVisible(true);
    }

    if (_gridSelectedObjs)
    {
        _gridSelectedObjs->clear();
        _gridSelectedObjs->setVisible(false);
    }

    if (_wgtToolsSpace)
    {
        _wgtToolsSpace->setVisible(true);
    }
}

void FormMain::showMultiObjectTools()
{
    if (_hlayObjDetail)
    {
        _hlayObjDetail->setVisible(false);
    }

    if (_vlayBribe)
    {
        _vlayBribe->setVisible(false);
    }

    if (_gridSelectedObjs)
    {
        _gridSelectedObjs->setVisible(true);
    }

    if (_wgtToolsSpace)
    {
        _wgtToolsSpace->setVisible(false);
    }
}

void FormMain::updateBribeTools(entt::entity obj)
{
    auto bribe = _context.registry().try_get<CompBribe>(obj);
    auto comm = _context.registry().try_get<CompComm>(obj);
    const bool showBribe = bribe && comm && comm->type == ObjectType::Role && comm->side != CampSide::Gangster;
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

void FormMain::refreshSelectedObjectsGrid(const std::set<entt::entity>& objs)
{
    if (!_gridSelectedObjs)
    {
        return;
    }

    _gridSelectedObjs->clear();

    int index = 0;
    for (auto obj : objs)
    {
        if (!_context.registry().valid(obj))
        {
            continue;
        }
        addSelectedObjectWidget(obj, index++);
    }
}

void FormMain::addSelectedObjectWidget(entt::entity obj, int index)
{
    if (!_gridSelectedObjs)
    {
        return;
    }

    auto item = std::make_shared<ui::Group>("selected_obj_" + std::to_string(index), _gridSelectedObjs);
    item->setAcceptEvent(false);
    item->setBgColor(Color{ 246, 250, 242, 238 });
    item->setBorderColor(Color{ 216, 196, 122, 255 });
    item->setBorderSize(1.0f);
    item->setBorderRound(5.0f);
    item->setSize({ 128.0f, 42.0f });

    auto icon = item->createChild<ui::Label>("icon");
    icon->setText("");
    icon->setPos({ 5.0f, 5.0f });
    icon->setSize({ 32.0f, 32.0f });
    icon->setBgColor(Color::White);
    icon->setBorderColor(Color{ 216, 196, 122, 255 });
    icon->setBorderSize(1.0f);
    icon->setBorderRound(4.0f);
    icon->setAcceptEvent(false);
    if (auto tex = getEntityIcon(obj))
    {
        icon->setTexTile(tex);
    }

    auto name = item->createChild<ui::Label>("name");
    name->setText(getEntityDisplayName(obj));
    name->setFont("fonts/msyh.ttf", 15);
    name->setTextColor(Color::Dark);
    name->setTextAlign(ui::Align::Left);
    name->setTextPadding({ 4.0f, 0.0f });
    name->setPos({ 42.0f, 8.0f });
    name->setSize({ 80.0f, 26.0f });
    name->setBgColor(Color::Invalid);
    name->setBorderColor(Color::Invalid);
    name->setAcceptEvent(false);

    _gridSelectedObjs->addWidget(item);
}

std::string FormMain::getEntityDisplayName(entt::entity obj)
{
    auto nameId = _context.registry().try_get<CompNameId>(obj);
    return nameId ? nameId->name : Trans("ui_obj_target");
}

TexTile* FormMain::getEntityIcon(entt::entity obj)
{
    auto display = _context.registry().try_get<CompDisplay>(obj);
    return display ? display->texture : nullptr;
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
    return getEntityDisplayName(obj);
}

void FormMain::onBribeRole(Button* btn)
{
    if (_selectedObject == entt::null || !_context.registry().valid(_selectedObject))
    {
        return;
    }

    auto bribe = _context.registry().try_get<CompBribe>(_selectedObject);
    auto comm = _context.registry().try_get<CompComm>(_selectedObject);
    if (!bribe || !comm || comm->type != ObjectType::Role || comm->side == CampSide::Gangster)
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
