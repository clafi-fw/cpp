export module ClaFi.PathArt.Controls.SceneOptions;

import ClaFi.PathArt.Scene;
import ClaFi.Controls.Stack;
import ClaFi.Core.Foundation;
import ClaFi.Core.TextEngine.Text;
import ClaFi.StdLib;

namespace ClaFi::PathArt::Controls
{
    // A temporary preview or a choice the user has accepted.
    export enum class SceneOptionEdit { Preview, Pick };

    export struct SceneOptionBindings
    {
        const std::size_t& selectedThemeIndex;
        const SceneWeather& weather;
        std::function<void(std::size_t, SceneOptionEdit)> setTheme;
        std::function<void(const SceneWeather&, SceneOptionEdit)> setWeather;
        std::function<void(std::size_t, SceneOptionEdit)> setLook;
        std::function<void(std::size_t, std::size_t)> chooseOption;
        std::function<void(std::size_t)> toggleSwitch;
        std::function<void()> viewChanged;
        std::function<SceneTime()> time;
    };

    // The controls a scene offers for its appearance and camera.
    export class SceneOptions : public ClaFi::Controls::StackPanel
    {
    public:
        SceneOptions(const CreateParams& params, Scene& scene, SceneOptionBindings bindings);
        [[nodiscard]] static bool available(const Scene&);
        // Reapply the selected values when a preview ends.
        void restoreSelectedOptions();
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
        std::size_t m_selectedLookIndex{};
        std::vector<std::function<void()>> m_restoreSelectionActions{};
    };
}
