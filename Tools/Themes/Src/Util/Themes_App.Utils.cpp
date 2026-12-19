module Themes_App.Utils;

import ClaFi.Controls.Button;
import ClaFi.Controls.Stack;
import ClaFi.Controls.ToolBar;
import ClaFi.Core.Foundation;
import ClaFi.Controls.ToolBarBox;
import ClaFi.Core.AppTheme_Elements;
import ClaFi.StdActions;
import ClaFi.Core.Context.ControlContext;
import ClaFi.Core.TextEngine;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;
import ClaFi.StdLib;

namespace Themes_App
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    ToolButton& addGridDeleteButton(ToolBarBox& box)
    {
        return box.tools().add<ToolButton>(
            IconSize{ 18.0f },
            ButtonViewMode::IconOnly,
            StdActions::del,
            NavigationReach::No
        );
    }

    RulePopup::RulePopup(const CreateParams& params)
    :
        StackPanel{ params, Orientation::Vertical, FocusScope::Yes, NavigationReach::Yes,
            MouseFocus::Self, Elements::Menu, Padding{ k_spacing }, Spacing{ k_spacing },
            MinSize{ 220.0f, 0.0f } }
    {
    }

    void RulePopup::addCommands(const bool canClear, std::function<void()> clear)
    {
        StackPanel& bar = add<StackPanel>(Elements::Section, Orientation::Horizontal,
            Spacing{ 12.0f }, Padding{ 12.0f }, ItemSizing::Equal);
        if (canClear)
        {
            bar.add<Button>(
                OnClick{ [clear = std::move(clear)](ClickEvent& event) {
                    clear();
                    event.closeForm();
                } },
                Text{ L"Clear" }, HorizontalTextAnchor::Center);
        }
        bar.add<Button>(
            OnClick{ [](ClickEvent& event) {
                event.closeForm();
            } },
            Text{ L"Close" }, HorizontalTextAnchor::Center);
    }

    void writeBlobGlyph(Text& text, const std::wstring_view glyph)
    {
        const Text mark{ ColoredText{ InkWell::surfaceInk(), BoldText{ glyph } } };
        text << StyledText{ TextStyles::SubTitle, mark };
    }

    void drawBlobGlyph(ControlPaintContext& context, const FloatRect& bounds, const std::wstring_view glyph)
    {
        Text mark;
        writeBlobGlyph(mark, glyph);
        Control::textEngine().drawText(context, bounds, mark,
            { VerticalTextAnchor::Center, HorizontalTextAnchor::Center });
    }
}
