#include "form_obj_prop.h"

#include "game/ecs/comm_comp.h"
#include "game/ecs/comp_fight.h"
#include "game/scene/game_camera.h"
#include "game/scene/game_scene.h"
#include "utility/translator.h"

#include <format>
#include <string>
#include <utility>

namespace
{
    using namespace game;

    // 空值统一显示成 "-"
    std::string valueOrDash(const std::string& text)
    {
        return text.empty() ? std::string("-") : text;
    }

    const char* campKey(CampSide side)
    {
        switch (side)
        {
        case CampSide::Officer:  return "camp_officer";
        case CampSide::Rebel:    return "camp_rebel";
        case CampSide::Gangster: return "camp_gangster";
        case CampSide::Civilian: return "camp_civilian";
        default:                 return "camp_none";
        }
    }

    const char* rankKey(RoleRank rank)
    {
        switch (rank)
        {
        case RoleRank::Chief:   return "rank_chief";
        case RoleRank::Adviser: return "rank_adviser";
        default:                return "rank_Soldier";
        }
    }

    const char* professionKey(RoleProfession profession)
    {
        switch (profession)
        {
        case RoleProfession::Warrior: return "major_warrior";
        case RoleProfession::Shooter: return "major_shooter";
        case RoleProfession::Wizard:  return "major_wizard";
        case RoleProfession::Knight:  return "major_knight";
        case RoleProfession::Marine:  return "major_marine";
        case RoleProfession::Medic:   return "major_medic";
        default:                      return "major_artisan";
        }
    }

    const char* objectTypeKey(ObjectType type)
    {
        switch (type)
        {
        case ObjectType::Item:       return "obj_type_item";
        case ObjectType::Role:        return "obj_type_npc";
        case ObjectType::Block:      return "obj_type_block";
        case ObjectType::Spawner:    return "obj_type_spawner";
        case ObjectType::StartPoint: return "obj_type_start";
        default:                     return "obj_type_other";
        }
    }
}

namespace game
{
    FormObjProp::FormObjProp(const std::string& name, GameContext& context) : FormLogicBase(name, context)
    {
        load(_context.resPath() / "ui/form_obj_prop.xml");

        _tableProps = getWidget<ui::TableBox>("table_props");
        _lblName = getWidget<ui::Label>("lbl_name");
        _lblLevel = getWidget<ui::Label>("lbl_level");

        if (!_tableProps || !_lblName || !_lblLevel)
        {
            LogError("FormObjProp: load ui/form_obj_prop.xml failed.");
            return;
        }

        auto btnClose = getWidget<ui::Button>("btn_close");
        if (btnClose)
        {
            btnClose->on_click.connect(this, &FormObjProp::onCloseClicked);
        }
    }

    FormObjProp::~FormObjProp()
    {
    }

    void FormObjProp::refresh()
    {
        updateRows(hoveredObject());
    }

    void FormObjProp::onUpdate(float delta)
    {
        // 打开后锁定对象，鼠标移动不再切换，只刷新当前对象的数值
        updateValues();
    }

    void FormObjProp::showProps()
    {
        refresh();

        // 保证盖在背包、对话等窗口之上
        moveToTop();
        show();
    }

    void FormObjProp::hideProps()
    {
        hide();
    }

    void FormObjProp::onCloseClicked(ui::Button* btn)
    {
        hideProps();
    }

    entt::entity FormObjProp::hoveredObject()
    {
        // 用当前鼠标位置换算到世界坐标，找指针下面的对象
        const auto& screenPos = _context.eventDispatcher().mousePos();
        auto worldPos = _context.camera().screenToWorld(screenPos);
        auto entity = _context.scene().findObjectAtPos(worldPos);

        if (entity == entt::null || !_context.registry().valid(entity))
        {
            return entt::null;
        }

        return entity;
    }

    bool FormObjProp::isRole(entt::entity obj)
    {
        auto& registry = _context.registry();
        return obj != entt::null && registry.valid(obj) && registry.all_of<CompBaseProp, CompFightProp>(obj);
    }

