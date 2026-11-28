export module ClaFi.PathArt.Themes :NeonMetropolis;

import ClaFi.PathArt.Types;

namespace ClaFi::PathArt::Themes
{
    export struct NeonMetropolis : SceneTheme {
        constexpr NeonMetropolis() : SceneTheme{
            .name = L"Neon Metropolis",
            .skyTop = 0xFF191970,           // Dark blue top sky (metropolis night sky)
            .skyBottom = 0xFF4B0082,        // Purple horizon (city glow)
            .sunDisk = 0xFFFF00FF,          // "Sun" core — magenta (neon sign)
            .sunGlow = 0x66'FFFBF0,          // Glow around — almost white (scattered light)
            .cloud = 0xCC696969,            // Clouds — dark gray (smoky sky)
            .mountainTop = 0xFF3C3542,
            .mountainFoot = 0xFF221C28,
            .hillTop = 0xFF333333,          // Hilltops — dark gray (building roofs)
            .hillBottom = 0xFF1C1C1C,       // Lower parts of hills — black (shadows between skyscrapers)
            .riverTop = 0xFF000080,         // Top part of water — dark blue (river reflecting neon lights)
            .riverBottom = 0xFF000033,      // River depths — almost black
            .riverWave = 0xFF00FFFF,        // Waves — cyan (sign reflections)
            .foam = 0xBBFFFFFE,             // Foam — almost white
            .treeLeavesBase = 0xFF32CD32,   // Leaves base — bright green
            .crownLight = 0xFF3EE93B,
            .crownMiddle = 0xFF36D833,
            .bark = 0xFF646181,
            .barkShade = 0xFF413F55,
            .bough = 0xFF00FFF0,
            .trail = 0xE65E523C,
            .grassBlade = {
                .light = 0xFF357339,
                .dark = 0xFF306E34
            },
            .grassPatch = {
                .dark = 0xFF398846,
                .middle = 0xFF48A353,
                .light = 0xFF61C362
            },
            .reedStem = 0xFF357339,
            .reedHead = 0xFFFF00FF,
            .stoneLight = 0xFFAFADC9,
            .stoneDark = 0xFF72708A,
            .stoneCrack = 0xFFFFFF00,
            .shadow = 0x47000000,
            .cowBody = 0xFFCCCCCC,          // Cow body — light gray (metallic tint)
            .cowSpots = 0xFF00FFFF,         // Cow spots — cyan (neon markers)
            .cowSnout = 0xFFCD853F,         // Snout — light brown
            .cowDetail = 0xFF8B4513,        // Details (nostrils, eyes) — brown
            .wolfBody = 0xFF0A0A0A,         // Wolf body — black (blends with city shadows)
            .wolfEye = 0xFFFF0000,          // Eyes — bright red (glowing)
            .effectColor1 = 0xFFFFFF00,     // Bright yellow (like light from a neon "TAXI" sign)
            .effectColor2 = 0xFFFFFF00,     // Effect: fast changing color flashes (yellow, pink, blue) — simulating billboards, traffic lights, car headlights
            .petal1 = 0xFF00FFF0,
            .petal2 = 0xFF69FEBE,
            .petal3 = 0xFF9BEDFF,
            .flowerHeart = 0xFFE9BE51,
            .wing = 0xFF00FFF0,
            .wingEdge = 0xFFFF00FF,
            .flock = 0xFF363642,
            .motherDuckBody = 0xFF6D5FBF,
            .motherDuckWing = 0xFF4E418F,
            .motherDuckEye = 0xFF8B4513,
            .duckLight = 0xFFFCDA5A,
            .duckShade = 0xFFE6AC35,
            .duckBeak = 0xFFEF8A34,
            .duckBeakShade = 0xFFC7642C,
            .fish = 0xFF5B588E,
            .hedge = 0xFF295929,
            .mill = {
                .bodyTop = 0xFF808080,      // Top part of mill body — gray (concrete)
                .bodyBottom = 0xFF696969,   // Lower part of body — dark gray
                .roofTop = 0xFFFF00FF,      // Top part of roof — magenta (neon backlight)
                .roofBottom = 0xFF00FFFF,   // Lower part of roof — cyan
                .timber = 0xFF00FFF0,
                .windowLight = 0xFFFFFF66,
                .wingFabric = 0xFF00FF00,   // Fabric on blades — bright neon green
                .wheel = 0xFF2F4F4F         // Mill wheel — dark gray (metal)
            },
            .chase = {
                .treeCrown = 0xFF32CD32,
                .treeCrownLight = 0xFF3EE93B,
                .treeCrownMiddle = 0xFF36D833,
                .pebble = 0xFF524531,
                .ourWolf = {
                    .light = 0xFF7C819E,
                    .shade = 0xFF595C77,
                    .coat = 0xFF6B708C,
                    .far = 0xFF4F526B,
                    .tips = 0xFF3D4057,
                    .belly = 0xE6B2B5CF,
                    .tongue = 0xFFEC6C8D,
                    .mouth = 0xFF581834,
                    .tooth = 0xFFF9F1F6,
                    .toothEdge = 0xFF9A9196
                },
                .ourHare = {
                    .light = 0xFFC38D6E,
                    .fur = 0xFFB38062,
                    .shade = 0xFFA26F54,
                    .belly = 0xE6EBD7CC,
                    .tail = 0xFFFDFCFF,
                    .earInside = 0xFFF0A3AF,
                    .nose = 0xFFD67588,
                    .whisker = 0x805A382F,
                    .mouth = 0xFF592834,
                    .tooth = 0xFFFDFCFF,
                    .toothEdge = 0xFFA69AA2
                },
                .theirWolf = {
                    .light = 0xFF5D5D76,
                    .shade = 0xFF45465C,
                    .coat = 0xFF515168,
                    .far = 0xFF3D3B51,
                    .tips = 0xFF2F2E41,
                    .belly = 0xE69D9EB7,
                    .tongue = 0xFFFC86A3,
                    .mouth = 0xFF6C2B45,
                    .tooth = 0xFFFFFFFF,
                    .toothEdge = 0xFFAFA4AA
                },
                .theirHare = {
                    .light = 0xFF8C8993,
                    .fur = 0xFF7A7780,
                    .shade = 0xFF67656E,
                    .belly = 0xE6C6C1CC,
                    .tail = 0xFFFDFCFF,
                    .earInside = 0xFFF0A3AF,
                    .nose = 0xFFD67588,
                    .whisker = 0x805A382F,
                    .mouth = 0xFF592834,
                    .tooth = 0xFFFDFCFF,
                    .toothEdge = 0xFFA69AA2
                },
                .appleLight = 0xFFFF1F3D,
                .appleDark = 0xFFB31228,
                .leaf = 0xFF66D32A,
                .appleFlesh = 0xFFF9ECE1,
                .appleSeed = 0xFF492C29,
                .crowBody = 0xFF363642,
                .crowWing = 0xFF272732,
                .crowWingFar = 0xFF1F1F29,
                .crowBeak = 0xFFFFFFF9,
                .bootLight = 0xFF6B697D,
                .bootDark = 0xFF464453,
                .bootSole = 0xFF27272E,
                .bootPatch = 0xFFFFFF00,
                .lace = 0xFF00FFF0,
                .spinesDark = 0xFFCE3294,
                .spinesLight = 0xFFFF3FB8,
                .hedgehogFace = 0xFFF0D8FF,
                .hedgehogEar = 0xFFCEB9DB,
                .ballPanel1 = 0xFFE44951,
                .ballPanel2 = 0xFF4079E3,
                .ballPanel3 = 0xFFFDD24E,
                .ballBase = 0xFFF6F1FE,
                .peel = 0xFFFAD65A,
                .peelShade = 0xFFDFB442,
                .peelInside = 0xFFFFF7E9,
                .peelTip = 0xFF644738,
                .rakeHandle = 0xFFB0ACD8,
                .rakeHandleShade = 0xFF8E8AB0,
                .rakeMetal = 0xFF00FFF0,
                .capLight = 0xFFFF1F3D,
                .capDark = 0xFFB31228,
                .capSpot = 0xFFF8EFF4,
                .stalk = 0xFFF0E3E1,
                .stalkShade = 0xFFCFBFAF,
                .board = 0xFF9494A0,
                .boardShade = 0xFF64656C,
                .stumpTop = 0xFFBAB9DB,
                .stumpRing = 0xFF8E8BB0,
                .stumpSprout = 0xFF51B803,
                .frogLight = 0xFF7CFF32,
                .frogDark = 0xFF54BB11,
                .frogBelly = 0xFFFFFF66,
                .shellLight = 0xFFFF45A6,
                .shellDark = 0xFFA61E69,
                .shellLine = 0xFFFFFF00,
                .snailBody = 0xFFC8C8FF,
                .fluff = 0xFFE0FFFC,
                .birdBody = 0xFF6D5FBF,
                .birdBelly = 0xFFFFC6F1,
                .birdWing = 0xFF4E418F,
                .birdBeak = 0xFFFFFF00,
                .dust = 0xFF8A7C7D,
                .dazeStar = 0xFFFFD34D
            },
            .hasRain = false,
            .hasFireflies = true,
            .hasLeaves = false,
            .hasSnow = false,
            .hasPetals = false,
            .hasDust = false,
            .isAfrica = false,
            .hasStars = true,
            .celestialGlowStrength = 0.5f
        } {
        }
    };
}
