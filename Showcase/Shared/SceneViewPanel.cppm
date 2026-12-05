export module ClaFiApps.SceneViewPanel;

import ClaFi.Controls.Panel;
import ClaFi.PathArt.Scene;
import ClaFi.Core.Foundation;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFiApps
{
    using namespace ClaFi;
    using ClaFi::Controls::Panel;

    // Routes pointer gestures to the view under the pointer in a rendered scene.
    export class SceneViewPanel : public Panel
    {
    public:
        using Panel::Panel;
        // The first rectangle is on the form. The second is in the scene's render target.
        void showScene(PathArt::Scene&, const FloatRect& bounds, const FloatRect& renderBounds);
        void clearScene(); // Release a held view and discard pending motion when the scene leaves.
        // Carries a drag let go on and brings the wheel's notches in, over the time since the last.
        void advanceView();
        [[nodiscard]] CursorShape cursor() const override;
    protected:
        virtual void unhandledDoubleClick(NestedDoubleClickEvent&) {}
        void mouseMove(MouseMoveEvent&) override;
        void nestedPressDown(PressDownEvent&) override;
        void nestedDrag(DragEvent&) override;
        void nestedPressUp(PressUpEvent&) override;
        void nestedDoubleClick(NestedDoubleClickEvent&) override;
        void nestedMouseWheel(MouseWheelEvent&) override;
    private:
        using Clock = std::chrono::steady_clock;

        // A move of the pointer in a drag, kept to tell how fast the drag went as it was let go.
        struct DragStep
        {
            Clock::time_point at{};
            FloatPoint by{};
        };

        struct WheelZoom
        {
            float notches{};
            PointInForm pointer{};
        };
    private:
        [[nodiscard]] bool movesView() const;
        [[nodiscard]] bool dragMovesViewFrom(PointInForm) const;
        // The point, or the movement, in the bounds the scene is drawn in, from the panel's.
        [[nodiscard]] FloatPoint scenePoint(PointInForm) const;
        [[nodiscard]] FloatPoint sceneMovement(FloatPoint) const;
    private:
        // The moves before a drag is let go that the speed it glides on at is taken from.
        static constexpr std::chrono::milliseconds k_glideWindow{ 80 };
        // How long a glide takes to slow to about a third of its speed, in seconds.
        static constexpr float k_glideSlowing{ 0.35f };
        // The speed a glide stops at, in pixels a second.
        static constexpr float k_glideStop{ 2.0f };
        // How long the wheel's notches take to come about two thirds of the way in, in seconds.
        static constexpr float k_notchEasing{ 0.08f };
        PathArt::Scene* m_scene{ nullptr };
        FloatRect m_sceneBounds{}; // where the scene stands on the form
        FloatRect m_sceneRenderBounds{}; // the bounds the scene is drawn in
        FloatPoint m_sceneScale{ 1.0f, 1.0f }; // render pixels per panel unit on each axis
        bool m_pointerShowsHand{}; // where a drag from the pointer would move the view
        // Where the pointer stood at the last move of a drag that moves the view.
        std::optional<PointInForm> m_dragPos{};
        std::size_t m_dragViewIndex{};
        bool m_pressBecameDrag{}; // it left the slack a click is allowed
        std::vector<DragStep> m_dragSteps{};
        FloatPoint m_glideSpeed{}; // pixels a second
        std::map<std::size_t, WheelZoom> m_pendingWheel{};
        Clock::time_point m_lastAdvance{ Clock::now() };
    };

    void SceneViewPanel::clearScene()
    {
        if (m_scene && m_dragPos)
            m_scene->letGoView({ 0.0f, 0.0f }, m_sceneRenderBounds);
        m_pointerShowsHand = false;
        m_dragPos.reset();
        m_pressBecameDrag = false;
        m_dragSteps.clear();
        m_glideSpeed = {};
        m_pendingWheel.clear();
        m_scene = nullptr;
    }

    void SceneViewPanel::showScene(PathArt::Scene& scene, const FloatRect& bounds,
        const FloatRect& renderBounds)
    {
        if (m_scene != &scene)
            clearScene();
        m_scene = &scene;
        m_sceneBounds = bounds;
        m_sceneRenderBounds = renderBounds;
        m_sceneScale = bounds.empty() ? FloatPoint{ 1.0f, 1.0f }
            : FloatPoint{ renderBounds.width() / bounds.width(), renderBounds.height() / bounds.height() };
    }

    // A frame that comes late, after the window was hidden, moves the view as one of a tenth of a
    // second would, so the glide does not leap.
    void SceneViewPanel::advanceView()
    {
        const Clock::time_point now = Clock::now();
        const float seconds = std::min(0.1f,
            std::chrono::duration<float>(now - m_lastAdvance).count());
        m_lastAdvance = now;
        if (!movesView())
            return;
        if (!m_dragPos && (m_glideSpeed.x != 0.0f || m_glideSpeed.y != 0.0f))
        {
            m_scene->dragViewIn(m_dragViewIndex, sceneMovement(m_glideSpeed * seconds), m_sceneRenderBounds);
            m_glideSpeed = m_glideSpeed * std::exp(-seconds / k_glideSlowing);
            if (std::hypot(m_glideSpeed.x, m_glideSpeed.y) < k_glideStop)
                m_glideSpeed = {};
        }
        for (auto it = m_pendingWheel.begin(); it != m_pendingWheel.end();)
        {
            float& pending = it->second.notches;
            const FloatPoint point = scenePoint(it->second.pointer);
            const float notches = pending * (1.0f - std::exp(-seconds / k_notchEasing));
            if (std::abs(pending - notches) < 0.002f)
            {
                m_scene->scrollViewAt(it->first, pending, point);
                it = m_pendingWheel.erase(it);
            }
            else
            {
                m_scene->scrollViewAt(it->first, notches, point);
                pending -= notches;
                ++it;
            }
        }
    }

    CursorShape SceneViewPanel::cursor() const
    {
        return m_pointerShowsHand ? CursorShape::Hand : Panel::cursor();
    }

    void SceneViewPanel::mouseMove(MouseMoveEvent& event)
    {
        Panel::mouseMove(event);
        m_pointerShowsHand = dragMovesViewFrom(event.posOnForm);
    }

    // **A press where a drag moves the view takes hold of it at once**: it stops a glide, as a hand
    // stops a spinning globe, and holds the view until let go. A press anywhere else leaves the scene
    // moving as it was, and one on a control over the scene is that control's.
    void SceneViewPanel::nestedPressDown(PressDownEvent& event)
    {
        Panel::nestedPressDown(event);
        const PointInForm pressPos = event.clickPos();
        if (event.control != this || !dragMovesViewFrom(pressPos))
            return;
        m_dragPos = pressPos;
        m_dragViewIndex = m_scene->viewIndexAt(scenePoint(pressPos), m_sceneRenderBounds);
        m_pendingWheel.erase(m_dragViewIndex);
        m_pressBecameDrag = false;
        m_dragSteps.clear();
        m_glideSpeed = {};
        m_scene->holdViewIn(m_dragViewIndex, true);
    }

    void SceneViewPanel::nestedDrag(DragEvent& event)
    {
        if (!m_dragPos || !movesView())
        {
            Panel::nestedDrag(event);
            return;
        }
        if (event.pastThreshold())
            m_pressBecameDrag = true;
        const PointInForm current = event.currentPos();
        const FloatPoint by = { current.x - m_dragPos->x, current.y - m_dragPos->y };
        m_dragPos = current;
        if (by.x != 0.0f || by.y != 0.0f)
        {
            m_scene->dragViewIn(m_dragViewIndex, sceneMovement(by), m_sceneRenderBounds);
            m_dragSteps.push_back({ .at = Clock::now(), .by = by });
            invalidate();
        }
        event.lockHoveredControl();
        event.stopPropagation();
    }

    // **A press let go inside the click's slack is a click**, and the scene is told so, however the
    // pointer trembled. The last moves within k_glideWindow determine the release speed.
    void SceneViewPanel::nestedPressUp(PressUpEvent& event)
    {
        Panel::nestedPressUp(event);
        if (!m_dragPos)
            return;
        m_dragPos.reset();
        if (!m_pressBecameDrag)
        {
            m_dragSteps.clear();
            m_scene->clickView(m_sceneRenderBounds);
            return;
        }
        const Clock::time_point now = Clock::now();
        FloatPoint moved = {};
        std::optional<Clock::time_point> firstAt{};
        for (const DragStep& step : m_dragSteps)
        {
            if (now - step.at > k_glideWindow)
                continue;
            moved = moved + step.by;
            if (!firstAt)
                firstAt = step.at;
        }
        m_dragSteps.clear();
        FloatPoint releaseSpeed{};
        if (firstAt)
        {
            const float seconds = std::max(std::chrono::duration<float>(now - *firstAt).count(),
                1.0f / 120.0f);
            releaseSpeed = moved * (1.0f / seconds);
        }
        if (std::hypot(releaseSpeed.x, releaseSpeed.y) < k_glideStop)
        {
            releaseSpeed = {};
        }
        m_glideSpeed = m_scene->usesViewInertia() ? releaseSpeed : FloatPoint{};
        m_scene->letGoView(sceneMovement(releaseSpeed), m_sceneRenderBounds);
    }

    // **A double click on the panel where a drag moves the view is the scene's first**, after its
    // first click. The press it ends goes on as a press, so it holds the view and is let go as any
    // press is. The host can act on a double click the scene leaves.
    void SceneViewPanel::nestedDoubleClick(NestedDoubleClickEvent& event)
    {
        Panel::nestedDoubleClick(event);
        const bool onPanel = &event.clickedControl == this;
        if (onPanel && dragMovesViewFrom(event.clickPos())
            && m_scene->doubleClickView(m_sceneRenderBounds))
            return;
        unhandledDoubleClick(event);
    }

    void SceneViewPanel::nestedMouseWheel(MouseWheelEvent& event)
    {
        if (!movesView())
        {
            Panel::nestedMouseWheel(event);
            return;
        }
        const FloatPoint point = scenePoint(event.posOnForm);
        const std::size_t viewIndex = m_scene->viewIndexAt(point, m_sceneRenderBounds);
        if (m_scene->usesWheelEasing() && !(m_dragPos && m_dragViewIndex == viewIndex))
        {
            WheelZoom& wheel = m_pendingWheel[viewIndex];
            wheel.notches += event.delta;
            wheel.pointer = event.posOnForm;
        }
        else
        {
            m_scene->scrollViewAt(viewIndex, event.delta, point);
        }
        event.handled = true;
        invalidate();
    }

    bool SceneViewPanel::movesView() const
    {
        return m_scene && m_scene->offersView();
    }

    bool SceneViewPanel::dragMovesViewFrom(const PointInForm point) const
    {
        return movesView() && m_scene->dragMovesViewFrom(scenePoint(point), m_sceneRenderBounds);
    }

    FloatPoint SceneViewPanel::scenePoint(const PointInForm point) const
    {
        const FloatPoint local = { point.x - m_sceneBounds.left, point.y - m_sceneBounds.top };
        return m_sceneRenderBounds.topLeft() + sceneMovement(local);
    }

    FloatPoint SceneViewPanel::sceneMovement(const FloatPoint movement) const
    {
        return { movement.x * m_sceneScale.x, movement.y * m_sceneScale.y };
    }
}
