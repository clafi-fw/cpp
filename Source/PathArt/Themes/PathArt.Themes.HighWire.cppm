export module ClaFi.PathArt.Themes :HighWire;

import :VintageNoir;
import :ToxicWaste;
import ClaFi.PathArt.Types;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt::Themes::City
{
    // The theme picker, palettes and cached layers share this order.
    export enum class Theme
    {
        Sunset,
        IvoryNight,
        AmberNight,
        Dawn,
        Midday,
        Twilight,
        Snowfall,
        VintageNoir,
        ToxicWaste,
        MoonlitAvenue
    };

    // Each style pairs a material tint with the colors assigned to individual objects.
    export enum class MaterialStyle
    {
        Natural,
        Monochrome,
        Green
    };

    struct MaterialChannel
    {
        double gray{};
        double original{};
    };

    export struct Materials
    {
        MaterialChannel red{};
        MaterialChannel green{};
        MaterialChannel blue{};
        Color petShopWindowLight{};
        Color iceCreamWindowLight{};
        Color sideStreetCafeWindowLight{};
        Color opticianWindowLight{};
        Color cityShadow{};
        Color hoursNeon{};
        Color roofLightColor{};
        Color saleRimNeon{};
        Color headlightBeamColor{};
        Color tailLightColor{};
        Color brakeLightColor{};
        Color hairBun{};
        Color hair{};
        Color nightCable{};
        Color moonRim{};
        Color pedestrianStop{};
        Color trafficStop{};
        Color iceCreamLetters{};
        Color iceCreamCone{};
        Color iceCreamScoops{};
        Color petShopEmblem{};
        Color petShopLetters{};
        Color cafeEmblem{};
        Color cafeLetters{};
        Color opticianEmblem{};
        Color opticianLetters{};
        Color neonCore{};
        Color saleLetters{};
        Color cherry{};
        Color trainTailLight{};
        Color crosswalkPaint{ tint(0xFFD4CCBE) };
        Color unlitSteel{ tint(0xFF0B0D18) };
        Color vehicleHighlight{ tint(0xFFB4C9D1) };

        [[nodiscard]] constexpr Color tint(Color original) const;
    };

    constexpr Color Materials::tint(const Color original) const
    {
        const double gray = .299 * original.red + .587 * original.green + .114 * original.blue;
        const auto channel = [gray](const MaterialChannel weights, const ColorByte value) {
            const double level = weights.gray * gray + weights.original * value;
            return static_cast<ColorByte>(std::min(255.0, level + .5));
        };
        return {
            channel(red, original.red),
            channel(green, original.green),
            channel(blue, original.blue),
            original.alpha
        };
    }

    inline constexpr Materials k_natural{
        .red = { 0, 1 },
        .green = { 0, 1 },
        .blue = { 0, 1 },
        .petShopWindowLight = 0xFFABCDBF,
        .iceCreamWindowLight = 0xFFE6B4C8,
        .sideStreetCafeWindowLight = 0xFF64E9D1,
        .opticianWindowLight = 0xFFB1C6DF,
        .cityShadow = 0xFF1D192A,
        .hoursNeon = 0xFFFF536D,
        .roofLightColor = 0xFFFF2B28,
        .saleRimNeon = 0xFF73E7C3,
        .headlightBeamColor = 0xFFFFF8E5,
        .tailLightColor = 0xFFD52B28,
        .brakeLightColor = 0xFFFF503B,
        .hairBun = 0xFF44313A,
        .hair = 0xFF382C35,
        .nightCable = 0xFF11162D,
        .moonRim = 0xFFB5E2FF,
        .pedestrianStop = 0xFFF56853,
        .trafficStop = 0xFFFF5543,
        .iceCreamLetters = 0xFF60FFD0,
        .iceCreamCone = 0xFFFFC578,
        .iceCreamScoops = 0xFFFF79AA,
        .petShopEmblem = 0xFF76F5C7,
        .petShopLetters = 0xFFC164FF,
        .cafeEmblem = 0xFFFFB574,
        .cafeLetters = 0xFFFF8B75,
        .opticianEmblem = 0xFFFFC578,
        .opticianLetters = 0xFFFF799F,
        .neonCore = 0xFFFFF4DC,
        .saleLetters = 0xFFFF537E,
        .cherry = 0xFFFB0B27,
        .trainTailLight = 0xFFFF4631
    };

    inline constexpr Materials k_monochrome{
        .red = { 1, 0 },
        .green = { 1, 0 },
        .blue = { 1, 0 },
        .petShopWindowLight = 0xFFCBCBCB,
        .iceCreamWindowLight = 0xFFB9B9B9,
        .sideStreetCafeWindowLight = 0xFFDCDCDC,
        .opticianWindowLight = 0xFFAAAAAA,
        .cityShadow = 0xFF111111,
        .hoursNeon = 0xFFB4B4B4,
        .roofLightColor = 0xFFCC141B,
        .saleRimNeon = 0xFFADADAD,
        .headlightBeamColor = 0xFFFAFAFA,
        .tailLightColor = 0xFFB30F12,
        .brakeLightColor = 0xFFEE3033,
        .hairBun = 0xFF1F1F1F,
        .hair = 0xFF141414,
        .nightCable = 0xFF0B0B0B,
        .moonRim = 0xFFF9F9F9,
        .pedestrianStop = 0xFFB6141A,
        .trafficStop = 0xFFD51518,
        .iceCreamLetters = 0xFFCDCDCD,
        .iceCreamCone = 0xFFDDDDDD,
        .iceCreamScoops = 0xFFE5E5E5,
        .petShopEmblem = 0xFFDDDDDD,
        .petShopLetters = 0xFFACACAC,
        .cafeEmblem = 0xFFEEEEEE,
        .cafeLetters = 0xFFDADADA,
        .opticianEmblem = 0xFFDDDDDD,
        .opticianLetters = 0xFFCCCCCC,
        .neonCore = 0xFFFFFFFF,
        .saleLetters = 0xFFDEDEDE,
        .cherry = 0xFFDC0C1C,
        .trainTailLight = 0xFFEE3033
    };

    inline constexpr Materials k_green{
        .red = { .51, .33 },
        .green = { .85, .31 },
        .blue = { .37, .40 },
        .petShopWindowLight = 0xFF85C689,
        .iceCreamWindowLight = 0xFFC7D568,
        .sideStreetCafeWindowLight = 0xFF62F7C2,
        .opticianWindowLight = 0xFF97D6A9,
        .cityShadow = 0xFF07120F,
        .hoursNeon = 0xFFFFAE38,
        .roofLightColor = 0xFFFF6420,
        .saleRimNeon = 0xFF82EB49,
        .headlightBeamColor = 0xFFF4FFD5,
        .tailLightColor = 0xFFFF4C22,
        .brakeLightColor = 0xFFFF7829,
        .hairBun = 0xFF19231A,
        .hair = 0xFF101712,
        .nightCable = 0xFF020B07,
        .moonRim = 0xFFC7FF81,
        .pedestrianStop = 0xFFF56B27,
        .trafficStop = 0xFFFF5318,
        .iceCreamLetters = 0xFF6FFFC5,
        .iceCreamCone = 0xFFB3FF44,
        .iceCreamScoops = 0xFFE7FF52,
        .petShopEmblem = 0xFFB3FF44,
        .petShopLetters = 0xFF5DFBAB,
        .cafeEmblem = 0xFFE8FF74,
        .cafeLetters = 0xFFBDFF43,
        .opticianEmblem = 0xFFB3FF44,
        .opticianLetters = 0xFFA8FF54,
        .neonCore = 0xFFF7FFBD,
        .saleLetters = 0xFFFFAB39,
        .cherry = 0xFF7F4C2F,
        .trainTailLight = 0xFF937E41
    };

    export inline constexpr std::array k_materials{ k_natural, k_monochrome, k_green };
    static_assert(k_materials.size() == static_cast<std::size_t>(MaterialStyle::Green) + 1);

    // Round down once per channel so the same light gives every surface the same tint.
    struct AmbientChannel
    {
        int red{};
        int green{};
        int blue{};
        int divisor{ 1 };
        int offset{};

        [[nodiscard]] constexpr ColorByte apply(Color) const;
    };

    constexpr ColorByte AmbientChannel::apply(const Color color) const
    {
        const int sum = red * color.red + green * color.green + blue * color.blue;
        return static_cast<ColorByte>(std::clamp(offset + sum / divisor, 0, 255));
    }

    export struct AmbientLight
    {
        AmbientChannel red{ 1, 0, 0 };
        AmbientChannel green{ 0, 1, 0 };
        AmbientChannel blue{ 0, 0, 1 };

        [[nodiscard]] constexpr Color apply(Color) const;
    };

    constexpr Color AmbientLight::apply(const Color color) const
    {
        return {
            red.apply(color),
            green.apply(color),
            blue.apply(color),
            color.alpha
        };
    }

    export struct Sky
    {
        Color upper{};
        Color lower{};
        Color horizon{};
        Color base{};
        Color stoneLight{};
        Color cloudShade{};
    };

    export struct Windows
    {
        Color warm{};
        Color pale{};
        std::array<Color, 5> tints{};
    };

    export struct Dress
    {
        Color bodice{};
        Color waist{};
        Color skirt{};
        Color hem{};
        Color upperPleat{};
        Color middlePleat{};
        Color lowerPleat{};
        Color lining{};
    };

    export struct Skin
    {
        Color legs{};
        Color arms{};
        Color face{};
    };

    export struct IconShape
    {
        FloatPoint center{};
        float radiusX{};
        float radiusY{};
        Color color{};
    };

    export using IconSky = std::array<IconShape, 6>;

    constexpr IconSky moonIcon(const Color moon, const Materials& materials)
    {
        const Color star = materials.tint(0xFFDCE7FC);
        return { {
            { { 6, -7 }, 4.5f, 4.5f, moon },
            { { 4.8f, -7.7f }, 1.4f, 1.4f, materials.tint(0xFFD8CBB4) },
            { { -13, -9 }, .75f, .75f, star },
            { { -7, -5 }, .75f, .75f, star },
            { { -2, -12 }, .75f, .75f, star },
            { { 14, -2 }, .75f, .75f, star }
        } };
    }

    constexpr IconSky k_snowIcon{ {
        { { -13, -9 }, 1.65f, 1.65f, 0xFFFFFFFF },
        { { -5, -4 }, 1.65f, 1.65f, 0xFFFFFFFF },
        { { 1, -11 }, 1.65f, 1.65f, 0xFFFFFFFF },
        { { 5, -2 }, 1.65f, 1.65f, 0xFFFFFFFF },
        { { 12, -8 }, 1.65f, 1.65f, 0xFFFFFFFF }
    } };

    export inline constexpr float k_moonHaloRadius{ 132 };

    export struct StreetLighting
    {
        AmbientLight roadTint{};
        Color lanePaint{};
        Color centerPaint{};
        Color asphaltLight{};
        Color sidewalkLight{};
        Color gantryShadow{};
        Color gantrySteel{};
        Color gantryRim{};
        float laneLightShare{};
        float crossingLightShare{};
        float stainOpacity{};
        float fleckOpacity{};
        float crackRimOpacity{};
        float crackOpacity{};
        float lampExposure{};
        float trimShare{};
    };

    export struct VehicleLighting
    {
        Color cloudTop{};
        Color cloudMiddle{};
        Color cloudBottom{};
        Color wisp{};
        Color busCabin{};
        float lowBeam{};
        float paintShare{};
        float exposure{};
    };

    export struct WalkerLighting
    {
        Color cable{};
        Color rim{};
        float exposure{};
        float crossingExposure{};
        float hairAndDressShade{};
        float hemPeak{};
        float eyeLight{};
    };

    export struct Lighting
    {
        std::array<Graphics::GradientStop, 6> skyGradient{};
        Color windowSky{};
        Color windowHorizon{};
        float haloRadius{};
        float artificialLightScale{ 1 };
        AmbientLight storefrontTint{};
        AmbientLight signTint{};
        StreetLighting street{};
        VehicleLighting vehicle{};
        WalkerLighting walker{};
    };

    constexpr Lighting daylight(const SceneTheme& scene, const Sky& sky, const Materials& materials)
    {
        return {
            .skyGradient = { {
                { 0, scene.skyTop }, { .19f, sky.upper }, { .405f, scene.skyBottom },
                { .55f, sky.lower }, { .70f, sky.horizon }, { 1, sky.base }
            } },
            .windowSky = scene.skyBottom,
            .windowHorizon = sky.lower,
            .haloRadius = 205,
            .street = {
                .lanePaint = materials.crosswalkPaint,
                .centerPaint = materials.tint(0xFFD7BD6A),
                .asphaltLight = materials.tint(0xFFEBDEC6),
                .sidewalkLight = materials.tint(0xFFFFE6BC),
                .gantryShadow = materials.unlitSteel,
                .gantrySteel = materials.tint(0xFF544B50),
                .gantryRim = materials.tint(0xFF827270),
                .stainOpacity = .20f,
                .fleckOpacity = .037f,
                .crackRimOpacity = .045f,
                .crackOpacity = .52f,
                .lampExposure = .76f,
                .trimShare = .30f
            },
            .vehicle = {
                .cloudTop = 0x65FFE5AD,
                .cloudMiddle = 0x5CECAD85,
                .cloudBottom = 0x4983526C,
                .wisp = 0x39FFC18E,
                .busCabin = materials.vehicleHighlight,
                .lowBeam = .23f,
                .paintShare = .40f,
                .exposure = 1
            },
            .walker = {
                .cable = 0xFF544044,
                .rim = scene.sunDisk,
                .exposure = .665f,
                .crossingExposure = .30f,
                .hairAndDressShade = .25f,
                .hemPeak = 1
            }
        };
    }

    constexpr Lighting moonlight(const SceneTheme& scene, const Sky& sky, const Materials& materials)
    {
        return {
            .skyGradient = { {
                { 0, scene.skyTop }, { .15f, scene.skyTop }, { .32f, sky.upper },
                { .50f, sky.lower }, { .65f, sky.horizon }, { 1, sky.base }
            } },
            .windowSky = sky.lower,
            .windowHorizon = sky.horizon,
            .haloRadius = k_moonHaloRadius,
            .street = {
                .lanePaint = materials.tint(0xFF8493A8),
                .centerPaint = materials.tint(0xFFB8A052),
                .asphaltLight = materials.tint(0xFFB7C7E4),
                .sidewalkLight = materials.tint(0xFFBCCFED),
                .gantryShadow = materials.tint(0xFF171927),
                .gantrySteel = materials.tint(0xFF171927),
                .gantryRim = materials.tint(0xFF252A39),
                .laneLightShare = .34f,
                .crossingLightShare = .45f,
                .stainOpacity = .40f,
                .fleckOpacity = .056f,
                .crackRimOpacity = .075f,
                .crackOpacity = .76f,
                .lampExposure = 1.05f,
                .trimShare = .52f
            },
            .vehicle = {
                .cloudTop = materials.tint(0x5FB9D7FD),
                .cloudMiddle = materials.tint(0x597D98C9),
                .cloudBottom = materials.tint(0x3F3C5088),
                .wisp = materials.tint(0x2E7D9ED7),
                .busCabin = materials.tint(0xFFE2AC74),
                .lowBeam = .40f,
                .paintShare = 1,
                .exposure = .68f
            },
            .walker = {
                .cable = materials.nightCable,
                .rim = materials.moonRim,
                .exposure = -.30f,
                .crossingExposure = -.50f,
                .hemPeak = .20f,
                .eyeLight = 1
            }
        };
    }

    export struct Palette
    {
        SceneTheme scene{};
        Sky sky{};
        MaterialStyle materialStyle{};
        AmbientLight ambient{};
        Color streetAir{ ambient.apply(materials().tint(0xFFB78773)) };
        float halfContrastDistance{ 7.5f };
        float wallLightOpacity{ .36f };
        Color shopSignEnamel{ materials().tint(0xFF352D39) };
        Windows windows{};
        Dress dress{};
        Skin skin{};
        Color readoutField{};
        Color readoutSeries{};
        Color readoutInk{};
        float diskHeight{ .465f };
        IconSky icon{ scene.hasStars > 0 ? moonIcon(scene.sunDisk, materials())
            : IconSky{ { { { 0, 4 }, 8, 8, scene.sunDisk } } } };
        Lighting lighting{ scene.hasStars > 0 ? moonlight(scene, sky, materials())
            : daylight(scene, sky, materials()) };

        [[nodiscard]] constexpr const Materials& materials() const;
    };

    constexpr const Materials& Palette::materials() const
    {
        return k_materials[static_cast<std::size_t>(materialStyle)];
    }

    constexpr std::array<Color, 5> k_roomTints{ 0xFF8F502E, 0xFF8F6A3F, 0xFF8F7B57, 0xFF8F8776, 0xFF6F7D8F };
    constexpr Skin k_daySkin{ 0xFF966754, 0xFF7B554F, 0xFF744F49 };
    constexpr Skin k_nightSkin{ 0xFFAA8582, 0xFFAA8787, 0xFFA38386 };
    constexpr Dress k_nightDress{
        0xFF483D58, 0xFF826D98, 0xEAB19DC9, 0xD3DFD2E8,
        0x193C3953, 0x56574B70, 0x78695B82, 0xFF5C4E70
    };

    constexpr Palette sunset()
    {
        const SceneTheme palette = {
            .name = L"Sunset",
            .skyTop = 0xFF805651,
            .skyBottom = 0xFFFFBF5E,
            .sunDisk = 0xFFFFE6A3,
            .sunGlow = 0x39FFFADE,
            .cloud = 0x68FFE7B3,
            .asphaltFar = 0xFFBC7341,
            .asphaltNear = 0xFF0E0E18,
            .petal1 = 0xFFFFDBE5,
            .petal2 = 0xFFEC87AB
        };
        Palette result = {
            .scene = palette,
            .sky = { 0xFFE4945E, 0xFFFF9D40, 0xFFF07830, 0xFF5C3A39, 0xFFFFCD75, 0x32A96550 },
            .ambient = { { 6, 0, 0, 8 }, { 0, 5, 0, 8 }, { 1, 0, 3, 8 } },
            .streetAir = 0xFFAF6536,
            .halfContrastDistance = 11.0f,
            .wallLightOpacity = .52f,
            .shopSignEnamel = 0xFF191213,
            .windows = { 0xFFE6B07F, 0xFFE6B07F, k_roomTints },
            .dress = {
                0xFF4D353A, 0xFF80503F, 0xEABA6B45, 0xB9D58252,
                0x19644340, 0x5669423B, 0x786E443B, 0xFF75483D
            },
            .skin = k_daySkin,
            .readoutField = 0xFFE6B7A5,
            .readoutSeries = 0xFF533B50,
            .readoutInk = 0xFF312630
        };
        result.lighting.artificialLightScale = .45f;
        result.lighting.storefrontTint = { { 8, 10, 2, 16 }, { 2, 12, 1, 16 }, { 0, 1, 10, 16 } };
        result.lighting.signTint = { { 11, 10, 1, 16 }, { 2, 12, 1, 16 }, { 0, 2, 8, 16 } };
        result.lighting.street.roadTint = { { 15, 3, 1, 16 }, { 1, 14, 0, 16 }, { 0, 1, 8, 16 } };
        result.lighting.street.gantryShadow = 0xFF100C0B;
        result.lighting.street.gantrySteel = 0xFF271D19;
        result.lighting.street.gantryRim = 0xFF3A2A24;
        result.lighting.walker.cable = 0xFF0D0908;
        result.lighting.walker.exposure = -.22f;
        result.lighting.walker.crossingExposure = -.44f;
        return result;
    }

    constexpr Palette cityNight(const std::wstring_view name, const Windows& windows, const Color series)
    {
        const SceneTheme palette = {
            .name = name,
            .skyTop = 0xFF080D21,
            .skyBottom = 0xFF536589,
            .sunDisk = 0xFFF4F6F1,
            .sunGlow = 0x3DD0E6FF,
            .cloud = 0x388998BC,
            .asphaltFar = 0xFFA98673,
            .asphaltNear = 0xFF0E0E18,
            .petal1 = 0xFFFFDCEC,
            .petal2 = 0xFFFFA1C9,
            .hasStars = 1.0f
        };
        return {
            .scene = palette,
            .sky = { 0xFF122044, 0xFF293F69, palette.skyBottom, 0xFF1E2841, 0xFF8FBBEC, 0x201A2444 },
            .ambient = { { 1, 0, 1, 7 }, { 0, 3, 1, 9 }, { 1, 0, 4, 7 } },
            .halfContrastDistance = 8.75f,
            .windows = windows,
            .dress = k_nightDress,
            .skin = k_nightSkin,
            .readoutField = 0xFF243552,
            .readoutSeries = series,
            .readoutInk = 0xFFE6EEFC
        };
    }

    constexpr Palette dawn()
    {
        const SceneTheme palette = {
            .name = L"Dawn",
            .skyTop = 0xFF484071,
            .skyBottom = 0xFFD98498,
            .sunDisk = 0xFFFFFBE8,
            .sunGlow = 0x33FFE6CB,
            .cloud = 0x67FFF5E8,
            .asphaltFar = 0xFF765F52,
            .asphaltNear = 0xFF03030A,
            .petal1 = 0xFFFFE8EF,
            .petal2 = 0xFFF47599,
            .hasPetals = 1.0f
        };
        return {
            .scene = palette,
            .sky = { 0xFF916CA5, 0xFFF6B08E, 0xFFD88E8F, 0xFF7D5D80, 0xFFFBD2B4, 0x37BF7FA1 },
            .ambient = { { 6, 0, 1, 8, 5 }, { 0, 5, 1, 8, 3 }, { 2, 0, 5, 8, 14 } },
            .streetAir = 0xFFBE7C88,
            .halfContrastDistance = 11.0f,
            .wallLightOpacity = .41f,
            .windows = { 0xFFEDA2A5, 0xFFFFDCAE, k_roomTints },
            .dress = {
                0xFF50243E, 0xFF8F3A62, 0xEAC05D80, 0xD3ED879E,
                0x19542D46, 0x5661354D, 0x7878314A, 0xFF74304B
            },
            .skin = k_daySkin,
            .readoutField = 0xFFFAD1D1,
            .readoutSeries = 0xFF803B61,
            .readoutInk = 0xFF352039
        };
    }

    constexpr Palette midday()
    {
        const SceneTheme palette = {
            .name = L"Midday",
            .skyTop = 0xFF0B4689,
            .skyBottom = 0xFF4FB3DF,
            .sunDisk = 0xFFFFFFFF,
            .sunGlow = 0x47FFFCEB,
            .cloud = 0xA8FFFFFF,
            .asphaltFar = 0xFF765F52,
            .asphaltNear = 0xFF03030A,
            .petal1 = 0xFFFFC2DD,
            .petal2 = 0xFFE8739D
        };
        return {
            .scene = palette,
            .sky = { 0xFF167FC0, 0xFF9CDBED, 0xFFF4E7C6, 0xFF657D96, 0xFFFFFCD9, 0x42CBEAFF },
            .ambient = { { 6, 1, 0, 8, 2 }, { 1, 6, 0, 8, 10 }, { 2, 0, 4, 7, 19 } },
            .streetAir = 0xFF489DC6,
            .halfContrastDistance = 11.5f,
            .wallLightOpacity = .42f,
            .windows = { 0xFFFFD3A1, 0xFFFFF2D2, k_roomTints },
            .dress = {
                0xFF172E51, 0xFF175880, 0xEA127B96, 0xD337A0AA,
                0x19131D40, 0x56133356, 0x78123857, 0xFF114465
            },
            .skin = k_daySkin,
            .readoutField = 0xFFB0E8F4,
            .readoutSeries = 0xFF175880,
            .readoutInk = 0xFF132D49,
            .diskHeight = .34f,
            .icon = { {
                { { -2, -7 }, 5, 5, palette.sunDisk },
                { { 8, -4 }, 7, 1.5f, 0xDFFFFFFF }
            } }
        };
    }

    constexpr Palette twilight()
    {
        const SceneTheme palette = {
            .name = L"Twilight",
            .skyTop = 0xFF1A1833,
            .skyBottom = 0xFFD18479,
            .sunDisk = 0xFFEFE1CE,
            .sunGlow = 0x3AF3E6EB,
            .cloud = 0x56E0ADC2,
            .asphaltFar = 0xFFA98673,
            .asphaltNear = 0xFF0E0E18,
            .petal1 = 0xFFFFDCED,
            .petal2 = 0xFFFF91CC,
            .hasStars = 1.0f
        };
        constexpr Color k_upperSky{ 0xFF40355E };
        return {
            .scene = palette,
            .sky = { k_upperSky, 0xFF825474, palette.skyBottom, 0xFF4E3D60, 0xFFE2C1C3, 0x35393461 },
            .ambient = { { 5, 1, 2, 16, 6 }, { 1, 4, 2, 16, 5 }, { 3, 2, 7, 16, 12 } },
            .streetAir = Color::between(k_upperSky, 0xFF946C82, .75f),
            .windows = { 0xFFFF8FA2, 0xFFFFDC9B, k_roomTints },
            .dress = {
                0xFF703572, 0xFFB05D73, 0xEAE7957D, 0xE6FFDA9D,
                0x1967386A, 0x56A55661, 0x78BA6962, 0xFF863F5E
            },
            .skin = { 0xFFF9C49C, 0xFFFFD1AD, 0xFFF0B596 },
            .readoutField = 0xFF442754,
            .readoutSeries = 0xFFFFBCAC,
            .readoutInk = 0xFFFFF0DE
        };
    }

    constexpr Palette snowfall()
    {
        const SceneTheme palette = {
            .name = L"Snowfall",
            .skyTop = 0xFF2C4261,
            .skyBottom = 0xFF83A9C6,
            .sunDisk = 0xFFEFF7FF,
            .sunGlow = 0x24EFF7FF,
            .cloud = 0x79F0F9FF,
            .asphaltFar = 0xFFA98673,
            .asphaltNear = 0xFF0E0E18,
            .petal1 = 0xFFFFC7D9,
            .petal2 = 0xFFDA6A98,
            .hasSnow = 1.0f
        };
        return {
            .scene = palette,
            .sky = { 0xFF48698F, 0xFFB9D2E0, 0xFFB0C7D3, 0xFF61748D, 0xBEE8F8FF, 0x3891A6C3 },
            .ambient = { { 2, 0, 3, 8, 5 }, { 1, 4, 1, 8, 15 }, { 3, 0, 3, 8, 31 } },
            .streetAir = 0xFF7C99B5,
            .halfContrastDistance = 9.5f,
            .wallLightOpacity = .41f,
            .windows = { 0xFFD38449, 0xFFFFCC7A, k_roomTints },
            .dress = {
                0xFF401F37, 0xFF821938, 0xEAAF2544, 0xD3DD4658,
                0x19501B30, 0x5666162E, 0x78771931, 0xFF66142B
            },
            .skin = k_daySkin,
            .readoutField = 0xFFC9DFEB,
            .readoutSeries = 0xFF445B7B,
            .readoutInk = 0xFF1E2A3F,
            .icon = k_snowIcon
        };
    }

    constexpr Palette vintageNoir()
    {
        SceneTheme palette = VintageNoir{};
        palette.skyTop = 0xFF0D0D0D;
        palette.skyBottom = 0xFF777777;
        palette.sunDisk = 0xFFF9F9F9;
        palette.sunGlow = 0x3DF1F1F1;
        palette.cloud = 0x46A6A6A6;
        palette.asphaltFar = 0xFF8E8E8E;
        palette.asphaltNear = 0xFF0F0F0F;
        palette.hasStars = 1.0f;
        return {
            .scene = palette,
            .sky = { 0xFF232323, 0xFF4A4A4A, palette.skyBottom, 0xFF303030, 0xFFBFBFBF, 0x2F181818 },
            .materialStyle = MaterialStyle::Monochrome,
            .ambient = { { 40, 0, 0, 100 }, { 0, 40, 0, 100 }, { 0, 0, 40, 100 } },
            .windows = { 0xFFBABABA, 0xFFF8F8F8, { 0xFF565656, 0xFF6E6E6E, 0xFF7E7E7E, 0xFF8A8A8A, 0xFF616161 } },
            .dress = {
                0xFF42040B, 0xFF850610, 0xF5AE101D, 0xE2E22C32,
                0x1931080D, 0x56570008, 0x7860000C, 0xFF51010A
            },
            .skin = { 0xFFABABAB, 0xFFA0A0A0, 0xFFC1C1C1 },
            .readoutField = 0xFF232323,
            .readoutSeries = 0xFFFF7777,
            .readoutInk = 0xFFF9F9F9
        };
    }

    constexpr Palette toxicWaste()
    {
        SceneTheme palette = ToxicWaste{};
        palette.skyTop = 0xFF020E0B;
        palette.skyBottom = 0xFF54833B;
        palette.sunGlow = 0x42B5F489;
        palette.cloud = 0x4978A94F;
        palette.asphaltFar = 0xFF80A263;
        palette.asphaltNear = 0xFF0C110F;
        palette.hasStars = 1.0f;
        return {
            .scene = palette,
            .sky = { 0xFF092C20, 0xFF20502C, palette.skyBottom, 0xFF142C24, 0xFF88C056, 0x36051E10 },
            .materialStyle = MaterialStyle::Green,
            .ambient = { { 25, 0, 0, 100 }, { 0, 40, 0, 100 }, { 0, 0, 42, 100 } },
            .windows = { 0xFF84EC38, 0xFFE9FF93, { 0xFF297042, 0xFF588121, 0xFF758F28, 0xFF8A8F64, 0xFF44896A } },
            .dress = {
                0xFF491814, 0xFFB3380D, 0xF4FF7410, 0xE7FFCD36,
                0x193E1108, 0x56892F08, 0x78BA3B00, 0xFF973408
            },
            .skin = { 0xFFA59569, 0xFFA69470, 0xFFB7A378 },
            .readoutField = 0xFF092C20,
            .readoutSeries = 0xFFB4FF64,
            .readoutInk = 0xFFE7FFCC
        };
    }

    constexpr Palette moonlitAvenue()
    {
        const SceneTheme palette = {
            .name = L"Moonlit Avenue",
            .skyTop = 0xFF061019,
            .skyBottom = 0xFF51616C,
            .sunDisk = 0xFFF3F8F6,
            .sunGlow = 0x53F3F9FC,
            .cloud = 0x0B9AB3C1,
            .asphaltFar = 0xFFF9E0D3,
            .asphaltNear = 0xFF89726B,
            .petal1 = 0xFFFFDFCB,
            .petal2 = 0xFFEF9792,
            .hasStars = 1.0f
        };
        return {
            .scene = palette,
            .sky = { 0xFF101D2D, 0xFF293A4A, palette.skyBottom, 0xFF242C37, 0xFF708AA8, 0x080E1D2D },
            .ambient = { { 2, 1, 1, 20 }, { 1, 3, 1, 17 }, { 1, 1, 3, 13 } },
            .streetAir = 0xFF233444,
            .windows = { 0xFFEC8B70, 0xFFFFDCBE, { 0xFFB75635, 0xFFAA582F, 0xFFB5723E, 0xFFB99968, 0xFF984A47 } },
            .dress = k_nightDress,
            .skin = k_nightSkin,
            .readoutField = 0xFF162431,
            .readoutSeries = 0xFFFFB681,
            .readoutInk = 0xFFE6EEEF
        };
    }

    constexpr Windows k_amberWindows{
        0xFFF0AE73, 0xFFFFE3AD, { 0xFF9A482A, 0xFF9A5C2F, 0xFF9A733C, 0xFF9A865E, 0xFF9A5151 }
    };

    export inline constexpr std::array k_palettes{
        sunset(),
        cityNight(L"Ivory Night", { 0xFFF0AE73, 0xFFFFE3AD, k_roomTints }, 0xFFB4CFF1),
        cityNight(L"Amber Night", k_amberWindows, 0xFFFFBF64),
        dawn(),
        midday(),
        twilight(),
        snowfall(),
        vintageNoir(),
        toxicWaste(),
        moonlitAvenue()
    };

    static_assert(k_palettes.size() == static_cast<std::size_t>(Theme::MoonlitAvenue) + 1);

    export inline constexpr Theme k_sceneIconTheme{ Theme::Sunset };
    export inline constexpr Theme k_defaultTheme{ Theme::MoonlitAvenue };
}
