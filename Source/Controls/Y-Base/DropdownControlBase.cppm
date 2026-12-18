module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFi.Controls.Base.DropdownControlBase;

export import ClaFi.Controls.Base.SplitButtonBase;
import ClaFi.Controls.Button;

import ClaFi.Icons.Chevron;

import ClaFi.Core.Context.DrawIconEvent;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.Props;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.TextEngine.Text;

import ClaFi.StdLib;
import ClaFi.Core.Context.FormContext;

namespace ClaFi::Controls
{
    export [[nodiscard]] bool isDropdownKey(const KeyDownEvent&);

    export class DropdownControlBase;

    // DropdownPart

    /// The dropdown strip. It is a button in its own right for its colors, its states and its
    /// press.
    ///
    /// @note **What it carries depends on whether the owner sent its text down.** A strip on its
    /// own is icon-only and the mark **is** that icon, centered in the strip by the view mode. A
    /// ribbon strip - the owner's text moved onto it, see textOnDropdown - is a text label instead,
    /// and there the mark is the last glyph of the run so that the label and the mark center
    /// together as one line.
    ///
    /// @note **Whose availability the strip reads is the owner's call.** Where the owner says the
    /// strip acts alone - see dropdownActsAlone - the strip stands for a second command beside
    /// the button's, a Save that has nothing to write over still has a Save as behind its strip,
    /// so the button being unavailable does not make the strip so. What the strip inherits even
    /// then is a genuinely disabled **ancestor**: a page turned off turns off everything standing
    /// on it. Otherwise, which is the default, the two halves are one command and the strip is
    /// exactly as available as the control.
    ///
    /// The class stays complete here rather than moving to the implementation unit: the owner's
    /// constructor is a template and instantiates createSecondaryPart<DropdownPart> at every call
    /// site, so the definition has to be reachable from this interface.
    class DropdownPart : public ToolButton
    {
        friend DropdownControlBase;
    public:
        DropdownPart(const CreateParams&, DropdownControlBase&, SecondaryPartPlacement);
        std::wstring_view diagnosticText() const override { return L"DropdownPart"; }
        [[nodiscard]] bool enabled(bool deep = false) const override;
        [[nodiscard]] Control& popupOwner() override;
    protected:
        void getControlState(GetStateEvent&) const override;
        void adjustText(AdjustTextEvent&) const override;
        void drawIcon(DrawIconEvent&) override;
        void adjustPaint(AdjustPaintEvent&) override;
    private:
        [[nodiscard]] bool enabledAlone() const;
    private:
        DropdownControlBase& m_owner;
    };

    // DropdownControlBase

    // A control that drops a popup, and the strip that says so. See Controls-Base
    export class DropdownControlBase : public SplitButtonBase
    {
        friend DropdownPart;
    public:
        template <typename... Args>
        explicit DropdownControlBase(const CreateParams&, Args&&...);
    public:
        /// Whether the control's own text has moved onto the strip, which is what a ribbon layout
        /// does. Read by the strip as it is built, to settle what it shows.
        [[nodiscard]] bool textOnDropdown() const { return m_config.textOnDropdown; }
        [[nodiscard]] float dropdownWidth() const { return m_config.dropdownWidth; }
        void setDropdownWidth(const float value);
        /// Whether the control's popup is up, whichever route opened it.
        [[nodiscard]] bool droppedDown() const { return m_droppedDown; }
        /// How far the dropdown mark has turned: 0 with the popup closed, 1 with it open, animated
        /// between the two. A control painting a mark of its own follows the popup with this rather
        /// than with a selected state, which a container above it is free to write.
        [[nodiscard]] float droppedDownFactor() const { return m_droppedDownFactor; }
        /// Whether the control has a list to drop. A strip that is not shown says there is
        /// nothing under this control.
        [[nodiscard]] bool canDropDown() const;
        /// Opens the dropdown as if the control had been pressed. A control with nothing to drop
        /// answers nothing.
        void dropDown();
    protected:
        // Runs the popup. The initiator is the part of the control the press landed on.
        virtual void showDropdown(Control& initiator) = 0;
        // Whether pressing the control outside the strip opens the dropdown too. A combo box says
        // yes: every part of it opens the same list. A split button says no: its main half is a
        // separate action.
        [[nodiscard]] virtual bool dropOnPrimaryPress() const { return false; }
        // **Whether the strip is a command of its own**, and so stands or falls apart from the
        // control's own face. A combo box says no - every part of it opens the same list, so a
        // combo box that cannot be used cannot be dropped either. A split button says yes where
        // an action stands behind the strip: its face carries one command and its strip another,
        // and a Save with nothing to write over still has a Save as behind it.
        //
        // A strip that acts alone is available whenever it is **shown**. A control that wants it
        // unavailable hides it, which the base already reads as the strip not being there at all -
        // see shownSecondaryPart. There is no third answer to give: the state the control reports
        // is the one an attached action wrote into it, and the strip's command is not that one.
        [[nodiscard]] virtual bool dropdownActsAlone() const { return false; }
        // The control's own text, without the mark. Overridden by a control whose text is not
        // simply the text property - a combo box's is its selected item.
        virtual void adjustMainText(AdjustTextEvent&) const;
        [[nodiscard]] virtual Ink dropdownMarkInk() const { return InkWell::textInk(InkGrade::Muted); }
        // Which way the mark points at each end of its turn. A control that means something by the
        // direction of its mark says so here - a breadcrumb crumb points along the path and turns
        // to point into the list it drops - and one that only means open or shut takes the
        // default, which reads as a list falling and being put back.
        [[nodiscard]] virtual DropdownMarkTurn dropdownMarkTurn() const { return {}; }
        // Draws the mark in whatever slot it was given - the strip's icon, or the box that ends a
        // ribbon strip's text. The two differ in where the slot comes from and in nothing else, so
        // the color and the turn are settled here for both.
        void drawDropdownMark(DrawIconEvent&) const;

