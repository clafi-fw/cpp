export module ClaFi.PathArt.Scene;

import ClaFi.PathArt.Themes;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.DomEngine;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.Events;
import ClaFi.Core.System.UiTypes;
import ClaFi.Core.System.Utils;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    // What a scene's frames depend on besides the time. See PathArt
    export struct SceneParams
    {
        FloatRect bounds{};
        Graphics::Matrix3x2 transform{}; // the canvas's, from the bounds' coordinates to pixels
        Graphics::BackendType backend{ Graphics::BackendType::Cpu };

        [[nodiscard]] static SceneParams FromCanvas(const Graphics::Canvas&,
            const FloatRect& bounds);

        bool operator==(const SceneParams&) const = default;
    };

    // How a scene that offers a choice of looks is drawn. See PathArt#scenelook
    export enum class SceneLook
    {
        Stylized,   // flat shapes in a few tones
        Realistic   // soft shading, the way a photograph shows it
    };

    export constexpr auto enumNames(SceneLook)
    {
        return std::array{ L"Stylized", L"Realistic" };
    }

    // The particle effect to draw with a scene's theme. See PathArt#weathereffect
    export enum class WeatherEffect
    {
        ThemeDefault,
        None,
        Rain,
        Snow,
        FallingPetals,
        BlowingDust,
        Fireflies,
        FallingLeaves
    };

    export constexpr std::array<std::wstring_view, 8> k_weatherEffectNames{
        L"Theme default", L"None", L"Rain", L"Snow", L"Falling petals", L"Blowing dust",
        L"Fireflies", L"Falling leaves"
    };

    export constexpr std::wstring_view weatherEffectName(const WeatherEffect effect)
    {
        return enumName(k_weatherEffectNames, effect);
    }

    export constexpr std::wstring_view lightningName(const std::optional<bool> lightning,
        const std::wstring_view inherited = {})
    {
        return !lightning ? inherited : *lightning ? L"On" : L"Off";
    }

    export struct SceneWeather
    {
        WeatherEffect effect{ WeatherEffect::ThemeDefault };
        std::optional<bool> lightning{}; // empty follows the theme

        void readNames(std::wstring_view effectName, std::wstring_view lightningName);
        bool operator==(const SceneWeather&) const = default;
    };

    // A choice a scene offers beside its look: its name and its options' names. See PathArt
    export struct SceneChoice
    {
        using DrawIcon = void(*)(Graphics::Canvas&, const FloatRect&);

        std::wstring_view name;
        std::span<const std::wstring_view> options;
        std::wstring_view tooltip{};
        std::span<const std::wstring_view> optionTooltips{};
        bool showOnCanvas{};
        std::span<const DrawIcon> optionIcons{};
        bool selectsTheme{};
        std::optional<std::size_t> checkboxSwitch{}; // index in the scene's switches()
        std::wstring_view groupName{}; // heading shared by consecutive text choices
        bool showsCameraReset{};

        [[nodiscard]] constexpr std::wstring_view tooltipFor(const std::size_t option) const
        {
            return option < optionTooltips.size() && !optionTooltips[option].empty() ? optionTooltips[option] : tooltip;
        }
    };

    // What a host's readout over a scene is drawn in: its chart and its text. See PathArt
    export struct SceneReadoutColors
    {
        Color field; // under the chart's curve, drawn faint
        Color series; // the chart's curve
        Color ink{ 0xFFEBEBEB }; // the text, light unless the scene states a darker one
    };

    // A gesture a scene answers and what it does there, as the host's hints show it. See PathArt
    export struct SceneGesture
    {
        std::wstring_view name; // what the viewer does, as "Drag"
        std::wstring_view effect; // what it does to the scene, as "to choose position"
    };

    // When a frame falls: how far into its cycle, and how many cycles came before. See PathArt
    export struct SceneTime
    {
        [[nodiscard]] static SceneTime FromCycles(double cycles);
        [[nodiscard]] double totalCycles() const;
        [[nodiscard]] double seconds(std::chrono::seconds duration) const;
        void advanceCycles(float increment);

        float cycleTime{}; // fractional part, less than one
        std::int64_t cyclesPassed{}; // for a motion that never comes round
    };

    export class Scene;

    // Demanding sequences in seconds from scene time zero. See PathArt#scene-benchmark
    export struct SceneBenchmark
    {
        std::span<const double> sampleStarts{}; // scene-owned storage valid throughout detection
        std::unique_ptr<Scene> playback{}; // an independent player for scenes that keep a playback position
    };

    // A camera control changed, including a switch cleared by a gesture.
    export struct CameraSettingsChangedEvent : Event {};

    // A moving picture, drawn at a time into any bounds. See PathArt
    export class Scene : public EventComponent
    {
    public:
        virtual ~Scene() = default;
    public:
        // What the scene is called where it is offered to pick.
        [[nodiscard]] virtual std::wstring_view name() const = 0;
        // The scene's own figure, filling bounds, where it is offered to pick. See PathArt
        virtual void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const = 0;
        // The colors a readout over the scene is drawn in. See PathArt
        [[nodiscard]] virtual SceneReadoutColors readoutColors() const = 0;
        // How long one cycle lasts at speed 1.
        [[nodiscard]] virtual std::chrono::seconds cycleDuration() const { return k_cycle; }
        // The cycle and position at an elapsed time in seconds.
        [[nodiscard]] SceneTime timeAt(double seconds) const;
        // The workloads this scene supplies for graphics detection. See PathArt#scene-benchmark
        [[nodiscard]] virtual SceneBenchmark benchmark() const { return {}; }
        // Whether the fully detailed scene is available for timing. See PathArt#scene-benchmark
        [[nodiscard]] virtual bool benchmarkReady() const { return true; }
        // Readies what the scene keeps between frames for the params it is drawn with. See PathArt
        virtual void prepare(const SceneParams&) {}
        // The scene at a time, into bounds. See PathArt
        virtual void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) = 0;
        // Whether the scene draws differently in each look, so a choice of them is worth offering.
        [[nodiscard]] virtual bool offersLooks() const { return false; }
        // The look the scene is drawn in, where it offers looks. See PathArt#scenelook
        [[nodiscard]] SceneLook look() const { return m_look; }
        void setLook(SceneLook look) { m_look = look; }
        [[nodiscard]] virtual ThemeSet themes() const { return {}; }
        [[nodiscard]] bool offersThemes() const { return !themes().palettes.empty(); }
        // Prepares a possible preview without changing the displayed theme.
        virtual void prepareTheme(std::size_t) {}
        // Crossfades to a palette in themes(). See PathArt#scene-offersthemes
        virtual void setTheme(std::size_t) {}
        // Applies the palette and weather immediately for a still render.
        virtual void wearTheme(std::size_t) {}
        // Sets the particle and lightning overrides. See PathArt#scene-setweather
        virtual void setWeather(const SceneWeather&) {}
        // Moves a crossfade on between the timer's ticks, where the scene runs one.
        virtual void animationTick() {}
        // The choices the scene offers beside its look, none unless it states them. See PathArt
        [[nodiscard]] virtual std::span<const SceneChoice> choices() const { return {}; }
        // Draws the canvas button for a choice at the current scene time. See PathArt#scenechoice
        virtual void drawCanvasChoiceIcon(Graphics::Canvas& canvas, const FloatRect& bounds,
            std::size_t choiceIndex, std::size_t option, SceneTime) const
        {
            const auto offered = choices();
            if (choiceIndex < offered.size())
            {
                const auto icons = offered[choiceIndex].optionIcons;
                if (option < icons.size() && icons[option])
                    icons[option](canvas, bounds);
            }
        }
        // The option taken in a choice, both at their indices.
        [[nodiscard]] virtual std::size_t chosenOption(std::size_t) const { return 0; }
        // Takes an option in a choice, both at their indices.
        virtual void chooseOption(std::size_t, std::size_t) {}
        // The on-off settings the scene offers by name, none unless it states them. See PathArt
        [[nodiscard]] virtual std::span<const std::wstring_view> switches() const { return {}; }
        // The tooltip for the switch at this index, empty when the scene supplies none.
        [[nodiscard]] virtual std::wstring_view switchTooltip(std::size_t) const { return {}; }
        // Whether the host also offers this switch as a checkbox on the canvas. See PathArt#scene-switches
        [[nodiscard]] virtual bool showsSwitchOnCanvas(std::size_t) const { return false; }
        // Whether a switch, at its index, is on.
        [[nodiscard]] virtual bool isSwitchOn(std::size_t) const { return false; }
        // Turns a switch, at its index, on or off.
        virtual void setSwitch(std::size_t, bool) {}
        // The gestures the scene answers, as hints for the viewer, none unless it states them.
        [[nodiscard]] virtual std::span<const SceneGesture> gestures() const { return {}; }
        // Whether the scene answers a drag and the wheel by moving its view. See PathArt
        [[nodiscard]] virtual bool offersView() const { return false; }
        [[nodiscard]] virtual bool canResetCamera() const { return false; }
        // Restore the camera without restarting playback or changing the scene's appearance.
        virtual void resetCamera() {}
        // Whether the host continues a released drag. See PathArt#scene-usesviewinertia
        [[nodiscard]] virtual bool usesViewInertia() const { return true; }
        // Whether the host spreads each wheel notch across frames. See PathArt#scene-useswheeleasing
        [[nodiscard]] virtual bool usesWheelEasing() const { return usesViewInertia(); }
        // Whether a drag from the point, in the coordinates of bounds, moves the view. See PathArt
        [[nodiscard]] virtual bool dragMovesViewFrom(FloatPoint, const FloatRect&) const
        {
            return offersView();
        }
        // Moves the view by a drag across bounds, in the coordinates of bounds.
        virtual void dragView(FloatPoint, const FloatRect&) {}
        // Moves the view by wheel notches, counted as MouseWheelEvent counts them.
        virtual void scrollView(float) {}
        // The pointer is in the same coordinates as the bounds passed to draw().
        virtual void scrollViewAt(float notches, FloatPoint) { scrollView(notches); }
        // A press holds the view (true); letGoView or clickView ends the hold. See PathArt
        virtual void holdView(bool) {}
        // Lets go of the view at the pointer's speed, 0 where it stood still. See PathArt
        virtual void letGoView(FloatPoint, const FloatRect&) {}
        // Lets go of the view after a click, by default as a still let-go. See PathArt
        virtual void clickView(const FloatRect& bounds) { letGoView({ 0.0f, 0.0f }, bounds); }
        // A double click where a drag moves the view; answers whether it was taken. See PathArt
        [[nodiscard]] virtual bool doubleClickView(const FloatRect&) { return false; }
        [[nodiscard]] virtual bool offersPlaybackResume() const { return false; }
        [[nodiscard]] bool resumePlayback() const { return m_resumePlayback; }
        void setResumePlayback(bool enabled) { m_resumePlayback = enabled; }
        [[nodiscard]] double playbackSeconds() const { return m_playbackSeconds; }
        void setPlaybackSeconds(double seconds);
        void drawPlayback(Graphics::Canvas&, const FloatRect&, SceneTime);
        static Dom::Dt::Section playbackSchema();
        virtual void storePlayback(Dom::Section&) const;
        virtual void restorePlayback(const Dom::Section&);
        // Saves playback in this scene's named section when present. See PathArt
        void storePlaybackIn(Dom::Section& views) const;
        // Restores playback from this scene's named section when present. See PathArt
        void restorePlaybackFrom(const Dom::Section& views);
        // Writes the view as the viewer left it into its own section. See PathArt#scene-storeview
        virtual void storeView(Dom::Section&) const {}
        // Takes the view back from the scene's section, as storeView wrote it or as it starts.
        virtual void restoreView(const Dom::Section&) {}
    private:
        // The cycle a scene runs through unless it states its own.
        static constexpr std::chrono::seconds k_cycle{ 40 };
        bool m_resumePlayback{ true };
        double m_playbackSeconds{};
        SceneLook m_look{ SceneLook::Stylized };
    };
}
