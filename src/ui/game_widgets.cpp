#include "game_widgets.h"

#include "utility/translator.h"

#include <algorithm>

namespace ui
{
    DeclareWidgetType(CardWidget, "card");
    DeclareWidgetType(CardGroup, "card_group");

    using namespace engine;


    CardWidget::CardWidget(const std::string& name, Widget* parent) : Group(name, parent)
    {
        _status[WidgetState::Normal] = WidgetUtils::normalStatus;
        _status[WidgetState::Hover] = WidgetUtils::hoveredStatus;
        _status[WidgetState::Selected] = WidgetUtils::selectedStatus;
        _status[WidgetState::Disabled] = WidgetUtils::disabledStatus;

        setState(WidgetState::Normal);

        setBorderRound(DefaultBorderRound);

        setBorderSize(DfaultBorderSize);

        setSize(DefaultSize);

        setMovable(true);

        setAcceptEvent(true);

        setCanDragOut(true);

        setClipChildren(false);
    }

    CardWidget::~CardWidget()
    {
    }

    bool CardWidget::onLoad(XmlNode* node)
    {
        if (!node) 
        { 
            return false; 
        }

        if (!Group::onLoad(node))
        {
            return false;
        }

        adjust();

        _title = getChild<Label>("lbl_name", true);
        _level = getChild<Label>("lbl_level", true);
        _major = getChild<Label>("lbl_major", true);
        _icon = getChild<Image>("lbl_icon", true);
        _desc = getChild<TextBox>("txt_desc", true);

        return true;
    }

    void CardWidget::setState(WidgetState state)
    {
        _state = state;
    }

    void CardWidget::onMouseEnter(const Vec2& mpos)
    {
        on_mouse_enter.emit(this);

        setState(WidgetState::Hover);
    }

    void CardWidget::onMouseLeave(const Vec2& mpos)
    {
        on_mouse_leave.emit(this);

        setState(WidgetState::Normal);
    }

    void CardWidget::onMouseLeftClick(const Vec2& mpos)
    {
        if (_state != WidgetState::Selected)
        {
            on_select.emit(this, true);
            setState(WidgetState::Selected);
        }
    }

    void CardWidget::onMouseLeftDrag(const Vec2& mpos, const Vec2& offset)
    {
        on_drag.emit(this);
    }

    void CardWidget::onMouseLeftDown(const Vec2& mpos)
    {
    }

    void CardWidget::onMouseLeftUp(const Vec2& mpos)
    {
    }

    void CardWidget::adjust()
    {
        if (!children().empty())
        {
            auto& child = children().front();
            if (child)
            {
                child->rawSetPos({ 0, 0 });
                child->rawSetSize(getContentSize());
            }
        }
    }

    WidgetStatus& CardWidget::status()
    {
        if (_state < WidgetState::Normal || _state >= WidgetState::Max)
            return Widget::status();
        return _status[_state];
    }

    void CardWidget::setTitle(const std::string& title) 
    {
        if(_title) _title->setText(title); 
    }
    
    void CardWidget::setDesc(const std::string& desc) 
    { 
        if(_desc) _desc->setText(desc); 
    }
    
    void CardWidget::setLevel(int level) 
    { 
        if(_level) _level->setText(std::to_string(level)); 
    }
    
    void CardWidget::setIcon(const std::string& icon) 
    { 
        if (_icon) _icon->setTexTile(icon);
    }

    void CardWidget::setProfession(const std::string& profession)
    {
        if (!_major)
        {
            return;
        }

        if (profession.empty())
        {
            _major->setText("");
            return;
        }

        _major->setText(Trans("major_" + profession));
    }

    std::string CardWidget::getCfgid() 
    { 
        return getData<std::string>("cfgid"); 
    }

    std::string CardWidget::getTitle() 
    { 
        return _title ? _title->text() : "";
    }

    std::string CardWidget::getDesc() 
    { 
        return _desc ? _desc->text() : "";
    }
    
    int CardWidget::getLevel() 
    { 
        return _level ? std::stoi(_level->text()) : 0; 
    }
    
    void CardWidget::onSizeChanged(const Vec2& oldPos, const Vec2& newPos)
    {
        adjust();
    }


    /////////////////////////////////////////////////////////////////

    CardGroup::CardGroup(const std::string& name, Widget* parent) : Group(name, parent)
    {
        _padding = { 10.0f, 10.0f, 10.0f, 10.0f };
        setClipChildren(false);
    }

    CardGroup::~CardGroup()
    {
    }

    CardWidget* CardGroup::addCard(const Properties& props)
    {
        auto cfgid = props["cfgid"].convert<std::string>();
        auto name = props["name"].convert<std::string>();
        auto desc = props["desc"].convert<std::string>();
        auto photo = props.get<std::string>("photo").value_or("");
        auto texture = props.get<std::string>("texture").value_or("");
        auto profession = props["profession"].convert<std::string>();

        auto lvopt = props.get<int>("level");
        int level = lvopt ? lvopt.value() : 0;

        auto widget = createChild<CardWidget>(name);
        widget->load(_tempCardNode);
        
        widget->setTitle(name);
        widget->setLevel(level);
        widget->setProfession(profession);
        widget->setDesc(desc);
        widget->setIcon(!photo.empty() ? photo : texture);
        widget->setData("cfgid", cfgid);
        widget->setData("index", (int)children().size());
     
        widget->on_drag.connect(this, &CardGroup::onChildDrag);
        widget->on_select.connect(this, &CardGroup::onChildSelect);
        widget->on_mouse_enter.connect(this, &CardGroup::onChildMouseEnter);
        widget->on_mouse_leave.connect(this, &CardGroup::onChildMouseLeave);

        adjustChildren();
        return widget;
    }

