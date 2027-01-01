export module ClaFi.PathArt.Themes;

export import :FreshMorning;
export import :CherryBlossom;
export import :HighNoon;
export import :SummerSunset;
export import :PaperSketch;
export import :GoldenHour;
export import :SaharaHeat;
export import :WarmAutumn;
export import :WinterFrost;
export import :ArcticDawn;
export import :VintageNoir;
export import :ToxicWaste;
export import :Steampunk;
export import :NeonMetropolis;
export import :UnderwaterRealm;
export import :LunarEclipse;
export import :Twilight;
export import :WinterNight;
export import :MidnightFantasy;
export import :Midnight;
export import :CalmNight;

export import :PastelDream;
export import :NeonJungle;
export import :DesertDusk;

import ClaFi.PathArt.Types;
import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    // Scenes with the same key share one theme selection. See PathArt
    export struct ThemeSet
    {
        std::wstring_view key{};
        std::span<const SceneTheme> palettes{};
        std::size_t defaultIndex{};

        [[nodiscard]] constexpr std::optional<std::size_t> indexNamed(std::wstring_view name) const;
    };

    constexpr std::optional<std::size_t> ThemeSet::indexNamed(const std::wstring_view name) const
    {
        const auto found = std::ranges::find(palettes, name, &SceneTheme::name);
        if (found == palettes.end())
        {
            return std::nullopt;
        }
        return static_cast<std::size_t>(found - palettes.begin());
    }
}

namespace ClaFi::PathArt::Themes
{

    inline constexpr std::array<SceneTheme, 22> k_countrysidePalettes = {

        FreshMorning{},
        HighNoon{},
        SummerSunset{},
        PaperSketch{},
        GoldenHour{},
        SaharaHeat{},
        WarmAutumn{},

        WinterFrost{},
        ArcticDawn{},
        PastelDream{},
        CherryBlossom{},
        VintageNoir{},
        ToxicWaste{},
        Steampunk{},
        NeonMetropolis{},

        UnderwaterRealm{},
        LunarEclipse{},
        Twilight{},
        WinterNight{},
        MidnightFantasy{},
        Midnight{},
        CalmNight{},
    };

    constexpr SceneTheme cityNight(const std::wstring_view name)
    {
        return SceneTheme{
            .name = name,
            .skyTop = 0xFF0B1028,
            .skyBottom = 0xFF667493,
            .sunDisk = 0xFFF4F6F1,
            .sunGlow = 0x526E9BDE,
            .cloud = 0x388998BC,
            .asphaltFar = 0xFFA98673,
            .asphaltNear = 0xFF0E0E18,
            .petal1 = 0xFFFFDCEC,
            .petal2 = 0xFFFFA1C9,
            .hasStars = 1.0f
        };
    }

    inline constexpr std::array k_cityPalettes{
        SceneTheme{
            .name = L"Sunset",
            .skyTop = 0xFF966F80,
            .skyBottom = 0xFFFFCA88,
            .sunDisk = 0xFFFFF7C8,
            .sunGlow = 0xBDFFDE89,
            .cloud = 0x48FFE2B3,
            .asphaltFar = 0xFFA98673,
            .asphaltNear = 0xFF0E0E18,
            .petal1 = 0xFFFFDBE5,
            .petal2 = 0xFFEC87AB
        },
        cityNight(L"Ivory Night"),
        cityNight(L"Amber Night"),
        SceneTheme{
            .name = L"Dawn",
            .skyTop = 0xFF594E8C,
            .skyBottom = 0xFFE18DA4,
            .sunDisk = 0xFFFFFBE8,
            .sunGlow = 0xDCFFAF9D,
            .cloud = 0x67FFF5E8,
            .asphaltFar = 0xFF765F52,
            .asphaltNear = 0xFF03030A,
            .petal1 = 0xFFFFE8EF,
            .petal2 = 0xFFF47599,
            .hasPetals = 1.0f
        },
        SceneTheme{
            .name = L"Midday",
            .skyTop = 0xFF115B9C,
            .skyBottom = 0xFF63BADB,
            .sunDisk = 0xFFFFFFFF,
            .sunGlow = 0x96FFFBD7,
            .cloud = 0xA8FFFFFF,
            .asphaltFar = 0xFF765F52,
            .asphaltNear = 0xFF03030A,
            .petal1 = 0xFFFFC2DD,
            .petal2 = 0xFFE8739D
        },
        SceneTheme{
            .name = L"Twilight",
            .skyTop = 0xFF191137,
            .skyBottom = 0xFFE3726C,
            .sunDisk = 0xFFEFE1CE,
            .sunGlow = 0x91937EEF,
            .cloud = 0x65FAA0D4,
            .asphaltFar = 0xFFA98673,
            .asphaltNear = 0xFF0E0E18,
            .petal1 = 0xFFFFDCED,
            .petal2 = 0xFFFF91CC,
            .hasStars = 1.0f
        },
        SceneTheme{
            .name = L"Snowfall",
            .skyTop = 0xFF3F526E,
            .skyBottom = 0xFF90ADC4,
            .sunDisk = 0xFFEFF7FF,
            .sunGlow = 0x94E3F4FF,
            .cloud = 0x79F0F9FF,
            .asphaltFar = 0xFFA98673,
            .asphaltNear = 0xFF0E0E18,
            .petal1 = 0xFFFFC7D9,
            .petal2 = 0xFFDA6A98,
            .hasSnow = 1.0f
        },
        [] {
            SceneTheme palette = VintageNoir{};
            palette.skyTop = 0xFF0D0D0D;
            palette.skyBottom = 0xFF777777;
            palette.sunDisk = 0xFFF9F9F9;
            palette.sunGlow = 0x55B1B1B1;
            palette.cloud = 0x46A6A6A6;
            palette.asphaltFar = 0xFF8E8E8E;
            palette.asphaltNear = 0xFF0F0F0F;
            palette.hasStars = 1.0f;
            return palette;
        }(),
        [] {
            SceneTheme palette = ToxicWaste{};
            palette.skyTop = 0xFF020E0B;
            palette.skyBottom = 0xFF54833B;
            palette.sunGlow = 0x5696EC48;
            palette.cloud = 0x4978A94F;
            palette.asphaltFar = 0xFF80A263;
            palette.asphaltNear = 0xFF0C110F;
            palette.hasStars = 1.0f;
            return palette;
        }(),
        SceneTheme{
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
        }
    };

    export inline constexpr ThemeSet countryside{ L"SceneTheme", k_countrysidePalettes };
    export inline constexpr ThemeSet highWire{ L"HighWireTheme", k_cityPalettes, 2 };
}
