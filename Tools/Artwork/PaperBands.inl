#include "Paper.inl"

// From a fraction of the leaf's height to its foot, so bands overlap and no seam shows.
struct Band
{
    float from{};
    Color color{};
};

constexpr Color k_outlineColor{ 0xFF9B9BA2 };
constexpr float k_outlineWidth{ 0.020f };

constexpr Color k_backUpper{ 0xFFF4F5F8 };
constexpr Color k_backLower{ 0xFFE1E2E6 };
constexpr Color k_frontUpper{ 0xFFECEDF0 };
constexpr Color k_frontMiddle{ 0xFFD9D9DE };
constexpr Color k_frontLower{ 0xFFC6C6CB };

constexpr std::array<Band, 2> k_backBands{
    Band{ .from = 0.00f, .color = k_backUpper },
    Band{ .from = 0.45f, .color = k_backLower }
};

constexpr std::array<Band, 3> k_frontBands{
    Band{ .from = 0.00f, .color = k_frontUpper },
    Band{ .from = 0.34f, .color = k_frontMiddle },
    Band{ .from = 0.67f, .color = k_frontLower }
};

Corners bandCorners(const Corners& leaf, const Band& band)
{
    return {
        FloatPoint::between(leaf[0], leaf[3], band.from),
        FloatPoint::between(leaf[1], leaf[2], band.from),
        leaf[2],
        leaf[3]
    };
}

void fillBand(Canvas& canvas, const Matrix3x2& transform, const Leaf& leaf, const Band& band)
{
    const float top = band.from > 0.0f ? 0.0f : leaf.radius;
    const CornerRadii radii = { top, top, leaf.radius, leaf.radius };

    PixelPath path;
    path.addRoundedPolygon(bandCorners(cornersOf(leaf), band), radii);
    canvas.drawPath(path, { PathDrawLayer::Fill(band.color) }, &transform);
}

void strokeLeaf(Canvas& canvas, const Matrix3x2& transform, const Leaf& leaf)
{
    PixelPath path;
    path.addRoundedPolygon(cornersOf(leaf), leaf.radius);
    canvas.drawPath(path, { PathDrawLayer::Stroke(k_outlineColor, k_outlineWidth) }, &transform);
}

// A leaf takes its outline before the next covers it, so the front one draws the seam.
void drawLeaves(Canvas& canvas, const Matrix3x2& transform)
{
    for (const Band& band : k_backBands)
        fillBand(canvas, transform, k_backLeaf, band);

    strokeLeaf(canvas, transform, k_backLeaf);

    for (const Band& band : k_frontBands)
        fillBand(canvas, transform, k_frontLeaf, band);

    strokeLeaf(canvas, transform, k_frontLeaf);
}