    void CardGroup::removeCard(CardWidget* cardWidget)
    {
        for (auto& widget : children()) {
            if (widget.get() == cardWidget)
            {
                removeChild(widget->name());
                
                adjustChildren();
                return;
            }
        }
    }

    int CardGroup::getInsertIndexAt(const Vec2& pos) const
    {
        int index = 0;
        for (const auto& widget : children())
        {
            auto card = dynamic_cast<CardWidget*>(widget.get());
            if (!card)
            {
                continue;
            }

            auto rect = card->getAbsRect();
            float middle = (_coord == Coordinate::Horizontal) ? rect.x + rect.w * 0.5f : rect.y + rect.h * 0.5f;
            float value = (_coord == Coordinate::Horizontal) ? pos.x : pos.y;
            if (value < middle)
            {
                return index;
            }

            index++;
        }

        return index;
    }

    void CardGroup::onChildSelect(CardWidget* card, bool selected)
    {
        if(selected)
        {
            adjustChildren();
        }
    }

    void CardGroup::onChildDrag(CardWidget* card)
    {
    }

    void CardGroup::onChildMouseEnter(CardWidget* card)
    {
        if (!card)
        {
            return;
        }

        if (getChildIndex(card) < 0)
        {
            restoreHoveredCard();
            return;
        }

        restoreHoveredCard();
        _hoverCard = card;
        _hoverCardIndex = getChildIndex(card);

        auto wpos = card->pos();
        wpos.y = -20;
        card->setPos(wpos);
        bringTop(card);
    }
    
    void CardGroup::onChildMouseLeave(CardWidget* card)
    {
        if (card == _hoverCard)
        {
            restoreHoveredCard();
        }
    }

    void CardGroup::restoreHoveredCard()
    {
        if (!_hoverCard)
        {
            return;
        }

        auto card = _hoverCard;
        auto index = _hoverCardIndex;

        _hoverCard = nullptr;
        _hoverCardIndex = -1;

        if (getChildIndex(card) < 0)
        {
            return;
        }

        // 鼠标悬停只临时改变绘制层级，离开时恢复卡牌在牌组中的真实顺序。
        auto widget = moveOut(card);
        addWidget(widget, index);
    }

    int CardGroup::getChildIndex(Widget* child) const
    {
        int index = 0;
        for (auto& widget : children())
        {
            if (widget.get() == child)
            {
                return index;
            }

            index++;
        }

        return -1;
    }

    void CardGroup::adjustChildren()
    {
        if (_overlap) 
        {
            overlapChildren();
        }
        else 
        {
            tileChildren();
        }

        refreshChildIndices();
    }

    void CardGroup::overlapChildren()
    {
        if (_coord == Coordinate::Horizontal) 
        {
            float contentWidth = getContentSize().x;
            float total = 0.0f;
            for (auto& card : children()) 
            {
                total += card->size().x;
            }

            float over = float(total - contentWidth) / children().size();

            Vec2 pos = { 0.0f, 0.0f };
            for (auto& widget : children())
            {
                auto card = dynamic_cast<CardWidget*>(widget.get());
                if(!card)
                {
                    continue;
                }

                card->setPos(pos);

                pos.x += card->size().x - over;
            }
        }
        else 
        {
            float contentHeight = getContentSize().y;
            float total = 0.0f;
            for (auto& card : children()) 
            {
                total += card->size().y;
            }

            float over = float(total - contentHeight) / children().size();

            Vec2 pos = { 0.0f, 0.0f };
            for (auto& card : children()) 
            {
                card->setPos(pos);
                pos.y += card->size().y - over;
            }
        }
    }

    void CardGroup::tileChildren()
    {
        int index = 0;
        for (auto& card : children()) 
        {
            float x = (_coord == Coordinate::Horizontal) ? index * (_space + card->size().x) : 0.0f;
            float y = (_coord == Coordinate::Vertical) ? index * (_space + card->size().y) : 0.0f;

            card->setPos({x, y});
            index++;
        }
    }

    void CardGroup::refreshChildIndices()
    {
        int index = 0;
        for (auto& widget : children())
        {
            widget->setData("index", index);
            index++;
        }
    }

    void CardGroup::onChildAdded(Widget* child)
    {
        adjustChildren();
    }

    void CardGroup::onChildRemoved(Widget* child)
    {
        if (child == _hoverCard)
        {
            _hoverCard = nullptr;
            _hoverCardIndex = -1;
        }

        adjustChildren();
    }

    void CardGroup::setOverlap(bool enable)
    {
        _overlap = enable;

        adjustChildren();
    }

    void CardGroup::setSpacing(float space)
    {
        _space = space;

        adjustChildren();
    }

    void CardGroup::setCoordinate(Coordinate coord)
    {
        _coord = coord;

        adjustChildren();
    }

    void CardGroup::onSizeChanged(const Vec2& oldPos, const Vec2& newPos)
    {
        adjustChildren();
    }

    void CardGroup::onPaddingChanged(const Vec4f& oldPadding, const Vec4f& newPadding)
    {
        adjustChildren();
    }

    bool CardGroup::onLoad(XmlNode* node)
    {
        if (!node || !Widget::onLoad(node)) 
        {
            return false;
        }

        _tempCardNode = node->FirstChildElement("card");

        _coord = WidgetUtils::getCoord(node->Attribute("coordinate"));

        loadGroupAttributes(node);

        _space = WidgetUtils::parseMetric(node->Attribute("space"));

        _overlap = node->BoolAttribute("overlap", true);
        
        adjustChildren();

        return true;
    }
}
