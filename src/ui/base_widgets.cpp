#include "base_widgets.h"
#include "gui_manager.h"
#include "magic_enum/magic_enum.h"
#include "ui_utils.h"

#include <algorithm>

namespace ui 
{
    DeclareWidgetType(Image, "image");
    DeclareWidgetType(Label, "label");
    DeclareWidgetType(TextBox, "text");
    DeclareWidgetType(Button, "button");

    DeclareWidgetType(CheckBox, "check");
    DeclareWidgetType(RadioBox, "radio");

    DeclareWidgetType(RadioHLayGroup, "radio_hlay");
    DeclareWidgetType(RadioVLayGroup, "radio_vlay");

    DeclareWidgetType(ProgressBar, "progress");
    DeclareWidgetType(SliderBar, "slider");
    DeclareWidgetType(ListBox, "list");
    DeclareWidgetType(TableBox, "table");
    
    // --------------------------------------------------------------------

    Image::Image(const std::string& name, Widget* parent)
        : Widget(name, parent)
    {
        setBgColor(Color::White);
        setAcceptEvent(false);
    }

    bool Image::onLoad(XmlNode* node)
    {
        return true;
    }

    // --------------------------------------------------------------------

    const int Label::DefaultFontSize = 20;
    const std::string Label::DefaultFontName = "fonts/msyh.ttf";

    Label::Label(const std::string& name, Widget* parent)
        : Widget(name, parent)
    {
        adjust();
        setAcceptEvent(false);
    }

    void Label::setFont(const std::string& name, int size)
    {
        _fontName = name;
        _fontSize = size;

        adjust();
    }

    void Label::adjust()
    {
        if (_fontSize <= 0) {
            _fontSize = DefaultFontSize;
        }

        if (_fontName.empty()) {
            _fontName = DefaultFontName;
        }

        int fontPixelSize = std::max(1, (int)std::round(GuiManager::inst().uiToScreenScalar((float)_fontSize)));
        _font = GuiManager::inst().fontManager().get(HashString(_fontName.c_str()), fontPixelSize);
        _fontMetricsVersion = GuiManager::inst().metrics().version;
    }

    bool Label::onLoad(XmlNode* node)
    {
        if (!node) 
        {
            return false;
        }

        _text = WidgetUtils::parseTextAttribute(node->Attribute("text"));
        WidgetUtils::parseColorIfValid(status().text_color, node->Attribute("text_color"));

        _textPadding = WidgetUtils::parseVec2(node->Attribute("text_padding"));
        _textAlign = WidgetUtils::getAlign(node->Attribute("align"));

        _fontName = node->Attribute("font_name");
        _fontName = _fontName.empty() ? DefaultFontName : _fontName;
        _fontSize = (int)WidgetUtils::parseMetric(node->Attribute("font_size"), 20.0f);

        adjust();

        return true;
    }

    void Label::draw()
    {
        if (!visible())
        {
            return;
        }

        if (_fontMetricsVersion != GuiManager::inst().metrics().version)
        {
            adjust();
        }

        Widget::draw();

        auto& renderer = GuiManager::inst().renderer();
        auto textSize = GuiManager::inst().screenToUiDelta(renderer.getTextSize(_text, _font));
        auto realPos = getAbsPos();

        if(_textAlign == Align::Left)
        {
            realPos += _textPadding;
        }
        else if (_textAlign == Align::Center)
        {
            realPos += (size()-textSize) / 2.0f;
            realPos += _textPadding;
        }
        else if(_textAlign == Align::Right)
        {
            realPos += size() - textSize;
            realPos -= _textPadding;
        }
        else 
        {
            LogError("invalid text align: {}", magic_enum::enum_name(_textAlign));
        }

        auto& state = status();
        GuiManager::inst().painter().drawText(_text, _font, GuiManager::inst().uiToScreenPoint(realPos), state.text_color);
    }

    //////////////////////////////////////////////////////////////////////

    TextBox::TextBox(const std::string& name, Widget* parent) : Widget(name, parent)
    {
        adjust();
        setAcceptEvent(false);
    }

    TextBox::~TextBox()
    {
    }

    bool TextBox::onLoad(XmlNode* node)
    {
        if (!node)  
        { 
            return false; 
        }

        _fontName = node->Attribute("font_name");
        _fontName = _fontName.empty() ? Label::DefaultFontName : _fontName;
        _fontSize = (int)WidgetUtils::parseMetric(node->Attribute("font_size"), 20.0f);

        _text = WidgetUtils::parseTextAttribute(node->Attribute("text"));
        WidgetUtils::parseColorIfValid(_text_color, node->Attribute("text_color"));

        adjust();
        return true;
    }

    void TextBox::setFont(const std::string& name, int size)
    {
        _fontName = name;
        _fontSize = size;
        adjust();
    }

