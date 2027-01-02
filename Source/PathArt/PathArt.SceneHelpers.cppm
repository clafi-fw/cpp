export module ClaFi.PathArt.SceneHelpers;

import ClaFi.Core.Graphics.Canvas;
import ClaFi.Core.Graphics.Types;
import ClaFi.Core.System.UiTypes;

import ClaFi.StdLib;

namespace ClaFi::PathArt
{
    using namespace ::ClaFi::Graphics;

    // A captured frame that fades out over the next scene or theme. See PathArt
    export class SceneFade
    {
    public:
        constexpr explicit SceneFade(const int image) : m_image{ image } {}
    public:
        template<typename Draw>
        void capture(Canvas&, float progress, Draw drawOutgoing);
        void draw(Canvas&, float progress);
        void reset();
    private:
        [[nodiscard]] bool hasFrame(const Canvas&) const;
    private:
        int m_image;
        std::uint64_t m_revision{};
    };

    template<typename Draw>
    void SceneFade::capture(Canvas& canvas, const float progress, Draw drawOutgoing)
    {
        // An interrupted fade already has its first frame in the image. Add the live frame
        // at its current opacity to keep the blend visible at the instant of the switch.
        const float opacity = hasFrame(canvas) ? progress : 1.0f;
        {
            const ScopedCanvasImage picture{ canvas, m_image };
            const ScopedCanvasOpacity layer{ canvas, opacity };
            drawOutgoing();
        }
        m_revision = canvas.imageRevision(m_image);
    }

    // Where a scene draws, in the scene's own coordinates: 0, 0 at the top left. See PathArt
    export struct SceneFrame
    {
        Canvas& canvas;
        float width;
        float height;
        float unit; // pixels per scene unit - 600 units span the shorter side
        Matrix3x2 toCanvas; // from the scene's coordinates onto the canvas

        [[nodiscard]] static SceneFrame FromBounds(Canvas&, const FloatRect& bounds);
        // A frame whose shorter side spans `units`, not 600 - an icon framed to its figure.
        [[nodiscard]] static SceneFrame Spanning(Canvas&, const FloatRect& bounds, float units);
        // The same frame with `local` applied ahead of its own move onto the canvas.
        [[nodiscard]] SceneFrame within(const Matrix3x2& local) const;
        // Reflects the scene across the horizontal line at y in this frame.
        [[nodiscard]] SceneFrame mirroredAbout(float y) const;
        // A conservative bound in frame coordinates, including one pixel for antialiasing.
        [[nodiscard]] FloatRect visibleBounds() const;

        void drawLine(FloatPoint from, FloatPoint to, const Brush&, float strokeWidth,
            StrokeCap = StrokeCap::Round) const;
        void fillCircle(FloatPoint center, float radius, const Brush&) const;
        void fillEllipse(FloatPoint center, float radiusX, float radiusY, const Brush&,
            float angle = 0.0f) const;
        void fillRectangle(const FloatRect&, const Brush&, BlendMode = BlendMode::SourceOver) const;
        void fillRoundedRectangle(const FloatRect&, float radius, const Brush&) const;
        void fillPath(const PixelPath&, const Brush&,
            const Matrix3x2& local = Matrix3x2::Identity()) const;
        void drawPath(const PixelPath&, const Brush&, float strokeWidth,
            StrokeCap = StrokeCap::Round, const Matrix3x2& local = Matrix3x2::Identity()) const;
        void drawPath(const PixelPath&, std::initializer_list<PathDrawLayer> layers,
            const Matrix3x2& local = Matrix3x2::Identity()) const;
        // An xRatio below 1 widens the glow.
        void drawGlow(FloatPoint center, float spread, Color, float xRatio = 1.0f,
            BlendMode = BlendMode::SourceOver) const;
        // MillScene's four-point star.
        void drawSparkle(FloatPoint center, float radius, Color) const;
    };

    // Cache one layer's positions only when it will be drawn again in the same frame.
    export template<typename Particle>
    class ParticleTile
    {
    public:
        template<typename Generate, typename Draw, typename Position = std::identity>
        static void draw(ParticleTile* tile, const SceneFrame&, IntSize grid, const FloatRect& visible,
            int count, Generate generate, Draw drawParticle, Position positionOf = {});
    private:
        std::vector<Particle> m_particles;
    };

    template<typename Particle>
    template<typename Generate, typename Draw, typename Position>
    void ParticleTile<Particle>::draw(ParticleTile* tile, const SceneFrame& frame, const IntSize grid,
        const FloatRect& visible, const int count, Generate generate, Draw drawParticle, Position positionOf)
    {
        if (count <= 0 || !hasArea(grid) || frame.width <= 0 || frame.height <= 0)
            return;

        const bool hasPositions = tile && !tile->m_particles.empty();
        if (tile && !hasPositions)
            tile->m_particles.reserve(count);

        const FloatPoint inverse{ 1 / frame.width, 1 / frame.height };
        const bool fitsOneCopy = grid.x <= 2 && grid.y <= 2
            && visible.width() <= frame.width && visible.height() <= frame.height;
        SceneFrame placement = frame;
        const auto place = [&](const int column, const int row) {
            const FloatPoint origin = frame.toCanvas.transform({ column * frame.width, row * frame.height });
            placement.toCanvas.e = origin.x;
            placement.toCanvas.f = origin.y;
        };
        for (int i = 0; i < count; ++i)
        {
            const Particle particle = hasPositions ? tile->m_particles[i] : generate(i);
            if (tile && !hasPositions)
                tile->m_particles.push_back(particle);
            const std::optional<FloatPoint> point = std::invoke(positionOf, particle);
            if (!point)
                continue;

            if (grid == IntSize{ 1, 1 })
            {
                if (visible.contains(*point))
                    drawParticle(frame, i, particle);
                continue;
            }

            if (fitsOneCopy)
            {
                const int column = grid.x == 2 && point->x < visible.left ? 1 : 0;
                const int row = grid.y == 2 && point->y < visible.top ? 1 : 0;
                if (visible.contains(point->x + column * frame.width, point->y + row * frame.height))
                {
                    place(column, row);
                    drawParticle(placement, i, particle);
                }
                continue;
            }

            // Both ends round up. The left and top edges are included, the right and bottom excluded.
            const IntPoint first = ((visible.topLeft() - *point) * inverse).roundOut().componentMax({});
            const IntPoint end = ((visible.bottomRight() - *point) * inverse).roundOut().componentMin(grid);
            for (int row = first.y; row < end.y; ++row)
            {
                for (int column = first.x; column < end.x; ++column)
                {
                    place(column, row);
                    drawParticle(placement, i, particle);
                }
            }
        }
    }

