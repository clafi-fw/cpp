module;
#include "../Y-Core/System/EventBindings.h"
export module ClaFiApps.BasesTree;

import ClaFi.Controls.Base.Container;
import ClaFi.Controls.Base.DropdownControlBase;

import ClaFi.Core.Context.FormContext;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.StyleSheet;
import ClaFi.Core.TextEngine.Text;
import ClaFi.Core.TextEngine.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.InkWell;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFiApps
{
    using namespace ::ClaFi;
    using namespace ::ClaFi::Controls;

    export struct DerivedType
    {
        std::wstring name{};
        std::wstring target{};
        DrawIconFunc drawIcon{};
        bool current{};
    };

    export struct BaseNode
    {
        Text text{};
        std::vector<DerivedType> derived{};
        std::vector<BaseNode> bases{};
        bool basesLeftOut{};
    };

    export using BaseNodes = std::vector<BaseNode>;

    // A menu was asked for on a base's crumb.
    export class BaseLinkContextPopupEvent : public ::ClaFi::Event
    {
    public:
        BaseLinkContextPopupEvent(Control& owner, std::wstring_view linkTarget,
            ContextPopupEvent& request);
    public:
        Control& crumb;
        const std::wstring_view target;   // the page the crumb names
        ContextPopupEvent& popup;
    };

    class BaseCrumb : public DropdownControlBase
    {
    public:
        BaseCrumb(const CreateParams&, const BaseNode&);
    public:
        DECLARE_EVENT(LinkClickEvent, OnBaseLink, onBaseLink)
    public:
        std::wstring_view diagnosticText() const override { return L"BaseCrumb"; }
        [[nodiscard]] const BaseNode& node() const { return m_node; }
        [[nodiscard]] float markCenterX(const FormContext&) const;
    protected:
        void adjustMainText(AdjustTextEvent&) const override;
        void showDropdown(Control& initiator) override;
        void click(ClickEvent&) override;
        [[nodiscard]] Ink dropdownMarkInk() const override { return InkWell::textInk(); }
        [[nodiscard]] DropdownMarkTurn dropdownMarkTurn() const override;
    private:
        const BaseNode& m_node;
    };

    using BaseSpan = std::span<const BaseNode>;

    // Each base links to its page and lists its direct descendants in a dropdown.
    export class BasesTree : public ContainerBase
    {
    public:
        template<typename... Args>
        explicit BasesTree(const CreateParams&, float titleIconSize, Args&&...);
    public:
        DECLARE_EVENT(LinkClickEvent, OnBaseLink, onBaseLink)
        DECLARE_EVENT(BaseLinkContextPopupEvent, OnBaseLinkContextPopup, onBaseLinkContextPopup)
    public:
        void setBases(BaseNodes, const StyleSheet& = StyleSheet::application());
        void clear();
    protected:
        ScaledSize calculateContent(AlignEvent&) override;
        void alignContent(AlignEvent&, ScaledPosition, ScaledSize&) override;
        void paintSurface(PaintEvent&) override;
        void paintOwnText(PaintEvent&) override;
        // Right to the crumb's first base, Left to the crumb it is a base of, Up and Down by row.
        [[nodiscard]] Control* navigationNeighbor(const Control& child,
            const NavigationStep&) override;
        // From above or below, the crumb nearest the line on the near row; from a side, the first.
        [[nodiscard]] Control* navigationEntry(const NavigationStep&) override;
    private:
        // A line's two ends, in the tree's content coordinates.
        struct Line
        {
            FloatPoint from{};
            FloatPoint to{};
        };
        // The line down from a crumb to the bases stacked under it, turning into the last of them.
        struct Trunk
        {
            FloatPoint top{};
            float bottomY{};   // the last stacked base's row center
            float endX{};      // where the turn meets that base
        };
        // The room a crumb or a line takes on a row.
        struct Span
        {
            float left{};
            float right{};
        };
        using Lines = std::vector<Line>;
        using Trunks = std::vector<Trunk>;
        using RowSpans = std::vector<Span>;
        using Rows = std::vector<RowSpans>;
        using Ellipses = std::vector<FloatRect>;
        // One placing of the crumbs: the room it may use, and what every row holds so far.
        struct Placing
        {
            float wallX{ 0.0f };       // where a row ends
            ScaledSpacing spacing{};
            float rowHeight{ 0.0f };   // a crumb's
            float rowPitch{ 0.0f };    // from one row's top to the next
            float indent{ 0.0f };      // from a crumb's left to a base stacked under it
            float minCrumbWidth{};
            float clearance{ 0.0f };   // a crumb keeps this much from what it is not joined to
            ScaledSize ellipsisSize{};   // of the mark after a crumb whose bases are left out
            Rows rows{};
            float rightX{ 0.0f };      // the widest row's end
            int lastRow{ 0 };
        };
        using CrumbsMap = std::unordered_map<const BaseNode*, BaseCrumb*>;
        using ParentCrumbsMap = std::unordered_map<const BaseCrumb*, BaseCrumb*>;
    private:
        ScaledSize placeCrumbs(AlignEvent&, float wallX);
        void placeDirectBases(AlignEvent&, Placing&);
        void placeBases(AlignEvent&, Placing&, const BaseNode& parent);
        [[nodiscard]] bool fitsOnRow(const Placing&, const BaseCrumb& parent,
            const BaseNode&) const;
        [[nodiscard]] int freeRow(const Placing&, float width, float x, float trunkX,
            int previousRow) const;
        [[nodiscard]] float requiredWidth(const Placing&, const BaseNode&) const;
        // Includes the ellipsis when the same base has its own branch elsewhere.
        [[nodiscard]] float crumbRoom(const Placing&, const BaseNode&) const;
        void put(Placing&, const BaseNode&, int row, float x);
        void addLink(Placing&, float fromX, float toX, int row);
        void addStub(Placing&, Lines& stubs, float trunkX, int row, float x);
        void addTrunk(Placing&, const Lines& stubs, float trunkX, float topY, int fromRow,
            int toRow);
        [[nodiscard]] static bool rowFree(const Placing&, int row, Span);
        static void takeSpan(Placing&, int row, Span);
        [[nodiscard]] static int rowOf(const Placing&, const BaseCrumb&);
        [[nodiscard]] static float rowCenterY(const Placing&, int row);
        [[nodiscard]] BaseCrumb& crumbOf(const BaseNode&);
        [[nodiscard]] const BaseCrumb& crumbOf(const BaseNode&) const;
        void addCrumbs(BaseSpan, BaseCrumb* parentCrumb);
        // A step's line in the coordinates the crumbs are placed in.
        [[nodiscard]] FloatPoint lineAmongCrumbs(const NavigationStep&) const;
        // On the nearest row past fromTopY the way downward says, the crumb nearest lineX.
        [[nodiscard]] BaseCrumb* crumbNearLine(float fromTopY, bool downward, float lineX);
    private:
        const float m_titleIconSize;
        BaseNodes m_bases{};
        const StyleSheet* m_styles{ &StyleSheet::application() };
        CrumbsMap m_crumbsMap{};
        ParentCrumbsMap m_parentCrumbs{};   // each to the crumb it is a base of
        Lines m_links{};
        Lines m_branches{};   // the stubs a trunk runs on past, each leaving it with a turn
        Trunks m_trunks{};
        Ellipses m_ellipses{};   // after the crumbs whose bases are left out
        float m_cornerRadius{ 0.0f };   // of a trunk's turn
    };

    template<typename... Args>
    BasesTree::BasesTree(const CreateParams& params, const float titleIconSize, Args&&... args)
        :
        ContainerBase{
            params,
            Padding{ 0.0f },
            Spacing{ 8.0f },
            HorizontalAlign::Fill,
            VerticalAlign::Top,
            std::forward<Args>(args)...
        },
        m_titleIconSize{ titleIconSize }
    {
    }
}