    void TextBox::adjust()
    {
        if (_fontSize <= 0) {
            _fontSize = Label::DefaultFontSize;
        }

        if (_fontName.empty()) {
            _fontName = Label::DefaultFontName;
        }

        int fontPixelSize = std::max(1, (int)std::round(GuiManager::inst().uiToScreenScalar((float)_fontSize)));
        _font = GuiManager::inst().fontManager().get(HashString(_fontName.c_str()), fontPixelSize);
        _fontMetricsVersion = GuiManager::inst().metrics().version;
    }

    void TextBox::draw()
    {
        if (!visible())
        {
            return;
        }

        if (_fontMetricsVersion != GuiManager::inst().metrics().version)
        {
            adjust();
        }

        auto realPos = getAbsPos();

        GuiManager::inst().painter().drawText(text(), _font, GuiManager::inst().uiToScreenPoint(realPos), _text_color, GuiManager::inst().uiToScreenScalar(size().x));
    }

    //////////////////////////////////////////////////////////////////////

    Button::Button(const std::string& name, Widget* parent) : Label(name, parent)
    {
        setState(WidgetState::Normal);
        setAcceptEvent(true);

        _status[WidgetState::Normal] = WidgetUtils::normalStatus;
        _status[WidgetState::Hover] = WidgetUtils::hoveredStatus;
        _status[WidgetState::Pressed] = WidgetUtils::pressedStatus;
        _status[WidgetState::Disabled] = WidgetUtils::disabledStatus;
    }

    Button::~Button()
    {
    }

    TexTile* getTextureIfValid(const char* tile, TexTile* def_textile)
    {
        auto tex_tile = GuiManager::inst().getCfgTexTile(tile);
        if(tex_tile) return tex_tile;
        return def_textile;
    }

    bool Button::onLoad(XmlNode* node)
    {
        if (!Label::onLoad(node)) 
        {
            return false;
        }

        auto& normal = _status[WidgetState::Normal];
        auto& hover = _status[WidgetState::Hover];
        auto& press = _status[WidgetState::Pressed];
        auto& disable = _status[WidgetState::Disabled];

        WidgetUtils::parseColorIfValid(normal.text_color,  node->Attribute("text_color"));
        WidgetUtils::parseColorIfValid(hover.text_color,   node->Attribute("text_color"));
        WidgetUtils::parseColorIfValid(press.text_color,   node->Attribute("text_color"));
        WidgetUtils::parseColorIfValid(disable.text_color, node->Attribute("text_color"));

        WidgetUtils::parseColorIfValid(hover.text_color,    node->Attribute("text_color_hover"));
        WidgetUtils::parseColorIfValid(press.text_color,    node->Attribute("text_color_press"));
        WidgetUtils::parseColorIfValid(disable.text_color,  node->Attribute("text_color_disable"));

        WidgetUtils::parseColorIfValid(normal.border_color,  node->Attribute("border_color"));
        WidgetUtils::parseColorIfValid(hover.border_color,   node->Attribute("border_color"));
        WidgetUtils::parseColorIfValid(press.border_color,   node->Attribute("border_color"));
        WidgetUtils::parseColorIfValid(disable.border_color, node->Attribute("border_color"));

        WidgetUtils::parseColorIfValid(hover.border_color,   node->Attribute("border_color_hover"));
        WidgetUtils::parseColorIfValid(press.border_color,   node->Attribute("border_color_press"));
        WidgetUtils::parseColorIfValid(disable.border_color, node->Attribute("border_color_disable"));

        WidgetUtils::parseColorIfValid(normal.ground_color,  node->Attribute("ground_color"));
        WidgetUtils::parseColorIfValid(hover.ground_color,   node->Attribute("ground_color"));
        WidgetUtils::parseColorIfValid(press.ground_color,   node->Attribute("ground_color"));
        WidgetUtils::parseColorIfValid(disable.ground_color, node->Attribute("ground_color"));

        WidgetUtils::parseColorIfValid(hover.ground_color,   node->Attribute("ground_color_hover"));
        WidgetUtils::parseColorIfValid(press.ground_color,   node->Attribute("ground_color_press"));
        WidgetUtils::parseColorIfValid(disable.ground_color, node->Attribute("ground_color_disable"));

        normal.texture  = GuiManager::inst().getCfgTexTile(node->Attribute("texture"));
        hover.texture   = GuiManager::inst().getCfgTexTile(node->Attribute("texture"));
        press.texture   = GuiManager::inst().getCfgTexTile(node->Attribute("texture"));
        disable.texture = GuiManager::inst().getCfgTexTile(node->Attribute("texture"));

        hover.texture   = getTextureIfValid(node->Attribute("texture_hover"), hover.texture);
        press.texture   = getTextureIfValid(node->Attribute("texture_press"), press.texture);
        disable.texture = getTextureIfValid(node->Attribute("texture_disable"), disable.texture);

        bool disabled = node->BoolAttribute("disable", false);
        setState(disabled ? WidgetState::Disabled : WidgetState::Normal);

        return true;
    }

    void Button::setState(WidgetState state)
    {
        _state = state;
    }

