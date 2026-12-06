export module ClaFi.PathArt.SoftHoursScene;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    export class SoftHoursScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return L"Soft Hours"; }
        [[nodiscard]] SceneBenchmark benchmark() const override;
        void prepare(const SceneParams&) override;
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
    private:
        static void drawLandscape(const SceneFrame&);
        void drawBackdrop(const SceneFrame&, const SceneParams&);
    private:
        SceneLayer m_landscape{ drawLandscape };
        SceneParams m_preparedParams{};
        SceneParams m_imageParams{};
        std::uint64_t m_imageRevision{};
    };
}