    bool FormObjProp::isItem(entt::entity obj)
    {
        auto& registry = _context.registry();
        return obj != entt::null && registry.valid(obj) && registry.all_of<CompPickable>(obj);
    }

    void FormObjProp::updateRows(entt::entity obj)
    {
        if (obj != _obj)
        {
            _obj = obj;
            rebuildRows(obj);
        }

        updateValues();
    }

    void FormObjProp::rebuildRows(entt::entity obj)
    {
        _rows.clear();

        if (!_tableProps)
        {
            return;
        }

        // 行列数由 XML 的 <header> 配置，这里只按对象类型准备行
        _tableProps->clearRows();

        auto addRow = [this](const std::string& label, std::function<std::string()> value)
        {
            _rows.push_back(RowDef{label, std::move(value)});
            _tableProps->addRow({label, "-"});
        };

        if (obj == entt::null)
        {
            return;
        }

        // ---- 通用信息，放在最前面 ----
        addRow(Trans("ui_obj_name"), [this, obj]()
        {
            const auto* nameId = _context.registry().try_get<CompNameId>(obj);
            return nameId ? valueOrDash(nameId->name) : std::string("-");
        });

        addRow(Trans("ui_obj_cfg"), [this, obj]()
        {
            const auto* nameId = _context.registry().try_get<CompNameId>(obj);
            return nameId ? valueOrDash(nameId->cfg_id) : std::string("-");
        });

        addRow(Trans("ui_obj_pos"), [this, obj]()
        {
            const auto* trans = _context.registry().try_get<CompTransform>(obj);
            return trans ? std::format("{:.0f}, {:.0f}", trans->position.x, trans->position.y) : std::string("-");
        });

        addRow(Trans("ui_obj_type"), [this, obj]()
        {
            const auto* comm = _context.registry().try_get<CompComm>(obj);
            return comm ? Trans(objectTypeKey(comm->type)) : std::string("-");
        });

        if (isRole(obj))
        {
            addRow(Trans("ui_obj_camp"), [this, obj]()
            {
                const auto* comm = _context.registry().try_get<CompComm>(obj);
                return comm ? Trans(campKey(comm->side)) : std::string("-");
            });

            addRow(Trans("ui_obj_rank"), [this, obj]()
            {
                const auto* comm = _context.registry().try_get<CompComm>(obj);
                return comm ? Trans(rankKey(comm->rank)) : std::string("-");
            });

            addRow(Trans("ui_obj_major"), [this, obj]()
            {
                const auto* comm = _context.registry().try_get<CompComm>(obj);
                return comm ? Trans(professionKey(comm->profession)) : std::string("-");
            });

            // ---- 角色属性 ----
            addRow(Trans("LV"), [this, obj]()
            {
                const auto* base = _context.registry().try_get<CompBaseProp>(obj);
                return base ? std::to_string(base->lv) : std::string("-");
            });

            addRow(Trans("EXP"), [this, obj]()
            {
                const auto* base = _context.registry().try_get<CompBaseProp>(obj);
                return base ? std::to_string(base->exp) : std::string("-");
            });

            addRow(Trans("STR"), [this, obj]()
            {
                const auto* base = _context.registry().try_get<CompBaseProp>(obj);
                return base ? std::format("{:.0f}", base->str) : std::string("-");
            });

            addRow(Trans("CST"), [this, obj]()
            {
                const auto* base = _context.registry().try_get<CompBaseProp>(obj);
                return base ? std::format("{:.0f}", base->cst) : std::string("-");
            });

            addRow(Trans("DEX"), [this, obj]()
            {
                const auto* base = _context.registry().try_get<CompBaseProp>(obj);
                return base ? std::format("{:.0f}", base->dex) : std::string("-");
            });

            addRow(Trans("MET"), [this, obj]()
            {
                const auto* base = _context.registry().try_get<CompBaseProp>(obj);
                return base ? std::format("{:.0f}", base->met) : std::string("-");
            });

            addRow(Trans("HP"), [this, obj]()
            {
                const auto* fight = _context.registry().try_get<CompFightProp>(obj);
                return fight ? std::format("{:.0f} / {:.0f}", fight->hp, fight->hpm) : std::string("-");
            });

            addRow(Trans("HPR"), [this, obj]()
            {
                const auto* fight = _context.registry().try_get<CompFightProp>(obj);
                return fight ? std::format("{:.1f}", fight->hpr) : std::string("-");
            });

            addRow(Trans("ATK"), [this, obj]()
            {
                const auto* fight = _context.registry().try_get<CompFightProp>(obj);
                return fight ? std::format("{:.1f}", fight->atk) : std::string("-");
            });

            addRow(Trans("DEF"), [this, obj]()
            {
                const auto* fight = _context.registry().try_get<CompFightProp>(obj);
                return fight ? std::format("{:.1f}", fight->def) : std::string("-");
            });

            addRow(Trans("MVS"), [this, obj]()
            {
                const auto* fight = _context.registry().try_get<CompFightProp>(obj);
                return fight ? std::format("{:.1f}", fight->mvs) : std::string("-");
            });

            addRow(Trans("ATS"), [this, obj]()
            {
                const auto* fight = _context.registry().try_get<CompFightProp>(obj);
                return fight ? std::format("{:.1f}", fight->ats) : std::string("-");
            });

            addRow(Trans("ATD"), [this, obj]()
            {
                const auto* fight = _context.registry().try_get<CompFightProp>(obj);
                return fight ? std::format("{:.1f}", fight->atd) : std::string("-");
            });

            addRow(Trans("CRT"), [this, obj]()
            {
                const auto* fight = _context.registry().try_get<CompFightProp>(obj);
                return fight ? std::format("{:.1f}", fight->crt) : std::string("-");
            });

            addRow(Trans("PAR"), [this, obj]()
            {
                const auto* fight = _context.registry().try_get<CompFightProp>(obj);
                return fight ? std::format("{:.1f}", fight->par) : std::string("-");
            });
        }
        else if (isItem(obj))
        {
            addRow(Trans("ui_obj_amount"), [this, obj]()
            {
                const auto* pickable = _context.registry().try_get<CompPickable>(obj);
                return pickable ? std::to_string(pickable->amount) : std::string("-");
            });

            addRow(Trans("ui_obj_desc"), [this, obj]()
            {
                const auto* comm = _context.registry().try_get<CompComm>(obj);
                return comm ? valueOrDash(comm->desc) : std::string("-");
            });

            addRow(Trans("ui_obj_effect"), [this, obj]()
            {
                const auto* pickable = _context.registry().try_get<CompPickable>(obj);
                if (!pickable)
                {
                    return std::string("-");
                }

                const auto& text = pickable->funcs.empty() ? pickable->effect : pickable->funcs;
                return valueOrDash(text);
            });
        }
    }

    void FormObjProp::updateValues()
    {
        if (!_tableProps || !_lblName || !_lblLevel)
        {
            return;
        }

        for (int row = 0; row < (int)_rows.size(); ++row)
        {
            _tableProps->setCellText(row, 0, _rows[row].label);
            _tableProps->setCellText(row, 1, _rows[row].value());
        }

        if (_obj == entt::null)
        {
            _lblName->setText(Trans("ui_obj_none"));
            _lblLevel->setText("");
            return;
        }

        auto& registry = _context.registry();

        const auto* nameId = registry.try_get<CompNameId>(_obj);
        _lblName->setText(nameId ? nameId->name : "");

        const auto* base = registry.try_get<CompBaseProp>(_obj);
        const auto* pickable = registry.try_get<CompPickable>(_obj);

        if (base)
        {
            _lblLevel->setText(std::format("{} {}", Trans("LV"), base->lv));
        }
        else if (pickable)
        {
            _lblLevel->setText(std::format("x{}", pickable->amount));
        }
        else
        {
            _lblLevel->setText("");
        }
    }
}