    void Button::onMouseEnter(const Vec2& pos) 
    {
        if (disabled()) {
            return;
        }
        setState(WidgetState::Hover);
    }

    void Button::onMouseLeave(const Vec2& pos) 
    {
        if (disabled()) {
            return;
        }
        setState(WidgetState::Normal);
    }

    void Button::onMouseLeftClick(const Vec2& pos)
    {
        if (disabled()) {
            return;
        }
        on_click.emit(this);
        setState(WidgetState::Hover);
    }

    void Button::onMouseLeftDown(const Vec2& pos) 
    {
        if (disabled()) {
            return;
        }
        setState(WidgetState::Pressed);
    }

    void Button::onMouseLeftUp(const Vec2& pos) 
    {
        if (disabled()) {
            return;
        }
        setState(WidgetState::Normal);
    }

    WidgetStatus& Button::status()
    { 
        if(_state<WidgetState::Normal || _state>=WidgetState::Max)
            return Widget::status();
        return _status[_state]; 
    }

    /////////////////////////////////////////////////////////////////


    CheckBox::CheckBox(const std::string& name, Widget* parent) 
        : Button(name, parent)
    {
        _status[WidgetState::Selected] = WidgetUtils::selectedStatus;
        _status[WidgetState::SelectedHover] = WidgetUtils::selectHoverStatus;
    }

    bool CheckBox::onLoad(XmlNode* node)
    {
        if (!Button::onLoad(node)) {
            return false;
        }

        _checked = node->BoolAttribute("checked");

        adjust();

        return true;
    }

    void CheckBox::adjust()
    {
        if(_checked)
        {
            setState(WidgetState::Selected);
        }
        else 
        {
            setState(WidgetState::Normal);
        }
    }

    void CheckBox::setChecked(bool checked)
    {
        if (checked == _checked) 
        { 
            return; 
        }

        _checked = checked;
        on_check_changed.emit(this);
        
        adjust();
    }

    void CheckBox::onMouseEnter(const Vec2& pos) 
    {
        if(_checked)
        {
            setState(WidgetState::SelectedHover);
        }
        else 
        {
            setState(WidgetState::Hover);
        }
    }

    void CheckBox::onMouseLeave(const Vec2& pos) 
    {
        if(_checked)
        {
            setState(WidgetState::Selected);
        }
        else 
        {
            setState(WidgetState::Normal);
        }
    }

    void CheckBox::onMouseLeftClick(const Vec2& pos)
    {
        setChecked(!checked());
    }

    void CheckBox::onMouseLeftDown(const Vec2& pos) 
    {
        //setState(WidgetState::Selected);
    }

    void CheckBox::onMouseLeftUp(const Vec2& pos) 
    {
        //onMouseEnter(pos);
    }


    /////////////////////////////////////////////////////////////////


    RadioBox::RadioBox(const std::string& name, Widget* parent) : CheckBox(name, parent)
    {
    }

    void RadioBox::onMouseLeftClick(const Vec2& pos)
    {
        if (!checked())
        {
            setChecked(!checked());
        }
    }

    void RadioBox::setChecked(bool checked)
    {
        if (checked == _checked)
        {
            return;
        }

        _checked = checked;
        on_selected.emit(this);

        adjust();
    }
    
    bool RadioBox::onLoad(XmlNode* node)
    {
        if (!CheckBox::onLoad(node))
        {
            return false;
        }

        adjust();
        return true;
    }

    /////////////////////////////////////////////////////////////////

    RadioGroupImpl::RadioGroupImpl(Group* group) : _group(group)
    {
    }

    RadioGroupImpl::~RadioGroupImpl()
    {
    }

    int RadioGroupImpl::addItem(const std::string& text) 
    {
        auto index = (int)itemCount();
        auto ctrl = _group->createChild<RadioBox>(fmt::format("__radio_{}__", index));
        ctrl->setText(text);
        ctrl->setData("__item_index__", index);
        ctrl->on_selected.connect(this, &RadioGroupImpl::onItemSelect);

        _items.push_back(ctrl);
        return index;
    }

    void RadioGroupImpl::removeItem(int index) 
    {
        Widget* widget = nullptr;

        for (auto& item : _group->children()) {
            auto item_index = item->getData<int>("__item_index__");
            if (item_index == index) {
                widget = item.get();
                _group->removeChild(item->name());
                break;
            }
        }

        if (widget) 
        {
            for (auto it = _items.begin(); it != _items.end(); it++) {
                if (widget == *it) {
                    _items.erase(it);
                    break;
                }
            }
        }
    }

    void RadioGroupImpl::clearItems()
    {
        for (auto it = _items.begin(); it != _items.end(); ) 
        {
            auto widget = *it;
            if (widget) 
            {
                _group->removeChild(widget->name());
            }

            it = _items.erase(it);
        }
    }

    size_t RadioGroupImpl::itemCount() 
    {
        return _items.size(); 
    }