        // Drops a popup under this control and runs it.
        template <ClassOfFormControl ControlClass, typename... Args>
        int dropPopup(FormBase&, Args&&...);

        [[nodiscard]] SecondaryPartPlacement secondaryPartPlacement() const override;
        // The strip is the control's own edge on the side it sits on, so it takes the content
        // padding there with it.
        [[nodiscard]] bool secondaryReachesEdge() const override { return true; }
        void placeSecondaryPart(ScaledSize childArea) override;
        void secondaryClicked(NestedClickEvent&) override;

        void adjustChildInset(AdjustChildInsetEvent&) const override;
        [[nodiscard]] bool showsCaption() const override;
        void adjustText(AdjustTextEvent&) const override;
        void calculateChildren(FormBase&) override;
        void adjustChildMetrics(AdjustMetricsEvent&) const override;
        void adjustChildPaint(AdjustPaintEvent&) override;
        void click(ClickEvent&) override;
        void nestedClick(NestedClickEvent&) override;
        void nestedKeyDown(KeyDownEvent&) override;
    private:
        struct Config
        {
            SecondaryPartPlacement placement{ SecondaryPartPlacement::Right };
            ButtonViewMode viewMode{ ButtonViewMode::TextLabel };
            float dropdownWidth{ DropdownWidth{}.value };
            // A ribbon control hands its text down to the strip and keeps only the icon on top.
            bool textOnDropdown{ false };
        };
    private:
        template <typename... Args>
        static Config makeConfig(const Args&...);
        static ButtonViewMode mainViewMode(const Config&);
        // The text a ribbon strip carries: the control's own text, then the mark. A strip that
        // carries no text states nothing here - the mark is its icon.
        void adjustDropdownPartText(AdjustTextEvent&) const;
        void appendDropdownMark(Text&) const;
        // Opens the popup and holds the dropped down state for as long as it is up. showDropdown()
        // runs the popup modally, so it returns once the popup has closed.
        void runDropdown(Control& initiator);
        void setDroppedDown(const bool value);
    private:
        // Design box the mark is drawn in: the strip's icon size, and the room the mark takes at
        // the end of a ribbon strip's text. The mark itself is smaller than its box.
        inline static constexpr float k_markBox{ 12.0f };
        inline static constexpr float k_markSpacing{ 4.0f };
        Config m_config;
        bool m_droppedDown{ false };
        float m_droppedDownFactor{ 0.0f };
    };


    //-------------------------------------------------------------------------


    // DropdownControlBase
    //
    // Only the templates stay here - the constructor, makeConfig() and dropPopup() - because every
    // caller instantiates them from this interface. Every other body lives in
    // DropdownControlBase.cpp.

    // makeConfig() is called twice rather than routed through a delegating constructor. A private
    // constructor taking the Config would be ambiguous with this one: a Config argument
    // binds to Config&& here and to const Config& there, both identity conversions, and the
    // reference binding tiebreaker picks the less cv-qualified one - this constructor - before
    // partial ordering is ever consulted. The delegation would then recurse, growing the pack by
    // one Config each round until the compiler gives up. Reading the pack after forwarding it is
    // safe because Props only ever copies out of it, which is what ButtonBase already relies on.
    template<typename ...Args>
    DropdownControlBase::DropdownControlBase(const CreateParams& params, Args && ...args)
        :
        SplitButtonBase{ params, std::forward<Args>(args)..., mainViewMode(makeConfig(args...)) },
        m_config{ makeConfig(args...) }
    {
        createSecondaryPart<DropdownPart>(*this, m_config.placement);
    }

    template<ClassOfFormControl ControlClass, typename ...Args>
    int DropdownControlBase::dropPopup(FormBase& form, Args&&... args)
    {
        Form<ControlClass> popup = form.createPopup<ControlClass>(
            this,
            std::forward<Args>(args)...
        );
        popup.setDropdownClearance(1.0f);
        popup.setPlacement(FormPlacement::BottomLeft, boundsInForm());
        // And at least as wide as it - a list narrower than the face it fell from reads as
        // belonging to something else. In design units, which a popup shares with its parent.
        popup.setMinWidth(scaledWidth() / form.scaler().factor());
        return popup.execute();
    }

    template<typename ...Args>
    DropdownControlBase::Config DropdownControlBase::makeConfig(const Args&... args)
    {
        Config result;
        // How the control lays its icon out against its text.
        result.viewMode = READ_PROPERTY(ButtonViewMode, ButtonViewMode::TextLabel);
        // The design width of the dropdown strip.
        result.dropdownWidth = READ_PROPERTY(DropdownWidth, DropdownWidth{}).value;
        // The side of the face the strip stands at - a top icon puts it below whatever is asked.
        result.placement = READ_PROPERTY(SecondaryPartPlacement, SecondaryPartPlacement::Right);
        // A top icon takes the strip below it and moves the text onto the strip, as a ribbon
        // control does. Any other face has the strip at its right, or at its left where asked.
        const bool topIcon = hasTopIcon(result.viewMode);
        if (topIcon)
            result.placement = SecondaryPartPlacement::Bottom;
        else if (result.placement != SecondaryPartPlacement::Left)
            result.placement = SecondaryPartPlacement::Right;
        result.textOnDropdown = topIcon;
        return result;
    }

}
