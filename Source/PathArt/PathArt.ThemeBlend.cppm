export module ClaFi.PathArt.ThemeBlend;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.Themes;
import ClaFi.PathArt.Types;
import ClaFi.Core.System.Animation;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    // The theme a scene wears: the one picked, and the blend crossfading to it. See PathArt
    export class ThemeBlend
    {
    public:
        explicit ThemeBlend(ThemeSet themes = Themes::countryside);
        ThemeBlend(const ThemeBlend&) = delete;
        ThemeBlend& operator=(const ThemeBlend&) = delete;
    public:
        [[nodiscard]] ThemeSet themes() const { return m_themes; }
        [[nodiscard]] std::size_t pickedIndex() const { return m_pickedIndex; }
        // The theme picked, blend or no blend - what a caller taking colors or a name means.
        [[nodiscard]] const SceneTheme& picked() const { return m_themes.palettes[m_pickedIndex]; }
        // What the scene is drawn in, which between two picks is a blend of them.
        [[nodiscard]] const SceneTheme& worn() const { return m_worn; }
        // Moves on with every step of the blend, so a scene can tell what it kept has gone stale.
        [[nodiscard]] std::uint64_t wornVersion() const { return m_wornVersion; }
        // The palette's share of the current blend, for scenes that cache a layer per palette.
        [[nodiscard]] float paletteShare(std::size_t index) const;
        [[nodiscard]] float fadeProgress() const { return m_progress; }
        // Crossfades from the current blend to a palette in themes().
        void pick(std::size_t index);
        // Wears the theme at `index` at once, with no crossfade: what a render draws.
        void wear(std::size_t index);
        void setWeather(const SceneWeather&);
        // Gives another player the selected theme and weather at full strength.
        void copyAppearanceTo(ThemeBlend& target) const
        {
            target.m_weather = m_weather;
            target.wear(m_pickedIndex);
        }
        // Moves the crossfade on between the timer's ticks.
        void tick();
    private:
        void crossFadeTo(std::size_t index);
    private:
        ThemeSet m_themes;
        std::size_t m_pickedIndex{};
        // **Null until the constructor fades the first theme in** - see ThemeBlend::ThemeBlend.
        SceneTheme m_worn{};
        SceneTheme m_crossFadeStart{}; // what was worn when the crossfade began
        SceneTheme m_crossFadeTarget{};
        std::vector<float> m_startShares;
        float m_progress{ 1.0f };
        SceneWeather m_weather{};
        std::uint64_t m_wornVersion{ 0 };
        AnimationController m_animator{};
    };

    export class ThemedScene : public Scene
    {
    public:
        [[nodiscard]] ThemeSet themes() const override { return m_themes.themes(); }
        void setTheme(std::size_t index) override { m_themes.pick(index); }
        void wearTheme(std::size_t index) override { m_themes.wear(index); }
        void setWeather(const SceneWeather& weather) override { m_themes.setWeather(weather); }
        void animationTick() override { m_themes.tick(); }
    protected:
        explicit ThemedScene(ThemeSet themes = Themes::countryside);
    protected:
        ThemeBlend m_themes;
    };

    // The theme's active particle effect, or WeatherEffect::None.
    export [[nodiscard]] WeatherEffect activeWeatherEffect(const SceneTheme&);
    // The colors a readout over a scene is drawn in, where the scene wears this theme. See PathArt
    export [[nodiscard]] SceneReadoutColors readoutColorsOf(const SceneTheme&);
}