    int RadioGroupImpl::getSelectIndex() 
    {
        for (auto& item : _group->children()) {
            auto cb = dynamic_cast<CheckBox*>(item.get());
            if (cb && cb->checked()) {
                auto item_index = item->getData<int>("__item_index__");
                return item_index;
            }
        }
        return -1;
    }

    void RadioGroupImpl::setSelectItem(int index) 
    {
        for (auto& item : _group->children()) {
            auto cb = dynamic_cast<CheckBox*>(item.get());
            if (cb) {
                if (cb->checked()) { 
                    cb->setChecked(false); 
                }

                auto item_index = item->getData<int>("__item_index__");
                if (item_index == index) {
                    cb->setChecked(true);
                }
            }
        }
    }

    void RadioGroupImpl::onItemSelect(RadioBox* cb) 
    {
        if (!cb || !cb->checked()) {
            return;
        }

        auto select = cb->checked();
        auto index = cb->getData<int>("__item_index__");

        for (auto& item : _group->children()) {
            auto cb = dynamic_cast<CheckBox*>(item.get());
            if (cb) {
                auto item_index = item->getData<int>("__item_index__");
                if (item_index != index) {
                    cb->setChecked(false);
                }
            }
        }

        on_item_select.emit(index);
    }

    /////////////////////////////////////////////////////////////////

    RadioHLayGroup::RadioHLayGroup(const std::string& name, Widget* parent) : HorizontalLayout(name, parent)
    {
        _radioGroup = std::make_unique<RadioGroupImpl>(this);
        _radioGroup->on_item_select.connect([this](int v) { on_item_select.emit(v); });
    }

    int RadioHLayGroup::addItem(const std::string& text)
    {
        return _radioGroup->addItem(text);
    }

    void RadioHLayGroup::removeItem(int index)
    {
        _radioGroup->removeItem(index);
    }

    int RadioHLayGroup::getSelectIndex()
    {
        return _radioGroup->getSelectIndex();
    }

    void RadioHLayGroup::setSelectItem(int index)
    {
        return _radioGroup->setSelectItem(index);
    }

    bool RadioHLayGroup::onLoad(XmlNode* node)
    {
        if (!HorizontalLayout::onLoad(node))
        {
            return false;
        }

        return true;
    }

    /////////////////////////////////////////////////////////////////

    RadioVLayGroup::RadioVLayGroup(const std::string& name, Widget* parent) : VerticalLayout(name, parent)
    {
        _radioGroup = std::make_unique<RadioGroupImpl>(this);
        _radioGroup->on_item_select.connect([this](int v) { on_item_select.emit(v); });
    }

    int RadioVLayGroup::addItem(const std::string& text)
    {
        return _radioGroup->addItem(text);
    }

    void RadioVLayGroup::removeItem(int index)
    {
        _radioGroup->removeItem(index);
    }

    int RadioVLayGroup::getSelectIndex()
    {
        return _radioGroup->getSelectIndex();
    }

    void RadioVLayGroup::setSelectItem(int index)
    {
        return _radioGroup->setSelectItem(index);
    }

    bool RadioVLayGroup::onLoad(XmlNode* node)
    {
        if (!VerticalLayout::onLoad(node))
        {
            return false;
        }

        return true;
    }

    /////////////////////////////////////////////////////////////////
    ProgressBar::ProgressBar(const std::string& name, Widget* parent)
        : Group(name, parent)
    {
        _foreground = createChild<Widget>("_foreground_");
        _foreground->setBgColor(Color::LightBlue);

        setBgColor(Color::PaleBlue);
        setSize(DefaultSize);
        setProgress(0);
    }

    void ProgressBar::setDirection(Coordinate dir) 
    { 
        _direction = dir; 
        setProgress(_progress);
    }

    void ProgressBar::setProgress(float progress)
    {
        _progress = progress;

        Vec2 foreSize = {0, 0};

        if(_direction == Coordinate::Horizontal)
        {
            foreSize.x = progress * size().x;
            foreSize.y = size().y;
        }
        else 
        {
            foreSize.x = size().x;
            foreSize.y = progress * size().y;

            Vec2 fore_pos = _foreground->pos();
            fore_pos.y = size().y - foreSize.y;
            _foreground->setPos(fore_pos);
        }

        _foreground->setSize(foreSize);
    }

    void ProgressBar::onSizeChanged(const Vec2& oldSz, const Vec2& newSz)
    {
        setProgress(_progress);
    }

    bool ProgressBar::onLoad(XmlNode* node)
    {
        if (!Group::onLoad(node))
        {
            return false;
        }

        Color bgcolor = Color::LightBlue;
        WidgetUtils::parseColorIfValid(bgcolor, node->Attribute("fore_color"));

        _foreground->setBgColor(bgcolor);

        auto direction = WidgetUtils::getCoord(node->Attribute("coordinate"));
        setDirection(direction);

        auto value = node->FloatAttribute("value");
        setProgress(value);

        return true;
    }

