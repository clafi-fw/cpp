module ClaFi.Controls.ComboBox;

import ClaFi.Controls.Menu;
import ClaFi.Controls.CheckBox;
import ClaFi.Controls.RadioButton;
import ClaFi.Controls.Button;
import ClaFi.Controls.Base.ButtonBase;
import ClaFi.Controls.Base.DropdownControlBase;
import ClaFi.Controls.Base.PanelBase;
import ClaFi.Controls.Panel;
import ClaFi.Controls.ScrollBox;
import ClaFi.Controls.TextBox;
import ClaFi.Controls.TextItems;
import ClaFi.Controls.InPlaceEdit;

import ClaFi.Icons.OpenChevron;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    ComboBoxPickEvent::ComboBoxPickEvent(const ComboBox& comboBox, const std::size_t itemIndex)
        :
        ComboBoxEventBase{ comboBox },
        m_itemIndex{ itemIndex }
    {
    }

    // ComboBoxAcceptTextEvent

    ComboBoxAcceptTextEvent::ComboBoxAcceptTextEvent(const ComboBox& comboBox, AcceptEditEvent& accept)
        :
        ComboBoxEventBase{ comboBox },
        accept{ accept }
    {
    }

    // ComboBox

    void ComboBox::setItemsViewMode(const ItemsViewMode value)
    {
        if (m_itemsViewMode.value == value.value)
        {
            return;
        }
        m_itemsViewMode = value;
        emitEvent<ItemsViewModeChangeEvent>();
    }

    bool ComboBox::dropOnPrimaryPress() const
    {
        // Where a value is typed on the face, the strip keeps the list. Without a strip the face
        // keeps it, and the editor is the keyboard's.
        return m_editorMode != EditorMode::Editable || !shownSecondaryPart();
    }

    bool ComboBox::clickOpensEditor() const
    {
        // The first press already: the face holds nothing to pick before it is typed over.
        return !dropOnPrimaryPress();
    }

    void ComboBox::getEditorText(Text& text) const
    {
        text << valueText();
    }

    void ComboBox::acceptEditorText(AcceptEditEvent& event)
    {
        // A value left as it reads names nothing new. It is read now rather than as the editor
        // opened: the editor runs a loop of its own.
        std::wstring typed = typedForm(event.text);
        std::wstring value = valueText();
        trim(typed);
        trim(value);
        if (typed == value)
            return;

        ComboBoxAcceptTextEvent textEvent{ *this, event };
        emitEvent(textEvent);
        if (textEvent.propagationStopped() || event.refused())
            return;

        const ItemIndexValue named = lookUpItem(typed);
        if (named.has_value())
        {
            setItemIndex(named.value());
            return;
        }
        // An emptied value with no item standing for it names nothing, and there is nothing to
        // refuse either.
        if (!typed.empty())
            event.refuse(L"No item starts with that.");
    }

    FloatPoint ComboBox::editorMaxTextSize(const FloatRect&) const
    {
        // The face is one line, so the editor grows to the right with no ceiling of its own.
        return {};
    }

    const TextItems* ComboBox::editorSuggestions() const
    {
        return &items();
    }

    void ComboBox::nestedKeyDown(KeyDownEvent& event)
    {
        // Return edits an editable combo box wherever its list is - on its strip, or behind F4 and
        // Alt+Down when the face drops it.
        if (event.key == Keys::Return && m_editorMode == EditorMode::Editable && openEditor())
        {
            event.handled = true;
            return;
        }
        ComboBoxBaseClass::nestedKeyDown(event);
    }

    void ComboBox::charPress(CharPressEvent& event)
    {
        // A space presses the face, and a character nobody can see starts no value.
        const wchar_t character = event.character();
        const bool startsValue = m_editorMode == EditorMode::Editable
            && character != L' '
            && std::iswprint(character);
        if (startsValue && openEditor({ &character, 1 }))
            return;
        ComboBoxBaseClass::charPress(event);
    }

    void ComboBox::itemFaceText(const TextItem& item, Text& text, const EventPhase phase) const
    {
        adjustItemText(item, text, phase);
        if (text.empty() && !item.placeHolderText().empty())
            text << ColoredText{ InkGrade::Muted, item.placeHolderText() };
    }

    void ComboBox::pickItem(const std::size_t itemIndex)
    {
        setItemIndex(itemIndex);
        emitEvent<ComboBoxPickEvent>(*this, itemIndex);
    }

    std::wstring ComboBox::valueText() const
    {
        if (!itemIndex().has_value())
            return {};
        Text value{};
        adjustItemText(items()[itemIndex().value()], value, EventPhase::Paint);
        return typedForm(value);
    }

    ItemIndexValue ComboBox::lookUpItem(const std::wstring_view typed) const
    {
        // Nothing typed names the item that stands for no value: the one whose text is empty.
        if (typed.empty())
        {
            for (std::size_t i = 0; i != items().size(); ++i)
            {
                if (typedForm(items()[i].text()).empty())
                    return i;
            }
            return {};
        }

        // An item is named by its own text, or by its placeholder where it has none - never by
        // what its face adds. The whole name first, then the first name starting with what was
        // typed, case aside in both. The editor's suggestion list is filtered by the same two
        // functions, so it shows what this would take.
        ItemIndexValue startsWithTyped{};
        for (std::size_t i = 0; i != items().size(); ++i)
        {
            const std::wstring name = typedName(items()[i]);
            if (!startsWithFolded(name, typed))
                continue;
            if (name.size() == typed.size())
                return i;
            if (!startsWithTyped.has_value())
                startsWithTyped = i;
        }
        return startsWithTyped;
    }

    // EditableDropdown

    EditableDropdown::EditableDropdown(const CreateParams& params, EditableDropdownOptions options)
        :
        Panel{ params, Elements::Section, Border{ Thickness::Thin }, Spacing{ 0.0f } },
        m_options{ std::move(options) },
        m_box{ createBody<ScrollBox>(ScrollBars::None).createBody<SingleLinePrompt>(
            Padding{ 6.0f, 4.0f }, m_options.readOnly, m_options.help
        ) },
        m_button{ createRightBar<ToolButton>(
            FixedSize{ 22.0f }, VerticalAlign::Center,
            ButtonViewMode::IconOnly, IconSize{ 10.0f },
            NavigationReach::No, MouseFocus::Keep,
            ButtonBase::OnDrawIcon{ Icons::OpenChevron::drawDown },
            TooltipText{ L"Show available values" }
        ) }
    {
        if (m_options.list && (!m_options.list->parse || !m_options.list->format))
        {
            noReach("A dropdown list format needs both parse and format");
        }
        m_button.onClick([this](ClickEvent&) {
            dropDown();
        });
    }

    void EditableDropdown::dropDown()
    {
        const std::wstring& text = m_box.text().plainText();
        const bool multiple = m_options.list.has_value();
        DropdownValues values = multiple ? m_options.list->parse(text) : DropdownValues{ text };
        const auto contains = [this, &values](const std::wstring_view name) {
            return std::ranges::any_of(values, [this, name](const std::wstring& value) {
                return equal(name, value);
            });
        };

        Menu menu{ m_button };
        menu.content().setMaxSize(MaxSize{ m_options.maxSize });
        const auto addOption = [&](const TextItem& item) {
            ButtonBase& option = multiple
                ? static_cast<ButtonBase&>(menu.addControl<CheckBox>())
                : static_cast<ButtonBase&>(menu.addControl<RadioButton>());
            option.text() = item.text().empty() ? static_cast<const Text&>(item.placeHolderText()) : item.text();
            option.tooltipText() = item.tooltipText();
            const std::wstring name = typedForm(item.text());
            option.onGetState([this, &menu, &contains, name](GetStateEvent& event) {
                event.state.selected = menu.popupTarget() && contains(name);
                event.state.enabled = menu.popupTarget() && m_box.readOnly() == ReadOnly::No;
                event.stopPropagation();
            });
            option.onClick([this, &menu, &option, &values, &contains, multiple, name](ClickEvent& event) {
                if (!menu.popupTarget() || m_box.readOnly() == ReadOnly::Yes)
                {
                    return;
                }
                if (!multiple)
                {
                    if (!contains(name))
                    {
                        replaceValue(name);
                    }
                    event.closeForm();
                    return;
                }
                if (!std::erase_if(values, [this, &name](const std::wstring& value) {
                    return equal(name, value);
                }))
                {
                    values.push_back(name);
                }
                option.invalidateState();
                replaceValue(m_options.list->format(values));
            });
            if (!multiple && contains(name))
            {
                option.makeCurrentItem();
                option.scrollIntoViewOnAlign();
            }
        };
        for (const TextItem& item : m_options.items)
        {
            addOption(item);
        }
        // A value typed outside the offered set can still be unchecked.
        for (const std::wstring& value : values)
        {
            if (!value.empty() && std::ranges::none_of(m_options.items, [&](const TextItem& item) {
                return equal(typedForm(item.text()), value);
            }))
            {
                addOption(TextItem{ Text{ value } });
            }
        }
        if (menu.empty())
        {
            menu.setPlaceHolderText(Text{ L"Not set" });
        }
        menu.executeUnder(*this);
    }

    void EditableDropdown::nestedKeyDown(KeyDownEvent& event)
    {
        if (!event.handled && isDropdownKey(event))
        {
            event.handled = true;
            dropDown();
            return;
        }
        Panel::nestedKeyDown(event);
    }

    bool EditableDropdown::equal(const std::wstring_view left, const std::wstring_view right) const
    {
        return m_options.equal ? m_options.equal(left, right) : left == right;
    }

    void EditableDropdown::replaceValue(const std::wstring_view value)
    {
        if (!SingleLinePrompt::accepts(value))
        {
            m_box.setRefusal(L"Enter the value on one line.");
            m_box.showRefusal();
            return;
        }
        m_box.selectAll();
        m_box.replaceSelectedText(value);
    }
}
