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

namespace ClaFi::PathArt::Themes {

    export constexpr std::array<SceneTheme, 22> allThemes = {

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

    export [[nodiscard]] constexpr std::optional<std::size_t> themeNamed(const std::wstring_view name)
    {
        const auto found = std::ranges::find(allThemes, name, &SceneTheme::name);
        if (found == allThemes.end())
            return std::nullopt;
        return static_cast<std::size_t>(found - allThemes.begin());
    }

    export const SceneTheme& getTheme(std::size_t index)
    {
        return allThemes[index];
    }
}