    /////////////////////////////////////////////////////////////////

    SliderBlock::SliderBlock(const std::string& name, Widget* parent) : Button(name, parent)
    {
        setMovable(true);
    }

    void SliderBlock::onMouseLeftDown(const Vec2& pos)
    {
        if (!parent()) return;

        auto parent_wgt = dynamic_cast<SliderBar*>(parent());
        if (parent_wgt)
        {
            parent_wgt->onMouseLeftDown(pos);
        }
    }

    void SliderBlock::onMouseLeftDrag(const Vec2& pos, const Vec2& offset) 
    {
        if(!parent()) return;

        auto parent_wgt = dynamic_cast<SliderBar*>(parent());
        if(parent_wgt)
        {
            parent_wgt->onSliderBlockDrag(pos, offset);
        }
    }

    bool SliderBlock::onLoad(XmlNode* node)
    {
        if (!Button::onLoad(node))
        {
            return false;
        }

        return true;
    }

    SliderBar::SliderBar(const std::string& name, Widget* parent) 
        : Group(name, parent)
    {
        _slider = createChild<SliderBlock>("_slider_");

        setMovable(true);

        setBgColor(Color::Pale);

        setSize(DefaultSize);

        adjustSliderSize();

        setValue(0);
    }

    void SliderBar::setMaxValue(float maxValue)
    {
        _maxValue = std::max(0.0f, maxValue);
        setValue(_value);
    }

    void SliderBar::rawSetMaxValue(float maxval)
    {
        _maxValue = std::max(0.0f, maxval);
        rawSetValue(_value);
    }

    void SliderBar::setDirection(Coordinate dir) 
    { 
        _direction = dir; 

        setValue(_value);

        adjustSliderSize();
    }

    void SliderBar::setSize(const Vec2& sz)
    {
        Group::setSize(sz);
        adjustSliderSize();
    }

    void SliderBar::rawSetSize(const Vec2& sz)
    {
        Group::rawSetSize(sz);
        adjustSliderSize();
    }

    void SliderBar::rawSetValue(float value)
    {
        _value = std::clamp(value, 0.0f, _maxValue);
    }

    void SliderBar::setValue(float value) 
    { 
        rawSetValue(value);

        auto sliderPos = _slider->pos();
        float progress = _maxValue > 0.0f ? std::clamp(_value / _maxValue, 0.0f, 1.0f) : 0.0f;

        if (_direction == Coordinate::Horizontal)
        {
            sliderPos.x = progress * (size().x - _slider->size().x);
            sliderPos.y = (size().y - _slider->size().y) / 2.0f;
        }
        else
        {
            sliderPos.x = (size().x - _slider->size().x) / 2.0f;
            sliderPos.y = progress * (size().y - _slider->size().y);
        }

        _slider->setPos(sliderPos);

        on_value_changed.emit(this);
    }

    void SliderBar::adjustSliderSize()
    {
        float progress = _maxValue > 0.0f ? std::clamp(_value / _maxValue, 0.0f, 1.0f) : 0.0f;

        auto sliderPos = _slider->pos();
        Vec2 sliderSize;

        if(_direction == Coordinate::Horizontal)
        {
            sliderSize.x = size().y * 2;
            sliderSize.y = size().y;

            sliderPos.x = progress * (size().x - sliderSize.x);
            sliderPos.y = (size().y - sliderSize.y) / 2.0f;
        }
        else 
        {
            sliderSize.x = size().x;
            sliderSize.y = size().x * 2;

            sliderPos.x = (size().x - sliderSize.x) / 2.0f;
            sliderPos.y = progress * (size().y - sliderSize.y);
        }

        _slider->setPos(sliderPos);
        _slider->setSize(sliderSize);
    }

    void SliderBar::onMouseLeftDown(const Vec2& pos)
    {
        _beginValue = _value;
        _beginPos = pos;
    }

    void SliderBar::onSliderBlockDrag(const Vec2& pos, const Vec2& offset)
    {
        _maxValue = _maxValue==0 ? 100 : _maxValue;
        _maxValue = std::max(_maxValue, _value);

        Vec2 totalOffset = pos - _beginPos;
        auto realSize = size() - _slider->size();

        float poffset = (_direction == Coordinate::Horizontal) ? totalOffset.x / realSize.x : totalOffset.y / realSize.y;
        float value = _beginValue + poffset * _maxValue;

        setValue(value);
    }

    bool SliderBar::onLoad(XmlNode* node)
    {
        if (!Group::onLoad(node))
        {
            return false;
        }

        auto direction = WidgetUtils::getCoord(node->Attribute("coordinate"));
        setDirection(direction);

        auto maxValue = node->FloatAttribute("max_value", 100.0f);
        setMaxValue(maxValue);

        auto value = node->FloatAttribute("value");
        setValue(value);

        adjustSliderSize();
        
        return true;
    }

    // ------------------------------------------------------------------------------------------

