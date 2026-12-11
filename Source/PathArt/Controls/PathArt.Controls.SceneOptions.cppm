export module ClaFi.PathArt.Controls.SceneOptions;

import ClaFi.PathArt.Scene;
import ClaFi.Controls.Stack;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.StdLib;

namespace ClaFi::PathArt::Controls
{
    export constexpr std::array<std::wstring_view, 8> k_weatherEffectNames{
        L"Theme default", L"None", L"Rain", L"Snow", L"Falling petals", L"Blowing dust",
        L"Fireflies", L"Falling leaves"
    };

    // A temporary preview or a choice the user has accepted.
    export enum class SceneOptionEdit { Preview, Pick };

    export struct SceneOptionBindings
    {
        const std::size_t& theme;
        const SceneWeather& weather;
        std::function<void(std::size_t, SceneOptionEdit)> setTheme;
        std::function<void(const SceneWeather&, SceneOptionEdit)> setWeather;
        std::function<void(std::size_t, SceneOptionEdit)> setLook;
        std::function<void(std::size_t, std::size_t)> choose;
        std::function<void(std::size_t)> toggle;
        std::function<void()> viewChanged;
        std::function<SceneTime()> time;
    };

    // The controls a scene offers for its appearance and camera.
    export class SceneOptions : public ClaFi::Controls::StackPanel
    {
    public:
        SceneOptions(const CreateParams&, Scene&, SceneOptionBindings);
        [[nodiscard]] static bool available(const Scene&);
        void restorePreview();
    private:
        void buildLooks();
        void buildThemes();
        void buildWeatherControls(StackPanel&);
        void buildChoices();
        void addSwitch(StackPanel& group, std::size_t index);
        void addLocalThemeOptions(std::size_t choiceIndex, StackPanel& group);
        [[nodiscard]] Text weatherEffectText(WeatherEffect) const;
        [[nodiscard]] Text lightningText(std::optional<bool> lightning) const;
    private:
        Scene& m_scene;
        SceneOptionBindings m_bindings;
        std::size_t m_pickedLook{};
        std::vector<std::function<void()>> m_restore{};
    };
}
