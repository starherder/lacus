#pragma once

#include <vector>

#include "ui_utils.h"
#include "widget.h"
#include "group_widgets.h"

namespace ui {


///////////////////////////////////////////////////////////////////////

class Image : public Widget
{
public:
    Image() = delete;
    Image(const std::string& name, Widget* parent = nullptr);
    ~Image() = default;

protected:
    bool onLoad(XmlNode* node) override;
};

///////////////////////////////////////////////////////////////////////

class Label : public Widget
{
public:
    static const int DefaultFontSize;
    static const std::string DefaultFontName;

public:
    Label() = delete;
    Label(const std::string& name, Widget* parent = nullptr);
    ~Label() = default;

    auto& textPadding() const { return _textPadding; }
    void setTextPadding(const Vec2& pad) { _textPadding = pad; }

    const auto& text() { return _text; }
    void setText(const std::string& text) { _text = text; }

    const auto& textColor() { return status().text_color; }
    void setTextColor(const Color& color) { status().text_color = color; }

    int fontSize() { return _fontSize; }
    const auto& fontName() { return _fontName; }

    Align textAlign() { return _textAlign; }
    void setTextAlign(Align align) { _textAlign = align; }

    void setFont(const std::string& name, int size);
    Font* font() { return _font; }

    void draw() override;

protected:
    void adjust();

    bool onLoad(XmlNode* node) override;

protected:
    std::string _text;

    Vec2 _textPadding = {0, 0};
    Align _textAlign = Align::Center;

    std::string _fontName;
    int _fontSize = DefaultFontSize;
    Font* _font = nullptr;
    unsigned int _fontMetricsVersion = 0;
};

///////////////////////////////////////////////////////////////////////

// multi-line label

class TextBox : public Widget
{
public:
    TextBox() = delete;
    TextBox(const std::string& name, Widget* parent = nullptr);
    ~TextBox();

    void draw() override;

    void setFont(const std::string& name, int size);
    Font* font() { return _font; }

    const auto& text() { return _text; }
    void setText(const std::string& text) { _text = text; }

    const auto& textColor() { return _text_color; }
    void setTextColor(const Color& color) { _text_color = color; }

protected:
    void adjust();

    bool onLoad(XmlNode* node) override;

protected:
    std::string _text;
    Color _text_color = Color::Black;

    std::string _fontName;
    int _fontSize = Label::DefaultFontSize;

    Font* _font = nullptr;
    unsigned int _fontMetricsVersion = 0;
};


///////////////////////////////////////////////////////////////////////

class Button : public Label
{
public:
    signal<Button*> on_click;

public:
	Button(const std::string& name, Widget* parent = nullptr);
    ~Button();

protected:    
    void onMouseEnter(const Vec2& pos) override;
    void onMouseLeave(const Vec2& pos) override;

    void onMouseLeftClick(const Vec2& pos) override;

    void onMouseLeftDown(const Vec2& pos) override;
    void onMouseLeftUp(const Vec2& pos) override;

    bool disabled() { return state() == WidgetState::Disabled; }

    WidgetState state() { return _state; }

    WidgetStatus& status() override;

    void setState(WidgetState state);

    bool onLoad(XmlNode* node) override;

protected:
    WidgetState _state = WidgetState::Normal;

    std::map<WidgetState, WidgetStatus> _status;
};


///////////////////////////////////////////////////////////////////////

class CheckBox : public Button
{
public:
    signal<CheckBox*> on_check_changed;

public:
    CheckBox() = delete;
    ~CheckBox() = default;
    CheckBox(const std::string& name, Widget* parent = nullptr);

    bool checked() const { return _checked; }
    virtual void setChecked(bool checked);

protected:
    void onMouseEnter(const Vec2& pos) override;
    void onMouseLeave(const Vec2& pos) override;

    void onMouseLeftClick(const Vec2& pos) override;

    void onMouseLeftDown(const Vec2& pos) override;
    void onMouseLeftUp(const Vec2& pos) override;

    bool onLoad(XmlNode* node) override;

    void adjust();

protected:
    bool _checked = false;
};

class RadioBox : public CheckBox
{
public:
    signal<RadioBox*> on_selected;

public:
    RadioBox() = delete;
    ~RadioBox() = default;
    RadioBox(const std::string& name, Widget* parent = nullptr);