    ListBox::ListBox(const std::string& name, Widget* parent) : ExpandGroup(name, parent)
    {
        _radioGroup = std::make_unique<RadioGroupImpl>(this);
        _radioGroup->on_item_select.connect([this](int v) { on_item_select.emit(v); });
    }

    ListBox::~ListBox()
    {
    }

    void ListBox::setItemHeight(float height)
    {
        _itemHeight = height;
        
        const auto& items = _radioGroup->items();
        for (auto& item : items) 
        {
            auto& sz = item->size();
            item->setSize({sz.x, height});
        }
    }

    size_t ListBox::itemCount()
    {
        return _radioGroup->itemCount();
    }

    int ListBox::addItem(const std::string& text)
    {
        auto index = _radioGroup->addItem(text);
        auto name = fmt::format("__radio_{}__", index);
        auto ctrl = getChild<RadioBox>(name);
        if (ctrl) 
        {
            ctrl->setSize({size().x, _itemHeight});
            ctrl->setPos({ 0, _itemHeight * index });
        }
        return index;
    }

    void ListBox::removeItem(int index)
    {
        _radioGroup->removeItem(index);

        auto& items = _radioGroup->items();
        for (auto& item : items) {
            if (item) {
                item->setSize({ size().x, _itemHeight });
                item->setPos({ 0, _itemHeight * _radioGroup->itemCount() });
            }
        }
    }

    void ListBox::clear()
    {
        _radioGroup->clearItems();
    }

    int ListBox::getSelectIndex()
    {
        return _radioGroup->getSelectIndex();
    }

    void ListBox::setSelectItem(int index)
    {
        return _radioGroup->setSelectItem(index);
    }

    bool ListBox::onLoad(XmlNode* node)
    {
        if (!ExpandGroup::onLoad(node))
        {
            return false;
        }

        _itemHeight = WidgetUtils::parseMetric(node->Attribute("item_height"), 25.0f);
        
        return true;
    }

    // ------------------------------------------------------------------------------------------

    TableBox::TableBox(const std::string& name, Widget* parent) : Group(name, parent)
    {
        // 表格需要自己接收点击，才能换算成被点击的行
        setAcceptEvent(true);
        adjust();
    }

    TableBox::~TableBox()
    {
    }

    int TableBox::addColumn(const std::string& title, float width, Align align)
    {
        Column col;
        col.title = title;
        col.width = width;
        col.align = align;

        _columns.push_back(col);

        return (int)_columns.size() - 1;
    }

    void TableBox::clearColumns()
    {
        _columns.clear();
        _selectIndex = -1;
    }

    const TableBox::Column& TableBox::column(int index) const
    {
        static const Column emptyColumn;

        if (index < 0 || (size_t)index >= _columns.size())
        {
            return emptyColumn;
        }

        return _columns[index];
    }

    int TableBox::addRow(const std::vector<std::string>& cells)
    {
        _rows.push_back(cells);
        adjust();

        return (int)_rows.size() - 1;
    }

    bool TableBox::setCellText(int row, int column, const std::string& text)
    {
        if (row < 0 || (size_t)row >= _rows.size())
        {
            return false;
        }

        if (column < 0 || (size_t)column >= _columns.size())
        {
            return false;
        }

        auto& cells = _rows[row];
        if ((size_t)column >= cells.size())
        {
            cells.resize(_columns.size());
        }

        cells[column] = text;

        return true;
    }

    void TableBox::clearRows()
    {
        _rows.clear();
        _selectIndex = -1;

        adjust();
    }

    void TableBox::setSelectIndex(int index)
    {
        if (index < -1)
        {
            return;
        }

        if (index >= 0 && (size_t)index >= _rows.size())
        {
            return;
        }

        if (_selectIndex == index)
        {
            return;
        }

        _selectIndex = index;

        on_row_select.emit(index);
    }

    void TableBox::setRowHeight(float height)
    {
        _rowHeight = std::max(1.0f, height);

        adjust();
    }

    void TableBox::setHeaderHeight(float height)
    {
        _headerHeight = std::max(0.0f, height);

        adjust();
    }

    void TableBox::setFont(const std::string& name, int size)
    {
        _fontName = name;
        _fontSize = size;

        adjust();
    }

    void TableBox::setScrollOffset(float offset)
    {
        _scrollOffset = std::clamp(offset, 0.0f, maxScrollOffset());
    }

    bool TableBox::acceptChildElement(XmlNode* node) const
    {
        // 表头配置不是控件
        return node && std::string(node->Name()) != "header";
    }

