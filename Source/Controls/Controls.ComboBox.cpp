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
import ClaFi.Controls.Stack;
import ClaFi.Controls.StackView;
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
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    void ComboBoxItemControl::applyDropdownItemLayout()
    {
        applyButtonLayout(m_comboBox.dropdownItemLayout().buttonLayout,
            m_comboBox.m_dropdownItemIconSize, indicatorPlacement());
    }

    // ComboBoxItemList

    ComboBoxItemList::ComboBoxItemList(const CreateParams& params, ComboBox& comboBox)
        :
        StackView{ params,
            Orientation::VerticalWrap,
            PlaceholderText{ ComboBox::k_noItems },
            LaneSize{
                comboBox.m_dropdownLaneSize.itemsPerLane,
                comboBox.m_dropdownLaneSize.sizing
            },
            // **A scrolled body keeps the size it measured.** The box states its viewport as a
            // wrapping body's maximum width, and a list measured against a viewport the bar
            // has already taken its strip out of comes back a bar narrower than the window.
            WordWrap::No,
            ItemPreviewMode::CurrentOrHoveredItem
        },
        m_comboBox{ comboBox }
    {
        for (std::size_t i = 0; i != comboBox.items().size(); ++i)
        {
            Control& newItem = add<ComboBoxItemControl>(comboBox, i);
            if (comboBox.selectedItemIndex() == i)
            {
                setCurrentItem(newItem);
                setInitialPreviewTarget(newItem);
            }
        }
        m_itemLayoutConnection = comboBox.connectEvent(
            [this](ComboBox::DropdownItemLayoutChangeEvent&) {
                for (ComboBoxItemControl& item : controlsAs<ComboBoxItemControl>())
                {
                    item.applyDropdownItemLayout();
                }
                if (Control* item = currentItem())
                    item->scrollIntoViewOnAlign();
            });
        // Sized by its items, so a bar the list needs is room the window grows by.
        // See Controls#combobox
        params.form.setAutoFit(AutoFit::Yes);
    }

    void ComboBoxItemList::itemPreviewReady(StackViewBase::ItemPreviewEvent& event)
    {
        StackView::itemPreviewReady(event);
        m_comboBox.emitItemPreview(static_cast<ComboBoxItemControl&>(event.item).itemIndex());
    }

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

    ComboBox::ItemPreviewEvent::ItemPreviewEvent(ComboBox& comboBox, const std::size_t itemIndex)
        :
        TextItemEventBase{ comboBox, comboBox.items()[itemIndex] },
        m_itemIndex{ itemIndex }
    {
    }

    void ComboBox::setDropdownItemLayout(const DropdownItemLayout layout)
    {
        if (m_dropdownItemLayout.buttonLayout == layout.buttonLayout)
        {
            return;
        }
        m_dropdownItemLayout = layout;
        emitEvent<DropdownItemLayoutChangeEvent>();
    }

    float ComboBox::dropdownWidth() const
    {
        const float width = ComboBoxBaseClass::dropdownWidth();
        if (editorAccess() == EditorAccess::Editable && width <= 0.0f)
            return DropdownWidth{}.value;
        return width;
    }

    void ComboBox::childVisibilityChanged(Control& child)
    {
        ComboBoxBaseClass::childVisibilityChanged(child);
        if (&child == secondaryPart() && !child.visible() && editorAccess() == EditorAccess::Editable)
            child.show();
    }

    bool ComboBox::openDropdownOnPrimaryClick() const
    {
        return !editingIsPrimaryAction();
    }

    void ComboBox::showDropdown(Control&)
    {
        m_lastPreviewedItemIndex.reset();
        dropPopup<ComboBoxDropdown>(
            form(),
            HostProps{
                Elements::Dropdown,
                // The popup may have less room than the list needs.
                ScrollBars::Auto,
                MaxSize{ m_dropdownMaxSize },
                // The list owns the focus inside the scroll box.
                ClickTarget::Self,
                MouseFocus::Keep
            },
            BodyProps{ *this }
        );

        // Restore the preview of the selected item when the dropdown closes.
        const auto selectedIndex = selectedItemIndex();
        if (selectedIndex && m_lastPreviewedItemIndex && selectedIndex != m_lastPreviewedItemIndex)
        {
            emitItemPreview(*selectedIndex);
        }
    }

    bool ComboBox::clickOpensEditor() const
    {
        return editingIsPrimaryAction();
    }

    void ComboBox::getEditorText(Text& text) const
    {
        text << selectedValueText();
    }

    void ComboBox::acceptEditorText(AcceptEditEvent& event)
    {
        // A value left as it reads names nothing new. It is read now rather than as the editor
        // opened: the editor runs a loop of its own.
        std::wstring typed = textWithoutInlineObjects(event.text);
        std::wstring value = selectedValueText();
        trim(typed);
        trim(value);
        if (typed == value)
            return;

        ComboBoxAcceptTextEvent textEvent{ *this, event };
        emitEvent(textEvent);
        if (textEvent.propagationStopped() || event.refused())
            return;

        const auto matchIndex = findMatchingItemIndex(typed);
        if (matchIndex.has_value())
        {
            setSelectedItemIndex(matchIndex.value());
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

    void ComboBox::appendItemDisplayText(const TextItem& item, Text& text,
        const EventPhase phase) const
    {
        adjustItemText(item, text, phase);
        if (text.empty() && !item.placeholderText().empty())
            text << ColoredText{ InkGrade::Muted, item.placeholderText() };
    }

    void ComboBox::selectedItemIndexChanged()
    {
        emitEvent<SelectionChangeEvent>(*this);
        invalidate();
    }

    void ComboBox::emitItemPreview(const std::size_t itemIndex)
    {
        m_lastPreviewedItemIndex = itemIndex;
        emitEvent<ItemPreviewEvent>(*this, itemIndex);
    }

    void ComboBox::pickItem(const std::size_t itemIndex)
    {
        setSelectedItemIndex(itemIndex);
        emitEvent<ComboBoxPickEvent>(*this, itemIndex);
    }

    std::wstring ComboBox::selectedValueText() const
    {
        const TextItem* item = selectedItem();
        if (!item)
            return {};
        Text value{};
        adjustItemText(*item, value, EventPhase::Paint);
        return textWithoutInlineObjects(value);
    }

    std::optional<std::size_t> ComboBox::findMatchingItemIndex(
        const std::wstring_view typed) const
    {
        // Nothing typed names the item that stands for no value: the one whose text is empty.
        if (typed.empty())
        {
            for (std::size_t i = 0; i != items().size(); ++i)
            {
                if (textWithoutInlineObjects(items()[i].text()).empty())
                    return i;
            }
            return {};
        }

        // An item is named by its own text, or by its placeholder where it has none - never by
        // what its face adds. The whole name first, then the first name starting with what was
        // typed, case aside in both. The editor's suggestion list is filtered by the same two
        // functions, so it shows what this would take.
        std::optional<std::size_t> firstPrefixMatch{};
        for (std::size_t i = 0; i != items().size(); ++i)
        {
            const std::wstring name = itemInputText(items()[i]);
            if (!startsWithIgnoringCase(name, typed))
                continue;
            if (name.size() == typed.size())
                return i;
            if (!firstPrefixMatch.has_value())
                firstPrefixMatch = i;
        }
        return firstPrefixMatch;
    }

    // EditableDropdown

    EditableDropdown::EditableDropdown(const CreateParams& params, EditableDropdownOptions options)
        :
        Panel{ params, Elements::Section, Border{ Thickness::Thin }, Spacing{ 0.0f } },
        m_options{ std::move(options) },
        m_inputField{ createBody<ScrollBox>(ScrollBars::None).createBody<SingleLinePrompt>(
            Padding{ 6.0f, 4.0f }, m_options.readOnly, m_options.fieldTooltip
        ) },
        m_dropdownButton{ createRightBar<ToolButton>(
            FixedSize{ 22.0f }, VerticalAlign::Center,
            ButtonLayout::IconOnly, IconSize{ 10.0f },
            NavigationReach::No,
            ButtonBase::OnDrawIcon{ Icons::OpenChevron::drawDown },
            TooltipText{ L"Show available values" }
        ) }
    {
        if (m_options.multiValueFormat
            && (!m_options.multiValueFormat->parse || !m_options.multiValueFormat->format))
        {
            noReach("A dropdown list format needs both parse and format");
        }
        m_dropdownButton.onClick(this, &EditableDropdown::openDropdown);
    }

    void EditableDropdown::openDropdown()
    {
        const std::wstring& text = m_inputField.text().plainText();
        const bool allowsMultipleValues = m_options.multiValueFormat.has_value();
        DropdownValues values = allowsMultipleValues
            ? m_options.multiValueFormat->parse(text) : DropdownValues{ text };
        const auto isSelected = [this, &values](const std::wstring_view name) {
            return std::ranges::any_of(values, [this, name](const std::wstring& value) {
                return valuesEqual(name, value);
            });
        };

        Menu menu{ m_dropdownButton };
        menu.content().setMaxSize(MaxSize{ m_options.maxMenuSize });
        const auto addOption = [&](const TextItem& item) {
            ButtonBase& option = allowsMultipleValues
                ? static_cast<ButtonBase&>(menu.addControl<CheckBox>())
                : static_cast<ButtonBase&>(menu.addControl<RadioButton>());
            option.text() = item.text().empty()
                ? static_cast<const Text&>(item.placeholderText()) : item.text();
            option.tooltipText() = item.tooltipText();
            const std::wstring name = textWithoutInlineObjects(item.text());
            option.bindChoice([&menu, &isSelected, name]() {
                return menu.popupTarget() && isSelected(name);
            }, [this, &option, &values, &isSelected, allowsMultipleValues, name](
                ClickEventBase& event) {
                if (!allowsMultipleValues)
                {
                    if (!isSelected(name) && !m_inputField.tryReplaceValue(name))
                    {
                        return;
                    }
                    event.closeForm();
                    return;
                }
                DropdownValues proposedValues = values;
                if (!std::erase_if(proposedValues, [this, &name](const std::wstring& value) {
                    return valuesEqual(name, value);
                }))
                {
                    proposedValues.push_back(name);
                }
                if (m_inputField.tryReplaceValue(m_options.multiValueFormat->format(proposedValues)))
                {
                    values = std::move(proposedValues);
                    option.invalidateState();
                }
            }, {
                .propagation = StatePropagation::Stop,
                .enabled = [this, &menu]() {
                    return menu.popupTarget() && m_inputField.readOnly() == ReadOnly::No;
                }
            });
            if (!allowsMultipleValues && isSelected(name))
                menu.openOn(option);
        };
        for (const TextItem& item : m_options.items)
        {
            addOption(item);
        }
        // A value typed outside the offered set can still be unchecked.
        for (const std::wstring& value : values)
        {
            if (!value.empty() && std::ranges::none_of(m_options.items, [&](const TextItem& item) {
                return valuesEqual(textWithoutInlineObjects(item.text()), value);
            }))
            {
                addOption(TextItem{ Text{ value } });
            }
        }
        if (menu.empty())
        {
            menu.setPlaceholderText(Text{ L"Not set" });
        }
        menu.executeUnder(*this);
    }

    void EditableDropdown::nestedKeyDown(KeyDownEvent& event)
    {
        if (!event.handled && isDropdownKey(event))
        {
            event.handled = true;
            openDropdown();
            return;
        }
        Panel::nestedKeyDown(event);
    }

    bool EditableDropdown::valuesEqual(const std::wstring_view left,
        const std::wstring_view right) const
    {
        return m_options.valuesEqual ? m_options.valuesEqual(left, right) : left == right;
    }
}
