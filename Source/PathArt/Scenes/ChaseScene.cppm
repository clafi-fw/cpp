export module ClaFi.PathArt.ChaseScene;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.ThemeBlend;
import ClaFi.PathArt.Types;
import ClaFi.Core.DomEngine_Dt;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    // A wolf chases a hare across a scrolling landscape, and keeps falling over. See PathArt
    export class ChaseScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return k_name; }
        [[nodiscard]] bool offersPlaybackResume() const override { return true; }
        [[nodiscard]] SceneBenchmark benchmark() const override;
        [[nodiscard]] std::chrono::seconds cycleDuration() const override { return k_cycle; }
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
        [[nodiscard]] bool offersThemes() const override { return true; }
        void setTheme(std::size_t index) override { m_themes.pick(index); }
        void wearTheme(std::size_t index) override { m_themes.wear(index); }
        void setWeather(const SceneWeather& weather) override { m_themes.setWeather(weather); }
        void animationTick() override { m_themes.tick(); }
        [[nodiscard]] static Dom::Dt::Section viewSchema();
    private:
        using TileDrawer = std::function<void(float tileLeft, float tileWidth)>;
    private:
        [[nodiscard]] static float travelAt(float cycleTime);
        // A period that the whole cycle's travel divides, near the one wanted. See PathArt
        [[nodiscard]] static float periodNear(float parallax, float wanted);
        // Every tile of a layer that lies within the frame. See PathArt
        static void forEachTile(const SceneFrame&, float parallax, float period, double journey,
            const TileDrawer&);
        // The clouds and the flocks crossing the sky, each at its own distance. See PathArt
        static void drawClouds(const SceneFrame&, const SceneTheme&, double journey,
            float seconds);
        static void drawSkyFlocks(const SceneFrame&, const SceneTheme&, double journey,
            float seconds);
        // The pale hills behind the meadow's, their crest wooded. See PathArt
        static void drawFoothills(const SceneFrame&, const SceneTheme&, double journey,
            float groundY);
        // The trees, coppices and hedges standing on the meadow's hills. See PathArt
        static void drawHillside(const SceneFrame&, const SceneTheme&, double journey,
            float groundY, float hillPeriod, float hillShift);
        // The sky with the theme's stars, sun, clouds and flocks, the mountains, the pale hills
        // beyond the meadow's, the trees and hedges on the meadow's hills, and the theme's
        // fireflies.
        static void drawBackdrop(const SceneFrame&, const SceneTheme&, float cycleTime,
            double journey, float groundY, float skySeconds);
        // One layer of the theme's weather, from the frame's top down to `bottom`. See PathArt
        static void drawWeatherLayer(const SceneFrame&, const SceneTheme&, float cycleTime,
            double journey, std::size_t layerIndex, float groundY, float bottom);
        static void drawGround(const SceneFrame&, const SceneTheme&, double journey, float groundY);
        static void drawFrontGrass(const SceneFrame&, const SceneTheme&, double journey);
        // The near edge's row, or the far edge's between its runs' own, evenly spaced. See PathArt
        static void drawVergeRow(const SceneFrame&, const SceneTheme&, SceneTime, float groundY,
            float closeness, bool nearEdge);
    private:
        static constexpr std::wstring_view k_name{ L"Chase" };
        // Three 20-second runs: two over obstacles, then the one into the branch.
        static constexpr std::chrono::seconds k_cycle{ 60 };
        ThemeBlend m_themes{}; // what the scene is drawn in
    };
}