    void setChecked(bool checked) override;

protected:
    using CheckBox::on_check_changed;

    bool onLoad(XmlNode* node) override;

    void onMouseLeftClick(const Vec2& pos) override;
};

///////////////////////////////////////////////////////////////////////

class RadioGroupImpl : public utility::sigslot::SlotHandler
{
public:
    signal<int> on_item_select;

public:
    RadioGroupImpl() = delete;
    RadioGroupImpl(RadioGroupImpl&&) = delete;
    RadioGroupImpl(const RadioGroupImpl&) = delete;
    RadioGroupImpl(Group* group);
    ~RadioGroupImpl();

    int addItem(const std::string& text);
    void removeItem(int index);
    void clearItems();

    size_t itemCount();

    int getSelectIndex();
    void setSelectItem(int index);

    const auto& items() { return _items; }

private:
    void onItemSelect(RadioBox* cb);

private:
    Group* _group = nullptr;

    std::list<RadioBox*> _items;
};

class RadioHLayGroup : public HorizontalLayout
{
public:
    signal<int> on_item_select;

public:
    RadioHLayGroup() = delete;
    ~RadioHLayGroup() {}
    RadioHLayGroup(const std::string& name, Widget* parent = nullptr);

    int addItem(const std::string& text);
    void removeItem(int index);

    size_t itemCount() { return children().size(); }

    int getSelectIndex();
    void setSelectItem(int index);

protected:
    bool onLoad(XmlNode* node) override;

private:
    std::unique_ptr<RadioGroupImpl> _radioGroup = nullptr;
};

class RadioVLayGroup : public VerticalLayout
{
public:
    signal<int> on_item_select;

public:
    RadioVLayGroup() = delete;
    ~RadioVLayGroup() {}
    RadioVLayGroup(const std::string& name, Widget* parent = nullptr);

    int addItem(const std::string& text);
    void removeItem(int index);

    size_t itemCount() { return children().size(); }

    int getSelectIndex();
    void setSelectItem(int index);

protected:
    bool onLoad(XmlNode* node) override;

private:
    std::unique_ptr<RadioGroupImpl> _radioGroup = nullptr;
};

///////////////////////////////////////////////////////////////////////

class ProgressBar : public Group
{
public: 
    signal<ProgressBar*> on_process_changed;    

public:
    ProgressBar() = delete;
    ProgressBar(const std::string& name, Widget* parent = nullptr);
    ~ProgressBar() = default;

    Coordinate direction() const { return _direction; } 
    void setDirection(Coordinate dir);

    float progress() const { return _progress; }
    void setProgress(float progress);

    Widget* getForeground() { return _foreground; }
    Widget* getBackground() { return this; }

protected:
    bool onLoad(XmlNode* node);

    Vec2 getContentPos() const override { return { 0.0f, 0.0f }; }

    void onSizeChanged(const Vec2& oldSz, const Vec2& newSz);

private:
    Vec2 DefaultSize = {100, 20};
    Coordinate _direction = Coordinate::Horizontal;

    float _progress = 0.0f;
    Widget* _foreground = nullptr;
};

///////////////////////////////////////////////////////////////////////

class SliderBlock : public Button
{
public:
    SliderBlock() = delete;
    ~SliderBlock() = default;
    SliderBlock(const std::string& name, Widget* parent = nullptr);

protected:
    bool onLoad(XmlNode* node);

public:
    void onMouseLeftDown(const Vec2& pos) override;
    void onMouseLeftDrag(const Vec2& pos, const Vec2& offset) override;
};

class SliderBar : public Group
{
public:
    signal<SliderBar*> on_value_changed;
    friend class SliderBlock;

public:
    SliderBar() = delete;
    SliderBar(const std::string& name, Widget* parent = nullptr);
    ~SliderBar() = default;

    void setSize(const Vec2& sz) override;
    void rawSetSize(const Vec2& sz) override;

    float value() const { return _value; }
    void setValue(float value);
    void rawSetValue(float value);

    float maxValue() const { return _maxValue; }
    void setMaxValue(float maxValue);
    void rawSetMaxValue(float maxValue);