    void TableBox::parseHeader(XmlNode* node)
    {
        if (!node)
        {
            return;
        }

        // 表头高度与文字颜色，不配就沿用 XML 属性或默认值
        setHeaderHeight(WidgetUtils::parseMetric(node->Attribute("height"), _headerHeight));

        WidgetUtils::parseColorIfValid(_headerBgColor, node->Attribute("bg_color"));
        WidgetUtils::parseColorIfValid(_headerTextColor, node->Attribute("text_color"));

        // 列：title 列名，width 列宽（0 为均分剩余宽度），align 对齐
        for (auto* col = node->FirstChildElement("column"); col; col = col->NextSiblingElement("column"))
        {
            auto title = WidgetUtils::parseTextAttribute(col->Attribute("title"));
            float width = WidgetUtils::parseMetric(col->Attribute("width"), 0.0f);

            const char* alignStr = col->Attribute("align");
            Align align = alignStr ? WidgetUtils::getAlign(alignStr) : Align::Left;

            addColumn(title, width, align);
        }
    }

    bool TableBox::onLoad(XmlNode* node)
    {
        if (!node)
        {
            return false;
        }

        // 先解析表头配置，Group::onLoad 会跳过 <header> 本身
        parseHeader(node->FirstChildElement("header"));

        if (!Group::onLoad(node))
        {
            return false;
        }

        setHeaderHeight(WidgetUtils::parseMetric(node->Attribute("header_height"), _headerHeight));
        setRowHeight(WidgetUtils::parseMetric(node->Attribute("row_height"), _rowHeight));

        _fontName = node->Attribute("font_name");
        _fontName = _fontName.empty() ? Label::DefaultFontName : _fontName;
        _fontSize = (int)WidgetUtils::parseMetric(node->Attribute("font_size"), (float)Label::DefaultFontSize);

        WidgetUtils::parseColorIfValid(_headerBgColor, node->Attribute("header_bg_color"));
        WidgetUtils::parseColorIfValid(_headerTextColor, node->Attribute("header_text_color"));
        WidgetUtils::parseColorIfValid(_textColor, node->Attribute("text_color"));
        WidgetUtils::parseColorIfValid(_selectColor, node->Attribute("select_color"));
        WidgetUtils::parseColorIfValid(_lineColor, node->Attribute("line_color"));

        adjust();

        return true;
    }

    void TableBox::onSizeChanged(const Vec2& oldPos, const Vec2& newPos)
    {
        Group::onSizeChanged(oldPos, newPos);

        // 尺寸变化后可视区域变了，重新夹取滚动偏移
        setScrollOffset(_scrollOffset);
    }

    void TableBox::adjust()
    {
        if (_fontSize <= 0)
        {
            _fontSize = Label::DefaultFontSize;
        }

        if (_fontName.empty())
        {
            _fontName = Label::DefaultFontName;
        }

        int fontPixelSize = std::max(1, (int)std::round(GuiManager::inst().uiToScreenScalar((float)_fontSize)));
        _font = GuiManager::inst().fontManager().get(HashString(_fontName.c_str()), fontPixelSize);
        _fontMetricsVersion = GuiManager::inst().metrics().version;

        setScrollOffset(_scrollOffset);
    }

    float TableBox::columnWidth(int index) const
    {
        if (index < 0 || (size_t)index >= _columns.size())
        {
            return 0.0f;
        }

        if (_columns[index].width > 0.0f)
        {
            return _columns[index].width;
        }

        // 没有指定宽度的列均分剩余宽度
        float fixedWidth = 0.0f;
        int autoCount = 0;

        for (auto& col : _columns)
        {
            if (col.width > 0.0f)
            {
                fixedWidth += col.width;
            }
            else
            {
                autoCount++;
            }
        }

        if (autoCount <= 0)
        {
            return 0.0f;
        }

        float restWidth = std::max(0.0f, size().x - fixedWidth);

        return restWidth / (float)autoCount;
    }

    float TableBox::columnOffset(int index) const
    {
        float offset = 0.0f;

        for (int i = 0; i < index; ++i)
        {
            offset += columnWidth(i);
        }

        return offset;
    }

    float TableBox::contentHeight() const
    {
        return _headerHeight + _rowHeight * (float)_rows.size();
    }

    float TableBox::maxScrollOffset() const
    {
        return std::max(0.0f, contentHeight() - size().y);
    }

    int TableBox::rowAt(const Vec2& localPos) const
    {
        if (localPos.y < _headerHeight)
        {
            return -1;
        }

        float rowTop = localPos.y - _headerHeight + _scrollOffset;
        if (rowTop < 0.0f)
        {
            return -1;
        }

        int index = (int)(rowTop / _rowHeight);
        if (index < 0 || (size_t)index >= _rows.size())
        {
            return -1;
        }

        return index;
    }

    void TableBox::draw()
    {
        if (!visible())
        {
            return;
        }

        if (_fontMetricsVersion != GuiManager::inst().metrics().version)
        {
            adjust();
        }

        auto& gui = GuiManager::inst();
        bool pushedClip = clipChildren();

        if (pushedClip)
        {
            gui.painter().pushClipRect(gui.uiToScreenRect(getClipRect()));
        }

        // 先画控件自身背景，再叠加表格内容
        Widget::draw();

        drawHeader();
        drawRows();
        drawGridLines();

        for (auto& child : children())
        {
            child->draw();
        }

        if (pushedClip)
        {
            gui.painter().popClipRect();
        }
    }

