module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.DialogTitle;

import ClaFi.Controls.Panel;
import ClaFi.Controls.Stack;
import ClaFi.Controls.Button;

import ClaFi.Icons.XMark;

import ClaFi.Core.AppTheme_Elements;
import ClaFi.Core.AppTheme_Metrics;
import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.Foundation;

import ClaFi.Core.Context.FormContext;
import ClaFi.StdLib;

namespace ClaFi::Controls
{
    export constexpr Padding k_dialogBarPadding{ 12.0f, 8.0f };

    // An equal-width row of dialog buttons.
    export class DialogAnswers : public StackPanel
    {
    public:
        explicit DialogAnswers(const CreateParams&, Padding = Padding{ 0.0f });
    };

    // A dialog's bottom toolbar with a row of answers.
    export class DialogAnswerBar : public Panel
    {
    public:
        explicit DialogAnswerBar(const CreateParams&);
        [[nodiscard]] DialogAnswers& buttons() { return m_buttons; }
    private:
        DialogAnswers& m_buttons;
    };

    class SysMenuButton : public ToolButton
    {
    public:
        template <typename... Args>
        explicit SysMenuButton(const CreateParams&, Args&&...);
    };

    // The title bar's button that minimizes the window.
    export class MinimizeButton : public SysMenuButton
    {
    public:
        using SysMenuButton::SysMenuButton;
    protected:
        void drawIcon(DrawIconEvent&) override;
        void click(ClickEvent&) override;
    };

    // The title bar's button that maximizes the window, and restores it.
    export class MaximizeButton : public SysMenuButton
    {
    public:
        using SysMenuButton::SysMenuButton;
    protected:
        void hitTest(HitTestEvent& event) const override { event.zone = HitTest::MaxButton; }
        void drawIcon(DrawIconEvent&) override;
        void click(ClickEvent&) override;
    };

    // The title bar's button that closes the window.
    export class CloseButton : public SysMenuButton
    {
    public:
        using SysMenuButton::SysMenuButton;
    protected:
        void drawIcon(DrawIconEvent&) override;
        void click(ClickEvent&) override;
    };

    // Which buttons a title bar carries beside the window's name.
    export enum class TitleButtons
    {
        All,     // minimize, maximize and close
        Close    // close alone, for a window its content sizes
    };

    // The bar across the top of a window: its name, and the buttons that size it.
    export class DialogTitle : public Panel
    {
    public:
        template<typename... Args>
        explicit DialogTitle(const CreateParams&, Args&&...);
    protected:
        void adjustPaint(AdjustPaintEvent&) override;
        void hitTest(HitTestEvent& event) const override { event.zone = HitTest::Title; };
    private:
        StackPanel& m_sysButtons{ createRightBar<StackPanel>(
            FocusScope::Yes,
            NavigationReach::Yes,
            MouseFocus::Self,
            Orientation::Horizontal,
            Padding{ 4.0f, 4.0f }
        ) };
        MinimizeButton& m_minimizeButton{ m_sysButtons.add<MinimizeButton>(L"Minimize")};
        MaximizeButton& m_maximizeButton{ m_sysButtons.add<MaximizeButton>() };
        CloseButton& m_closeButton{ m_sysButtons.add<CloseButton>(L"Close") };
    };


    //----------------------------------------------------------------------------


    constexpr IconSize k_iconSize{ 12.0f };

    // SysMenuButton

    // The strip these sit in is a focus scope, so it keeps whichever button the user last
    // reached as its current item and reports that one as selected. A title-bar button wearing a
    // selected fill reads as a window state stuck on, so the fill is declined here; the focus
    // ring still says where the keyboard is.
    template<typename ...Args>
    SysMenuButton::SysMenuButton(const CreateParams& params, Args && ... args)
        :
        ToolButton{
            params,
            ButtonViewMode::IconOnly,
            k_iconSize,
            ShowSelectionOnSurface::No,
            std::forward<Args>(args)...
        }
    {
    }

    // MinimizeButton

    export void drawMinimizeMark(DrawIconEvent& event)
    {
        float centerY = event.iconRect().centerY();
        event.canvas().drawLine(
            { event.iconRect().left, centerY },
            { event.iconRect().right, centerY },
            event.textRgb(InkGrade::Strongest),
            event.scaleF(1.0f)
            );
    }

    void MinimizeButton::drawIcon(DrawIconEvent& event)
    {
        drawMinimizeMark(event);
    }

    void MinimizeButton::click(ClickEvent& event)
    {
        event.form.minimize();
    }

    // MaximizeButton

    export void drawMaximizeMark(DrawIconEvent& event, const bool maximized)
    {
        FloatRect rect = event.iconRect();
        float strokeWidth = event.scale(1.0f);
        float radius = event.scale(2.0f);
        Color strokeColor = event.textRgb(InkGrade::Strongest);
        if (maximized)
        {
            float shift = event.scale(1.0f);
            radius -= shift / 2.0f;
            rect.inflate(-shift);
            rect.offset(shift, -shift);
            event.canvas().drawRoundedRectangle(rect, radius, radius, strokeColor, strokeWidth);

            shift *= 2;
            rect.offset(-shift, shift);
            // Masks the back square where the front one crosses it, so the two read as overlapping
            // sheets. That wants the color behind this icon, which is what textColor().surface
            // is - the effective backdrop, already accumulated down the parent chain. The
            // control's border color is not a substitute: it sits close enough to the surface
            // on the current themes to pass, and would drift apart on a theme where it does not.
            Color bgColor = event.surfaceRgb();
            event.canvas().fillRoundedRectangle(rect, radius, radius, bgColor);
        }
        event.canvas().drawRoundedRectangle(rect, radius, radius, strokeColor, strokeWidth);
    }

    void MaximizeButton::drawIcon(DrawIconEvent& event)
    {
        drawMaximizeMark(event, form().isMaximized());
    }

    void MaximizeButton::click(ClickEvent& event)
    {
        if (event.form.isMaximized())
            event.form.restore();
        else
            event.form.maximize();
    }

    // CloseButton

    void CloseButton::drawIcon(DrawIconEvent& event)
    {
        Icons::XMark::draw(event);
    }

    // Asked, not done: the form answers with readyToClose. The press does nothing else either.
    void CloseButton::click(ClickEvent& event)
    {
        event.form.requestClose();
        event.stopPropagation();
    }

    // DialogTitle

    template<typename ...Args>
    DialogTitle::DialogTitle(const CreateParams& params, Args&&... args)
        :
        Panel{
            params,
            Elements::DialogTitle,
            VerticalTextAnchor::Center,
            HorizontalTextAnchor::Center,
            WordWrap::No,
            std::forward<Args>(args)...
        }
    {
        // Whether to show minimize and maximize alongside the close button.
        if (READ_PROPERTY(TitleButtons, TitleButtons::All) == TitleButtons::All)
        {
            return;
        }
        m_minimizeButton.setVisible(false);
        m_maximizeButton.setVisible(false);
    }

    void DialogTitle::adjustPaint(AdjustPaintEvent& event)
    {
        Panel::adjustPaint(event);
        event.setWindowSelectedAmount(1.0f);
    }

    DialogAnswers::DialogAnswers(const CreateParams& params, const Padding padding)
        :
        StackPanel{ params, Orientation::Horizontal, ItemSizing::Equal, Spacing{ 8.0f }, padding }
    {
    }

    DialogAnswerBar::DialogAnswerBar(const CreateParams& params)
        :
        Panel{ params, Elements::ToolBar, Radius{ 0.0f }, k_dialogBarPadding },
        m_buttons{ createBody<DialogAnswers>() }
    {
    }
}