    export using ParticlePositions = ParticleTile<FloatPoint>;

    // Where points lie on a sphere's map, and the ground each stands for. See PathArt#mapquery
    export struct MapQuery
    {
        std::span<const float> longitudes; // in radians, any number of turns either way
        std::span<const float> latitudes; // in radians
        std::span<const float> longitudeSpans; // the longitudes a point's ground spans, in radians
        std::span<const float> latitudeSpans; // the latitudes it spans, in radians
    };

    // Which way a two-part limb bends when it can bend either way.
    export enum class BendToward
    {
        Left,
        Right,
        Down
    };

    // A two-part limb: where it bends and where it ends.
    export struct Limb
    {
        FloatPoint joint;
        FloatPoint end;
    };

    // Both vectors start at the first endpoint. An edge of zero length is skipped.
    export [[nodiscard]] bool nearSegment(FloatPoint offset, FloatPoint edge, float reachSquared);

    // Shapes laid in one brush, drawn as the backend draws them fastest. See PathArt
    export class ScatteredShapes
    {
    public:
        // A stroke width of 0 fills the shapes.
        ScatteredShapes(const SceneFrame&, const Brush&, float strokeWidth = 0.0f,
            StrokeCap = StrokeCap::Round);
    public:
        // The path the next shape goes into; on the CPU backend the shape before it is drawn first.
        [[nodiscard]] PixelPath& next();
        void draw(); // what is still waiting to be drawn
    private:
        SceneFrame m_frame;
        Brush m_brush;
        float m_strokeWidth;
        StrokeCap m_cap;
        bool m_oneByOne;
        PixelPath m_path;
    };

    // MillScene's pseudo random numbers, 0 to 1: one index and shift always give one number.
    export [[nodiscard]] float pseudoRandom(int index, float shift = 0.0f);

    // The generator takes only a particle index and a seed. One cache per generator and drawing thread.
    export template<typename Generate>
        requires std::is_empty_v<Generate>
    [[nodiscard]] auto particleSamples(const int count, const float seed, Generate generate)
    {
        using Sample = std::invoke_result_t<Generate, int, float>;
        using Samples = std::shared_ptr<const Sample[]>;
        struct Entry
        {
            float seed{};
            int count{};
            Samples samples;
        };
        static thread_local std::array<Entry, 8> entries{};
        static thread_local std::size_t next{};
        if (count <= 0)
            return Samples{};

        Entry* slot = nullptr;
        for (Entry& entry : entries)
        {
            if (entry.samples && entry.seed == seed)
            {
                if (entry.count >= count)
                    return entry.samples;
                slot = &entry;
                break;
            }
        }
        if (!slot)
        {
            slot = &entries[next];
            next = (next + 1) % entries.size();
        }

        // A drawing callback may start another layer and evict this one while it is still in use.
        auto samples = std::make_shared<Sample[]>(count);
        for (int i = 0; i < count; ++i)
            samples[i] = generate(i, seed);
        *slot = { seed, count, std::move(samples) };
        return slot->samples;
    }

    // Overshoots the end and settles back. The input is clamped to [0, 1].
    export [[nodiscard]] float easeOutBack(float share);
    // A bell, 1 at `center`, falling to a third at `width` either side.
    export [[nodiscard]] float bump(float value, float center, float width);
    // The Mill wolf's eyes close from 10.5 to 14.5 seconds in each 20-second period.
    export [[nodiscard]] bool peekingEyesOpen(double elapsedSeconds);
    export [[nodiscard]] FloatPoint rotated(FloatPoint, float angle);
    // MillScene's spin in turns, which comes round with a shape's symmetry each cycle. See PathArt
    export [[nodiscard]] float calculateSyncRotation(float cycleTime, int index,
        float symmetryFactor);
    // A limb from `root` toward `target`, its end held within reach. See PathArt
    export [[nodiscard]] Limb reachToward(FloatPoint root, FloatPoint target, float upperLength,
        float lowerLength, BendToward);

    export [[nodiscard]] constexpr Color darkTimber(const Color timber)
    {
        return Color::between(timber, Color{ 0, 0, 0, timber.alpha }, 0.35f);
    }

    export [[nodiscard]] PixelPath stoneOutline();
    export [[nodiscard]] PixelPath stoneCrack();

    // MillScene's four-point star appended to the path, its points `radius` from the center.
    export void addSparkle(PixelPath&, FloatPoint center, float radius);
}