    void TableBox::drawHeader()
    {
        if (_columns.empty())
        {
            return;
        }

        auto& gui = GuiManager::inst();
        auto absPos = getAbsPos();

        Rect headerRect = { absPos.x, absPos.y, size().x, _headerHeight };
        if (_headerBgColor.isValid())
        {
            gui.painter().fillRect(_headerBgColor, gui.uiToScreenRect(headerRect));
        }

        for (int i = 0; i < (int)_columns.size(); ++i)
        {
            Rect cell = { absPos.x + columnOffset(i), absPos.y, columnWidth(i), _headerHeight };
            drawCellText(_columns[i].title, cell, _columns[i].align, _headerTextColor);
        }
    }

    void TableBox::drawRows()
    {
        if (_rows.empty())
        {
            return;
        }

        auto& gui = GuiManager::inst();
        auto absPos = getAbsPos();

        float viewTop = absPos.y + _headerHeight;
        float viewBottom = absPos.y + size().y;

        for (int row = 0; row < (int)_rows.size(); ++row)
        {
            float rowTop = viewTop + _rowHeight * (float)row - _scrollOffset;

            // 完全滚到表头之上或可视区之下的行直接跳过
            if (rowTop + _rowHeight <= viewTop)
            {
                continue;
            }

            if (rowTop >= viewBottom)
            {
                break;
            }

            if (row == _selectIndex)
            {
                Rect rowRect = { absPos.x, rowTop, size().x, _rowHeight };
                gui.painter().fillRect(_selectColor, gui.uiToScreenRect(rowRect));
            }

            auto& cells = _rows[row];
            for (int col = 0; col < (int)_columns.size() && (size_t)col < cells.size(); ++col)
            {
                Rect cell = { absPos.x + columnOffset(col), rowTop, columnWidth(col), _rowHeight };
                drawCellText(cells[col], cell, _columns[col].align, _textColor);
            }
        }
    }

    void TableBox::drawGridLines()
    {
        if (_columns.empty())
        {
            return;
        }

        auto& gui = GuiManager::inst();
        auto absPos = getAbsPos();

        float thickness = std::max(1.0f, gui.uiToScreenScalar(1.0f));
        float viewTop = absPos.y + _headerHeight;
        float viewBottom = absPos.y + size().y;
        float right = absPos.x + size().x;

        // 每行底部横线
        for (int row = 0; row < (int)_rows.size(); ++row)
        {
            float y = viewTop + _rowHeight * (float)(row + 1) - _scrollOffset;
            if (y <= viewTop || y > viewBottom)
            {
                continue;
            }

            gui.painter().drawLine(_lineColor,
                gui.uiToScreenPoint({ absPos.x, y }),
                gui.uiToScreenPoint({ right, y }), thickness);
        }

        // 每列右边界
        for (int col = 0; col < (int)_columns.size(); ++col)
        {
            float x = absPos.x + columnOffset(col) + columnWidth(col);
            if (x <= absPos.x || x > right)
            {
                continue;
            }

            gui.painter().drawLine(_lineColor,
                gui.uiToScreenPoint({ x, absPos.y }),
                gui.uiToScreenPoint({ x, viewBottom }), thickness);
        }

        // 表头底线不随滚动移动，单独画一条
        gui.painter().drawLine(_lineColor,
            gui.uiToScreenPoint({ absPos.x, viewTop }),
            gui.uiToScreenPoint({ right, viewTop }), thickness);
    }

    void TableBox::drawCellText(const std::string& text, const Rect& cell, Align align, const Color& color)
    {
        if (text.empty() || !_font)
        {
            return;
        }

        auto& gui = GuiManager::inst();
        auto textSize = gui.screenToUiDelta(gui.renderer().getTextSize(text, _font));

        const float padding = 4.0f;

        float x = cell.x + padding;
        float y = cell.y + (cell.h - textSize.y) * 0.5f;

        if (align == Align::Center)
        {
            x = cell.x + (cell.w - textSize.x) * 0.5f;
        }
        else if (align == Align::Right)
        {
            x = cell.x + cell.w - textSize.x - padding;
        }

        // 文字超出单元格时裁剪，避免压到相邻列
        gui.painter().pushClipRect(gui.uiToScreenRect(cell));
        gui.painter().drawText(text, _font, gui.uiToScreenPoint({ x, y }), color);
        gui.painter().popClipRect();
    }

    void TableBox::onMouseLeftClick(const Vec2& pos)
    {
        int row = rowAt(pos - getAbsPos());
        if (row < 0)
        {
            return;
        }

        setSelectIndex(row);
    }

    void TableBox::onMouseWheel(const Vec2& pos, float dir)
    {
        if (maxScrollOffset() <= 0.0f)
        {
            return;
        }

        // 与 ExpandGroup 的方向保持一致：dir 为正时向上滚动
        setScrollOffset(_scrollOffset - dir * _rowHeight);
    }

}
