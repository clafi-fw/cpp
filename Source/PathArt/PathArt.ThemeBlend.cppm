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
        ThemeBlend();
        ThemeBlend(const ThemeBlend&) = delete;
        ThemeBlend& operator=(const ThemeBlend&) = delete;
    public:
        [[nodiscard]] std::size_t pickedIndex() const { return m_pickedIndex; } // in allThemes
        // The theme picked, blend or no blend - what a caller taking colors or a name means.
        [[nodiscard]] const SceneTheme& picked() const { return Themes::allThemes[m_pickedIndex]; }
        // What the scene is drawn in, which between two picks is a blend of them.
        [[nodiscard]] const SceneTheme& worn() const { return m_worn; }
        // Moves on with every step of the blend, so a scene can tell what it kept has gone stale.
        [[nodiscard]] std::uint64_t wornVersion() const { return m_wornVersion; }
        // Crossfades from what is worn to the theme at `index` of Themes::allThemes.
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
        void crossFadeToPicked();
    private:
        std::size_t m_pickedIndex{ 0 };
        // **Null until the constructor fades the first theme in** - see ThemeBlend::ThemeBlend.
        SceneTheme m_worn{};
        SceneTheme m_crossFadeStart{}; // what was worn when the crossfade began
        SceneTheme m_crossFadeTarget{};
        SceneWeather m_weather{};
        std::uint64_t m_wornVersion{ 0 };
        AnimationController m_animator{};
    };

    // The theme's active particle effect, or WeatherEffect::None.
    export [[nodiscard]] WeatherEffect activeWeatherEffect(const SceneTheme&);
    // The colors a readout over a scene is drawn in, where the scene wears this theme. See PathArt
    export [[nodiscard]] SceneReadoutColors readoutColorsOf(const SceneTheme&);
}
