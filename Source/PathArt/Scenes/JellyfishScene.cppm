export module ClaFi.PathArt.JellyfishScene;

import ClaFi.PathArt.Scene;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.PathArt.SceneLayer;
import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    export class JellyfishScene : public Scene
    {
    public:
        [[nodiscard]] std::wstring_view name() const override { return L"Jellyfish"; }
        void drawIcon(Graphics::Canvas&, const FloatRect& bounds) const override;
        [[nodiscard]] SceneReadoutColors readoutColors() const override;
        void prepare(const SceneParams&) override;
        void draw(Graphics::Canvas&, const FloatRect& bounds, SceneTime) override;
    private:
        static void drawBackdrop(const SceneFrame&);
    private:
        SceneLayer m_backdrop{ drawBackdrop };
    };
}