    Coordinate direction() const { return _direction; } 
    void setDirection(Coordinate dir);

    Widget* getSlider() { return _slider; }
    Widget* getBkground() { return this; }

private:
    void onSliderBlockDrag(const Vec2& pos, const Vec2& offset);

    void onMouseLeftDown(const Vec2& pos) override;

    Vec2 getContentPos() const override { return { 0.0f, 0.0f }; }

    void adjustSliderSize();

    bool onLoad(XmlNode* node);

private:
    Vec2 DefaultSize = {100, 30};

    float _value = 0.0f;
    float _maxValue = 100.0f;

    Coordinate _direction = Coordinate::Horizontal;

    SliderBlock* _slider = nullptr;

    float _beginValue = 0.0f;
    Vec2 _beginPos;
};

///////////////////////////////////////////////////////////////////////

class ListBox : public ExpandGroup
{
public:
    signal<int> on_item_select;

public:
    ListBox() = delete;
    ListBox(const std::string& name, Widget* parent = nullptr);
    ~ListBox();

    int addItem(const std::string& text);
    void removeItem(int index);
    void clear();

    size_t itemCount();

    int getSelectIndex();
    void setSelectItem(int index);

    void setItemHeight(float height);

protected:
    bool onLoad(XmlNode* node);

private:
    float _itemHeight = 25;

    std::unique_ptr<RadioGroupImpl> _radioGroup = nullptr;
};


class TableBox : public Group
{
public:
    signal<int> on_row_select;

    struct Column
    {
        std::string title;
        float width = 0.0f;
        Align align = Align::Left;
    };

public:
    TableBox() = delete;
    TableBox(const std::string& name, Widget* parent = nullptr);
    ~TableBox();

    int addColumn(const std::string& title, float width = 0.0f, Align align = Align::Left);
    void clearColumns();

    size_t columnCount() const { return _columns.size(); }
    const Column& column(int index) const;

    int addRow(const std::vector<std::string>& cells);
    void clearRows();
    size_t rowCount() const { return _rows.size(); }

    bool setCellText(int row, int column, const std::string& text);

    int selectIndex() const { return _selectIndex; }
    void setSelectIndex(int index);

    void setRowHeight(float height);
    void setHeaderHeight(float height);

    void setFont(const std::string& name, int size);
    Font* font() { return _font; }

    void setHeaderBgColor(const Color& color) { _headerBgColor = color; }
    void setHeaderTextColor(const Color& color) { _headerTextColor = color; }
    void setTextColor(const Color& color) { _textColor = color; }
    void setSelectColor(const Color& color) { _selectColor = color; }
    void setLineColor(const Color& color) { _lineColor = color; }

    void setScrollOffset(float offset);
    float scrollOffset() const { return _scrollOffset; }

    void draw() override;

    void onMouseLeftClick(const Vec2& pos) override;
    void onMouseWheel(const Vec2& pos, float dir) override;

protected:
    bool onLoad(XmlNode* node) override;
    bool acceptChildElement(XmlNode* node) const override;
    void parseHeader(XmlNode* node);

    void onSizeChanged(const Vec2& oldPos, const Vec2& newPos) override;
    void adjust();

    float columnWidth(int index) const;
    float columnOffset(int index) const;
    float contentHeight() const;
    float maxScrollOffset() const;

    int rowAt(const Vec2& localPos) const;

    void drawHeader();
    void drawRows();
    void drawGridLines();
    void drawCellText(const std::string& text, const Rect& cell, Align align, const Color& color);

protected:
    std::vector<Column> _columns;
    std::vector<std::vector<std::string>> _rows;

    float _headerHeight = 32.0f;
    float _rowHeight = 28.0f;
    float _scrollOffset = 0.0f;

    int _selectIndex = -1;

    Color _headerBgColor = Color::Dark;
    Color _headerTextColor = Color::White;
    Color _textColor = Color::Black;
    Color _selectColor = Color::LightBlue;
    Color _lineColor = Color::Gray;

    std::string _fontName;
    int _fontSize = Label::DefaultFontSize;

    Font* _font = nullptr;
    unsigned int _fontMetricsVersion = 0;
};

}
