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

    inline constexpr std::array k_cityPalettes{
        SceneTheme{
            .name = L"Sunset",
            .skyTop = 0xFF966F80,
            .skyBottom = 0xFFFFCA88,
            .sunDisk = 0xFFFFF7C8,
            .petal1 = 0xFFFFDBE5,
            .petal2 = 0xFFEC87AB
        },
        SceneTheme{
            .name = L"Night",
            .skyTop = 0xFF0B1028,
            .skyBottom = 0xFF667493,
            .sunDisk = 0xFFF4F6F1,
            .petal1 = 0xFFFFDCEC,
            .petal2 = 0xFFFFA1C9,
            .nightLighting = 1.0f
        }
    };

    export inline constexpr ThemeSet countryside{ L"SceneTheme", k_countrysidePalettes };
    export inline constexpr ThemeSet highWire{ L"HighWireTheme", k_cityPalettes, 1 };
}
