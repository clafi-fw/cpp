export module ClaFi.Core.System.UiTypes;

export import :Keys;
export import :Point;
export import :Rect;
export import :Color;
export import :TextTypes;
export import :State;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    // The size of a cursor image and the point in it that does the pointing.
    export struct CursorInfo
    {
        IntPoint size;
        IntPoint hotSpot;
    };


    // The shape the pointer wears over a control.
    export enum class CursorShape {
        Arrow,
        IBeam,
        Hand,
        Wait,
        SizeWE,   // the double arrow of a width being dragged
        SizeNS,   // the double arrow of a height being dragged
        Move,
        NotAllowed
    };

    // The cursor as the platform holds it, opaque above the platform layer. See UI-Types
    export struct Cursor
    {
        std::uintptr_t value{ 0 };
    };

    // What the user did that led here, as the display server numbers it. See UI-Types
    export struct InputStamp
    {
        // The server's number for the event. Zero is no event at all.
        std::uint32_t serial{ 0 };
        [[nodiscard]] bool empty() const { return serial == 0; }
    };

    // What a control does with the mouse input the pointer position hands it. See UI-Types
    export enum class HitTest {
        Client,       // the control receives mouse input
        Title,        // dragging it moves the window
        MaxButton,    // it opens the Windows 11 snap menu
        Transparent   // input passes through to the controls or windows underneath
    };

    // Whether Tab and the arrows can land on a control. See UI-Types
    export enum class NavigationReach
    {
        Yes,
        No
    };

    // What a mouse press on a control does with the focus. See UI-Types
    export enum class MouseFocus
    {
        Self,     // the control takes it
        Parent,   // what a press on the parent does - a label, a slider's thumb
        Keep      // it stays where it is - a tool bar's button beside an editor
    };

    // Whether a mouse press is aimed at the control or at its parent. See UI-Types
    export enum class ClickTarget
    {
        Self,     // its own hover and press looks, and the mouse click raised on it
        Parent    // the parent's, as though the control were part of the parent
    };

    // Whether a container holds the focus for its current item. See UI-Types
    export enum class FocusScope
    {
        Yes,      // the current item follows the focus, and Tab steps over the scope as a whole
        No
    };

    // An item's membership in its focus scope's multi-selection. See UI-Types
    export enum class MultiSelectionState
    {
        NotApplicable, // the scope has no multi-selection or excludes this item
        Selected,      // the item belongs to the selection
        Unselected     // the item can join the selection
    };

    // What the platform layer switches on - window class, styles, activation. See UI-Types
    export enum class WindowRole {
        Dialog,
        Menu,       // menus, dropdowns, date pickers
        Tooltip
    };

    // The platform, as a service standing below the context sees it.
    export class IPlatformServices
    {
    public:
        virtual ~IPlatformServices() = default;
    };

    // How a control presents an action. See UI-Types
    export enum class ActionPresenterRole
    {
        Button,          // Invokes the action on click and includes its shortcut in the tooltip.
        MenuItem,        // Shows the shortcut in the menu and invokes the action on click.
        SecondaryButton, // The split button invokes the action for its dropdown strip.
        SubmenuOpener    // Opens a submenu of the action's child commands.
    };


    export using ScaleFactor = float;

    template<typename Value, typename Tag>
    struct NumericValueWrapper
    {
        Value value;
        bool operator<(NumericValueWrapper other) const { return value < other.value; }
        bool operator>(NumericValueWrapper other) const { return value > other.value; }
        bool operator<=(NumericValueWrapper other) const { return value <= other.value; }
        bool operator>=(NumericValueWrapper other) const { return value >= other.value; }
        bool operator==(NumericValueWrapper other) const { return value == other.value; }
        bool operator<(Value other) const { return value < other; }
        bool operator>(Value other) const { return value > other; }
        bool operator<=(Value other) const { return value <= other; }
        bool operator>=(Value other) const { return value >= other; }
        bool operator==(Value other) const { return value == other; }
    };

    // A tone's pitch, bit-compatible with the uint32_t ::Beep takes.
    export struct Frequency : public NumericValueWrapper<std::uint32_t, Frequency> {};
    // A span of time, bit-compatible with the uint32_t ::SetTimer takes.
    export struct MilliSeconds : public NumericValueWrapper<std::uint32_t, MilliSeconds> {};


    // Which way along an axis a scroll goes.
    export enum class ScrollDirection {
        ToBegin,
        ToEnd
    };

    // Which of a scroll box's two axes is meant.
    export enum class ScrollAxis {
        Vertical, Horizontal
    };

    // What the data says about a control - may it be acted on, is it chosen. See UI-Types
    export struct ActionState
    {
        bool enabled{ true };
        bool selected{ false };
        bool isStateDefault() const { return enabled && !selected; }
    };

    // A side button of the mouse, named by what the system takes it to mean.
    export enum class SideButton
    {
        Back,       // XBUTTON1 on Windows, BTN_SIDE on Linux
        Forward     // XBUTTON2 on Windows, BTN_EXTRA on Linux
    };

    // ControlFlags are declared here but there is no a public member of this type.
    // Only one that exists declared in the Control class and is private.
    // But the type is here because Horizontal/VericalAlign enums relay on it
    export using ControlFlag = FlagByte ;
    export using ControlFlags = FlagByte ;
    export using ControlFlags2 = FlagByte ;
    //
    export constexpr ControlFlag cfHorizontalAlignBit1 = 1;
    export constexpr ControlFlag cfHorizontalAlignBit2 = 2;
    export constexpr ControlFlag cfHorizontalAlignMask = cfHorizontalAlignBit1 | cfHorizontalAlignBit2;
    export constexpr ControlFlag cfVerticalAlignBit1 = 4;
    export constexpr ControlFlag cfVerticalAlignBit2 = 8;
    export constexpr ControlFlag cfVerticalAlignMask = cfVerticalAlignBit1 | cfVerticalAlignBit2;
    export constexpr ControlFlag cfHidden = 16;
    export constexpr ControlFlag cfTextTrimmed = 32;
    // Set on the **container**, not on the child: what it says is that the collection is no
    // longer ordered by geometry - see Control::firstChildInViewport.
    export constexpr ControlFlag cfChildHidden = 64;
    // The last measure took the width from a preference, so the content does not decide it.
    export constexpr ControlFlag cfWidthStated = 128;

    // Second flagset of Control
    export constexpr ControlFlag cfPainted      = 1;
    export constexpr ControlFlag cfTextDrawn    = 2;
    export constexpr ControlFlag cfVerticalTextAnchorBit1 = 4;
    export constexpr ControlFlag cfVerticalTextAnchorBit2 = 8;
    export constexpr ControlFlag cfVerticalTextAnchorMask = cfVerticalTextAnchorBit1 | cfVerticalTextAnchorBit2;
    export constexpr ControlFlag cfHorizontalTextAnchorBit1 = 16;
    export constexpr ControlFlag cfHorizontalTextAnchorBit2 = 32;
    export constexpr ControlFlag cfHorizontalTextAnchorMask = cfHorizontalTextAnchorBit1 | cfHorizontalTextAnchorBit2;
    export constexpr ControlFlag cfNoWordWrap   = 64;
    export constexpr ControlFlag cfReserved7    = 128;

    // What the second flagset holds at rest: text anchored Top and across None, the rest clear.
    export constexpr ControlFlags2 cfDefaultFlags2 = cfVerticalTextAnchorBit1;

    // Where a control sits across the space its parent gives it.
    export enum class HorizontalAlign : FlagByte {
        Fill = 0,
        Left = cfHorizontalAlignBit1,                           /* 1U */
        Center = cfHorizontalAlignBit2,                         /* 2U */
        Right = cfHorizontalAlignBit1 | cfHorizontalAlignBit2   /* 3U */
    };

    // Where a control sits down the space its parent gives it.
    export enum class VerticalAlign : FlagByte {
        Fill = 0,
        Top = cfVerticalAlignBit1,                          /*  4U */
        Center = cfVerticalAlignBit2,                       /*  8U */
        Bottom = cfVerticalAlignBit1 | cfVerticalAlignBit2  /* 12U */
    };

    // Where the measured text block sits down its zone, moving as a whole and drawing alone.
    export enum class VerticalTextAnchor : FlagByte
    {
        Top = cfVerticalTextAnchorBit1,
        Center = cfVerticalTextAnchorBit2,
        Bottom = cfVerticalTextAnchorBit1 | cfVerticalTextAnchorBit2
    };

    // Where the text block sits across its zone, or None for no block. See UI-Types
    export enum class HorizontalTextAnchor : FlagByte
    {
        None = 0,
        Left = cfHorizontalTextAnchorBit1,
        Center = cfHorizontalTextAnchorBit2,
        Right = cfHorizontalTextAnchorBit1 | cfHorizontalTextAnchorBit2
    };

    // Whether a text is broken to the box it is drawn in. See UI-Types
    export enum class WordWrap : FlagByte
    {
        Yes = 0,
        No = cfNoWordWrap
    };

    // How a line on cells meets a character its font lacks. See TextEngine-Types#mono-paragraph
    export enum class CellFallback
    {
        Native,         // the line is laid out natively, where another font can draw the character
        MissingGlyph    // the line stays on cells, and the character is the font's missing glyph
    };

    // Both text anchors together, which is how every mapping reads them. See UI-Types
    export struct TextAnchor
    {
        VerticalTextAnchor vertical{ VerticalTextAnchor::Top };
        HorizontalTextAnchor horizontal{ HorizontalTextAnchor::None };

        bool operator==(const TextAnchor&) const = default;
    };

    export using TagValue = std::uintptr_t;

    template<typename T>
    concept IntegralOrEnum = std::is_integral_v<T> || std::is_enum_v<T>;

    // One pointer-sized value holding an address, an integer or packed fields. See UI-Types
    export struct Tag {
        std::uintptr_t value;

        constexpr Tag() : value{ 0 } {}

        // --- Constructors ---

        // Pointer storage (void* handles any pointer type)
        Tag(const void* ptr) : value{ reinterpret_cast<std::uintptr_t>(ptr) } {}

        // Single integer/enum storage
        template<IntegralOrEnum T>
        constexpr Tag(T val) : value{ static_cast<std::uintptr_t>(val) } {}

        // Multi-value storage (packs 2, 4, or 8 values)
        template<IntegralOrEnum... Ts>
            requires (sizeof...(Ts) > 1)
        constexpr Tag(Ts... args) : value(0) {
            constexpr std::size_t count = sizeof...(Ts);
            constexpr std::size_t bits = (sizeof(std::uintptr_t) * 8) / count;
            constexpr std::uintptr_t mask = (static_cast<std::uintptr_t>(1) << bits) - 1;

            std::size_t shift = 0;
            // Fold expression: packs args from right to left (or left to right)
            ((value |= (static_cast<std::uintptr_t>(args) & mask) << (shift++ * bits)), ...);
        }

        // --- Getters ---

        // Reinterpret full value as pointer or specific type
        template<typename T>
        T get() const {
            if constexpr (std::is_pointer_v<T>)
                return reinterpret_cast<T>(value);
            else
#pragma warning(push)
#pragma warning(disable : 4244) // 'argument': conversion from 'const uintptr_t' to 'ClaFi::ColorAsUint', possible loss of data
                return static_cast<T>(value);
#pragma warning(pop)
        }

        /**
         * Optimized Indexed Getter
         * @tparam N The index (e.g., 0-1 for halves, 0-3 for quarters)
         * @tparam Total The total number of segments (2, 4, or 8)
         * @tparam T The return type
         */
        template<std::size_t N, std::size_t Total, typename T>
            requires (Total > 0 && N < Total)
        T get() const {
            constexpr std::size_t bits = (sizeof(std::uintptr_t) * 8) / Total;
            constexpr std::uintptr_t mask = (static_cast<std::uintptr_t>(1) << bits) - 1;
            return static_cast<T>((value >> (N * bits)) & mask);
        }

        // Comparing two of the **same** derived type: hidden friends, so that both operands
        // are explicit parameters.
        //
        // As a member this is ambiguous. The implicit object argument needs a
        // derived-to-base conversion while the other operand is an exact match, and C++20
        // also synthesises the reversed candidate `b == a`, which has exactly the same
        // conversions - leaving nothing to break the tie (MSVC C2666). Two explicit
        // parameters make both candidates symmetric, so the "not a rewritten candidate"
        // tie-break applies and the normal one wins.
        friend bool operator==(const Tag& a, const Tag& b) { return a.value == b.value; }
        friend bool operator>(const Tag& a, const Tag& b) { return a.value > b.value; }

        // Comparison against enums, integers and pointers. Constrained to exclude Derived
        // so it never competes with the friends above - and so that comparing two
        // **different** derivations does not compile, which is the point of deriving rather
        // than aliasing: the else branch cannot static_cast another TagBase to uintptr_t.
        template<typename T>
            requires (!std::is_same_v<std::decay_t<T>, Tag>)
        bool operator==(const T& other) const {
            if constexpr (std::is_pointer_v<T>) return value == reinterpret_cast<std::uintptr_t>(other);
            else return value == static_cast<std::uintptr_t>(other);
        }
        template<typename T>
            requires (!std::is_same_v<std::decay_t<T>, Tag>)
        bool operator>(const T& other) const {
            if constexpr (std::is_pointer_v<T>) return value > reinterpret_cast<std::uintptr_t>(other);
            else return value > static_cast<std::uintptr_t>(other);
        }

        // Pre-increment: ++t
        Tag& operator++() {
            ++value;
            return static_cast<Tag&>(*this);
        }

        // Post-increment: t++
        Tag operator++(int) {
            const Tag temp = static_cast<Tag&>(*this);
            ++value;
            return temp;
        }

        // Pre-decrement: --t
        Tag& operator--() {
            --value;
            return static_cast<Tag&>(*this);
        }

        // Post-decrement: t--
        Tag operator--(int) {
            Tag temp = static_cast<Tag&>(*this);
            --value;
            return temp;
        }
    };
    static_assert(sizeof(Tag) == sizeof(void*), "Tag overhead detected!");

    // The Tag a grid group's span row is given.
    export struct SpanTag
    {
        Tag value;
    };

    // Where a form is put when it is shown. See UI-Types
    export enum class FormPlacement {
        Default,
        ScreenRight,
        OverText,
        Center,         // centered on the anchor
        BottomLeft,     // **under** the anchor, its **left** edge level with the anchor's
        Top,            // **above** the anchor, its **left** edge level with the anchor's
        Right,          // **beside** the anchor, off its **right** edge and level with its top
        BottomRight,    // **under** the anchor, its **right** edge level with the anchor's
        ContextMenu,    // right where the mouse pointer is, or BottomLeft using keyboard
        Mouse,          // under the mouse cursor
        DragPreview     // its top left follows the anchor, including across a screen edge
    };
    export using TooltipPlacement = FormPlacement;

    // Which way a form's size and its content settle against each other. See UI-Types
    export enum class AutoFit
    {
        No,    // the content is laid out into the window
        Yes    // the window is placed again around whatever the content came out as
    };

    export struct KeyModifiers
    {
        bool shift{};
        bool ctrl{};
        bool alt{};
        // No modifier is held - none of the three, not merely not all of them. `!(shift && ctrl)`
        // would be true whenever either was up, counting a plain Shift press as unmodified.
        [[nodiscard]] bool empty() const { return !(shift || ctrl || alt); }
    };

    // TODO: move BakedPathCommand and BakedPathPoint to the CPU modules - nothing else uses them.
    // Whether a baked path point begins a figure, continues it, or closes it at its start.
    export enum class BakedPathCommand
    {
        Move,
        Line,
        Close
    };
    export struct BakedPathPoint {
        BakedPathPoint(FloatPoint p, BakedPathCommand c) : coord(p), command(c) {}
        BakedPathPoint(float x, float y, BakedPathCommand c) : coord{ x,y }, command(c) {}
        FloatPoint coord;
        BakedPathCommand command;
    };

    export struct CustomFloatPoint : public FloatPoint
    {
    public:
        // using FloatPoint::FloatPoint;
        // redefine only to fix intellisense

        constexpr CustomFloatPoint(float x, float y)
            :
            FloatPoint{ x, y }
        {
        }
        constexpr CustomFloatPoint(float xy)
            :
            FloatPoint{ xy }
        {
        }

        constexpr CustomFloatPoint(const FloatPoint& value)
            :
            FloatPoint{ value }
        {
        }
        constexpr CustomFloatPoint()
            :
            FloatPoint{}
        {
        }
    };
    export struct Padding : public CustomFloatPoint { using CustomFloatPoint::CustomFloatPoint; };
    export struct Spacing : public CustomFloatPoint { using CustomFloatPoint::CustomFloatPoint; };
    export struct MinSize : public CustomFloatPoint { using CustomFloatPoint::CustomFloatPoint; };
    export struct PreferredSize : public CustomFloatPoint { using CustomFloatPoint::CustomFloatPoint; };
    export struct MaxSize : public CustomFloatPoint { using CustomFloatPoint::CustomFloatPoint; };
    export struct FixedSize : public CustomFloatPoint { using CustomFloatPoint::CustomFloatPoint; };

    export struct FixedWidth
    {
        float width;
        float minHeight{ 0.0f };
        float maxHeight{ k_maxFloat };
    };

    export struct FixedHeight
    {
        float height;
        float minWidth{ 0.0f };
        float maxWidth{ k_maxFloat };
    };
    
    // How heavy a stroke is, from no stroke up. Each grade's design width is strokeWidth's answer.
    export enum class Thickness
    {
        None,       // No stroke at all
        Hairline,   // 1 pixel width at scales up to 294%
        Thin,
        Regular,
        Bold,
        Heavy
    };

    // A grade's design width in points. Scaler::scaledStrokeWidth turns it into device pixels.
    export [[nodiscard]] constexpr float strokeWidth(Thickness thickness)
    {
        switch (thickness)
        {
            case Thickness::None:
                return 0.0f;
            case Thickness::Hairline:
                return 0.51f;
            case Thickness::Thin:
                return 0.83f;
            case Thickness::Regular:
                return 1.5f;
            case Thickness::Bold:
                return 2.0f;
            case Thickness::Heavy:
                return 4.0f;
        }
        noReach("strokeWidth: a Thickness with no width");
    }

    export struct Border { Thickness value; };
    export struct Radius { float value; };

    export struct DesignDimensions : public CustomFloatPoint { using CustomFloatPoint::CustomFloatPoint; };

    // Which pass of the layout and paint cycle an event belongs to.
    export enum class EventPhase {
        Calculate,
        Paint
    };

    // Whether what an overlay control paints is held to its own bounds.
    export enum class ClippingMode
    {
        Standard,
        Unbounded
    };

    export struct OverlayEntry
    {
        const void* control;
        ClippingMode clippingMode{ ClippingMode::Standard };
    };

    export struct TabColors
    {
        Color surface{};
        Color lineCaps{};
        Color tabLine{};
        Color indicator{};
        float indicatorFactor{};
    };

    // The edge along which a tab strip runs. See Item-Containers#tabplacement
    export enum class TabPlacement
    {
        Top,
        Bottom,
        Left,
        Right
    };

    export struct TabGeometry
    {
        FloatPoint origin;
        TabPlacement placement;
        float lineStart;
        float lineEnd;
        float tabStart;
        float tabEnd;
        float tabProtrusion;
        float cornerRadius;
        float lineWidth;
        float indicatorHeight;
    };

    // Whether a two-state control is checked.
    export enum class Checked
    {
        No,
        Yes
    };


    // Where a mark points, as a fraction of a full turn clockwise from pointing down.
    export namespace ChevronTurn
    {
        constexpr float Down = 0.0f;
        constexpr float Left = 0.25f;
        constexpr float Up = 0.5f;
        constexpr float Right = -0.25f;
    }

    // Below: the vocabulary the controls under Controls/Base take as construction properties.
    // It lives here so that using Button costs no import of the base it is built on.

    // Whether later GetStateEvent listeners run. See Controls-Base#statepropagation
    export enum class StatePropagation
    {
        Continue,
        Stop
    };

    // Whether choosing the selected button runs the pick callback again.
    export enum class RepeatChoice
    {
        Skip,
        Pick
    };

    // Which states to refresh after activation. See Controls-Base#choicerefresh
    export enum class ChoiceRefresh
    {
        Manual,
        Self,
        SelfAndSiblings
    };

    // Options for ButtonBase::bindChoice. See Controls-Base#choicebindingoptions
    export struct ChoiceBindingOptions
    {
        RepeatChoice repeat{ RepeatChoice::Pick };
        ChoiceRefresh refresh{ ChoiceRefresh::Manual };
        StatePropagation propagation{ StatePropagation::Continue };
        bool pickOnContextClick{ false };
        std::function<bool()> enabled{};
    };

    // Whether a button shows its selection indicator, and when.
    export enum class IndicatorVisibility
    {
        None,
        Always,
        Hover
    };

    // What a button's selection indicator is drawn as.
    export enum class IndicatorStyle
    {
        Check,    // a check box
        Radio,    // a radio button
        Custom    // the derived class paints its own
    };

    // Whether a button's selection is shown on its surface.
    export enum class ShowSelectionOnSurface
    {
        No,
        Yes
    };

    // Where a button's selection indicator sits.
    export enum class IndicatorPlacement
    {
        LeftCenter,     // before the content, centered vertically
        TopLeft,        // before the content, aligned to the top
        OverlayTopLeft  // over the content at the top left, without reserving a column
    };

    // Design size of the icon a control draws.
    export struct IconSize : public DesignDimensions
    {
        using DesignDimensions::DesignDimensions;
    };

    // Which parts of a button to show and where to place its icon. See Controls-Base#buttonlayout
    export enum class ButtonLayout
    {
        TextOnly,
        IconLeft,       // to the left of the text, centered vertically
        IconTopLeft,    // above the text, aligned to the left
        IconTopCenter,  // above the text, centered horizontally
        IconBottomLeft, // below the text, aligned to the left
        IconOnly
    };

    // Whether the icon sits above the caption.
    export constexpr bool hasIconAboveText(ButtonLayout layout)
    {
        return layout == ButtonLayout::IconTopLeft || layout == ButtonLayout::IconTopCenter;
    }

    // The icon a button carries at the end of its line. See Controls-Base
    export enum class EndIcon
    {
        None,
        OpensWindow,   // the command opens a window of its own
        OpensList      // the command opens a list of its own, beside the line
    };

    // Where the dropdown mark points with the popup closed and with it open. See UI-Types
    export struct DropdownMarkTurn
    {
        float closed{ ChevronTurn::Down };
        float open{ ChevronTurn::Up };
    };

    // Design width of a dropdown strip standing beside the control's face. See UI-Types
    export struct DropdownWidth
    {
        float value{ 18.0f };
    };

    // What an expander draws of itself, and what its header is built from. See UI-Types
    export enum class ExpanderViewMode
    {
        Section,
        Divider,
        Ellipsis,
        TreeNode
    };

    // Where a panel puts its own text.
    export enum class TextPlacement
    {
        Body,
        Top,
        Left
    };

    // A width to hold a panel's text to, or nothing to let it size itself.
    export struct FixedTextWidth
    {
        const std::optional<float> value;
    };

    // Where a bar sits in a panel, in the order the panel is read.
    export enum class PanelSlot
    {
        Top,
        Left,
        Body,
        Right,
        Bottom,
        Count
    };

    // Whether a slider carries the stepping buttons at its ends.
    export enum class ScrollButtons
    {
        Yes,
        No
    };

    // The step size and end behavior requested by the scrolled control. See Controls#scrollmetrics
    export struct ScrollMetrics
    {
        FloatPoint stepSize{ 20.0f, 20.0f }; // a button press or a wheel notch, in design units
        bool allowScrollPastEnd{ false };    // whether the last step can scroll to the top
    };

    // The visible and total lengths along one axis. See Controls#scrollrange
    export struct ScrollRange
    {
        float viewportExtent{};
        float contentExtent{};
        [[nodiscard]] constexpr float maxPosition() const
        {
            return (std::max)(contentExtent - viewportExtent, 0.0f);
        }
    };

    // Whether the control looks as a slider or as a scroll bar.
    export enum class SliderViewMode
    {
        Slider,
        ScrollBar
    };

    // The picture a dialog leads with, one name per kind of thing a dialog is about. See UI-Types
    export enum class MessageIcon
    {
        None,
        Warning,
        Error,
        Question,
        Information,
        Ok
    };

    // One answer a dialog offers.
    export enum class DialogAnswer
    {
        Ok,
        Cancel,
        Yes,
        No,
        Save,
        Discard
    };

    // Whether the in-place editor can open and accept changes. See UI-Types#editoraccess
    export enum class EditorAccess
    {
        None,      // the editor stays closed
        ReadOnly,  // the user can read and copy the text
        Editable   // the user can submit changes
    };

    // The initial selection in a combo box. An empty index leaves the box unselected.
    export struct SelectedItemIndex
    {
        std::optional<std::size_t> value{};
    };

    // The size of each dropdown item's icon in design units.
    export struct DropdownItemIconSize : public DesignDimensions
    {
        using DesignDimensions::DesignDimensions;
    };

    // The icon and text layout of each dropdown item. See Controls#combobox
    export struct DropdownItemLayout
    {
        ButtonLayout buttonLayout;
    };

}

namespace ClaFi::Controls
{
    // The edge of a split button that holds its secondary control.
    export enum class SecondaryPartPlacement
    {
        Right,
        Bottom,
        Left
    };

    // Whether the control handles editing keys. See Controls-Base
    export enum class EditMode
    {
        No,
        Yes
    };

    // Whether the user can enter and leave edit mode. See Controls-Base
    export enum class EditModeSwitching
    {
        No,    // stays in edit mode
        Yes    // Return enters edit mode and Escape cancels the edit
    };

    // What caused the control to enter edit mode. See Controls-Base
    export enum class EditModeTrigger
    {
        ReturnKey,          // the user pressed Return
        PressOrContextMenu, // a pointer press or a context menu request
        Programmatic        // the caller enabled edit mode with setEditMode
    };
}
