#pragma once

#include <functional>
#include <string>
#include <vector>

#include "game/ui/form_logic_base.h"

namespace game
{
    // 全屏对象属性面板，显示鼠标指向对象的通用信息与属性
    // 显示/隐藏由 GamePlayTileBattle 的 Ctrl 键逻辑控制
    class FormObjProp : public FormLogicBase
    {
    public:
        FormObjProp(const std::string& name) = delete;
        FormObjProp(const std::string& name, GameContext& context);
        ~FormObjProp();

        // 按鼠标指向的对象刷新面板
        void refresh();

        // 显示/隐藏面板
        void showProps();
        void hideProps();

    private:
        // 表格的一行：标签 + 取值函数
        struct RowDef
        {
            std::string label;
            std::function<std::string()> value;
        };

        void onUpdate(float delta) override;

        void onCloseClicked(ui::Button* btn);

        // 当前鼠标指向的对象，没有则返回 entt::null
        entt::entity hoveredObject();

        // 对象类型判断
        bool isRole(entt::entity obj);
        bool isItem(entt::entity obj);

        // 对象变化时重建行结构（角色和物品的行不同）
        void updateRows(entt::entity obj);

        void rebuildRows(entt::entity obj);

        // 只刷新已有行的值，避免每帧重建导致滚动位置被重置
        void updateValues();

    private:
        ui::TableBox* _tableProps = nullptr;
        ui::Label* _lblName = nullptr;
        ui::Label* _lblLevel = nullptr;

        std::vector<RowDef> _rows;

        // 当前显示的对象，变化时才重建行
        entt::entity _obj = entt::null;
    };
}
