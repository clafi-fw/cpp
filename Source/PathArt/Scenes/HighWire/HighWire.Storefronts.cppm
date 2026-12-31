export module ClaFi.PathArt.HighWire.Storefronts;

import ClaFi.PathArt.HighWire.Avenue;
import ClaFi.PathArt.SceneHelpers;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::HighWire
{
    using namespace ::ClaFi::Graphics;

    export inline constexpr float k_shopWindowSill{ .02f };

    struct DisplayBay
    {
        float start;
        float end;
    };

    inline constexpr DisplayBay k_counterBay{ .05f, .36f };
    inline constexpr DisplayBay k_shelfBay{ .57f, .95f };

    export void forEachDisplayBay(const auto& visit)
    {
        visit(k_counterBay.start, k_counterBay.end);
        visit(k_shelfBay.start, k_shelfBay.end);
    }

    // The shop's trade determines its neon emblem.
    export enum class ShopKind
    {
        Coffee,
        Pets,
        IceCream,
        Glasses
    };

    export struct Shop
    {
        ShopKind kind;
        Color lacquer;
        Color windowLight;
        Color neon;

        [[nodiscard]] constexpr Color accentColor() const
        {
            return Color::between(windowLight, lacquer, .60f);
        }

        [[nodiscard]] constexpr Color joineryColor(const Color paint) const
        {
            return Color::between(paint, accentColor(), .37f);
        }
    };

    export inline constexpr CitySwatch k_petShopNeon{ 0xFF95D0B9 };
    export inline constexpr CitySwatch k_shopNeonAccent{ 0xFFFFCA7B };

    inline constexpr auto k_shops = cityThemeTable([]<HighWireTheme theme>() {
        constexpr CityColors colors = { theme };
        return std::array{
            Shop{ ShopKind::Coffee, colors(0xFF695538), colors(0xFFE1A299), colors(0xFFE8B870) },
            Shop{ ShopKind::Pets, colors(0xFF475F56), colors(k_petShopWindowLight), colors(k_petShopNeon) },
            Shop{ ShopKind::IceCream, colors(0xFF6F4D5B), colors(k_iceCreamWindowLight), colors(0xFFF6A4C8) },
            Shop{ ShopKind::Glasses, colors(0xFF4C5A6A), colors(k_opticianWindowLight), colors(0xFFA1C4E9) }
        };
    });

    export constexpr const Shop& shopPaint(const HighWireTheme theme, const int index)
    {
        const auto& shops = k_shops[static_cast<std::size_t>(theme)];
        return shops[index % shops.size()];
    }

    export constexpr Color shopWindowLight(const HighWireTheme theme, const Color light)
    {
        if (theme != HighWireTheme::Dawn && theme != HighWireTheme::Midday)
        {
            return light;
        }
        // Glass close to the sky's hue needs a brighter highlight to stand out through the haze.
        const auto& palette = cityPalette(theme);
        const bool isWarm = light.red > light.blue;
        return isWarm == (theme == HighWireTheme::Dawn)
            ? Color::between(light, palette.sunDisk, .40f)
            : Color::between(light, palette.skyBottom, .08f);
    }

    export constexpr Shop shopAt(const HighWireTheme theme, const int index)
    {
        Shop shop = shopPaint(theme, index);
        shop.windowLight = shopWindowLight(theme, shop.windowLight);
        return shop;
    }

    // The emblem hangs at the near end of each wall. Hours and arrows alternate at the far end.
    export enum class ShopSignKind
    {
        Emblem,
        Hours,
        DownArrow,
        Sale
    };

    export inline constexpr float k_saleSignTop{ -33 };
    export inline constexpr CitySwatch k_saleRimNeon{ 0xFF73E7C3, 0xFFADADAD, 0xFF82EB49 };

    export struct ShopSign
    {
        ShopSignKind kind;
        int side;
        float depth;
        FloatPoint center;
    };

    export NeonTubes shopNeonTubes(CityColors, const Shop&, const ShopSign&);

    export SolidColor shopSignMetal(const AtmosphericHaze&, Color emission, CitySwatch metal = 0xFF52454B);

    export void drawShopSignBacking(const SceneFrame& sign, const Shop&, const ShopSign& fixture,
        const SolidColor& enamel, const SolidColor& bracket);

    export void drawNeonShopSign(const Avenue&, const SceneFrame& frame, const Shop&, const ShopSign&);

    // Both layers of the facade leave the pavement visible up to the inner wall.
    export void addShopBase(PixelPath& path, const auto& atGround)
    {
        const FloatPoint nearJamb = atGround(k_shopDoorEnd);
        const FloatPoint farJamb = atGround(k_shopDoorStart);
        path.lineTo(atGround(1));
        path.lineTo(nearJamb);
        path.lineTo({ nearJamb.x, farJamb.y });
        path.lineTo(farJamb);
        path.lineTo(atGround(0));
    }

    export void addArchedWindow(PixelPath& path, const auto& point, const float left, const float right,
        const float sill, const float spring, const float crown)
    {
        constexpr float k_quarterEllipseControl{ .5523f };
        const float middle = std::midpoint(left, right);
        const float controlWidth = (middle - left) * k_quarterEllipseControl;
        const float controlHeight = std::lerp(spring, crown, k_quarterEllipseControl);
        path.moveTo(point(left, sill));
        path.lineTo(point(left, spring));
        path.cubicTo(point(left, controlHeight), point(middle - controlWidth, crown), point(middle, crown));
        path.cubicTo(point(middle + controlWidth, crown), point(right, controlHeight), point(right, spring));
        path.lineTo(point(right, sill));
        path.close();
    }

    export void drawDistantStorefront(const SceneFrame&, const FloatRect&, const Shop&, Color paint, const AtmosphericHaze&);

    export void drawCoffeeSteam(const Avenue&, const Building&, FloatPoint layerShift, float cycle);

    export void drawPuppyExpression(const Avenue&, const Building&, FloatPoint layerShift,
        Color streetPaint, float cycle, const RadialGradient& vignette);

    export void drawAvenueCanopy(const Avenue&, const SceneFrame& frame, const Building&,
        float ground, float story, const Shop&, Color paint);

    export void drawStorefront(const Avenue&, const SceneFrame& frame, const Building&,
        float ground, float story, const Shop&, Color streetPaint,
        Color endPaint, Color endGlass, bool hasEndStorefront, float archDrop = 0);
}
