export module ClaFi.Core.System.UiTypes :Rect;

import :Point;
import ClaFi.Core.System.Serialization;
import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    // One side of a rectangle.
    export enum class RectSide : std::size_t
    {
        Top,
        Right,
        Bottom,
        Left,
    };

    // Which sides to draw
    export struct RectSides
    {
        bool top;
        bool right;
        bool bottom;
        bool left;
        constexpr bool operator==(const RectSides&) const = default;
        constexpr static RectSides All();
        constexpr static RectSides None();
    };
    constexpr RectSides RectSides::All() {
        return { .top = true, .right = true, .bottom = true, .left = true };
    };
    constexpr RectSides RectSides::None() {
        return { .top = false, .right = false, .bottom = false, .left = false };
    };

    // One corner of a rectangle.
    export enum class Corner : std::size_t
    {
        TopLeft,
        TopRight,
        BottomRight,
        BottomLeft
    };
    export constexpr std::size_t k_cornersNum = 4u;

    // A radius per corner, in Corner order; a corner is round while its radius is above zero.
    export struct CornerRadii
    {
        float topLeft{};
        float topRight{};
        float bottomRight{};
        float bottomLeft{};
        void set(std::size_t cornerIndex, float value) { set(static_cast<Corner>(cornerIndex), value); }
        constexpr void set(Corner corner, float value)
        {
            switch (corner)
            {
            case Corner::TopLeft: topLeft = value; return;
            case Corner::TopRight: topRight = value; return;
            case Corner::BottomRight: bottomRight = value; return;
            case Corner::BottomLeft: bottomLeft = value; return;
            }
        }
        float get(std::size_t cornerIndex) const { return get(static_cast<Corner>(cornerIndex)); }
        float get(Corner corner) const
        {
            switch (corner)
            {
            case Corner::TopLeft: return topLeft;
            case Corner::TopRight: return topRight;
            case Corner::BottomRight: return bottomRight;
            case Corner::BottomLeft: return bottomLeft;
            }
            noReach();
        }
        void clamp(float minValue, float maxValue)
        {
            topLeft = std::clamp(topLeft, minValue, maxValue);
            topRight = std::clamp(topRight, minValue, maxValue);
            bottomRight = std::clamp(bottomRight, minValue, maxValue);
            bottomLeft = std::clamp(bottomLeft, minValue, maxValue);
        }
        void scale(float value)
        {
            topLeft *= value;
            topRight *= value;
            bottomRight *= value;
            bottomLeft *= value;
        }
        constexpr void inset(const float amount)
        {
            topLeft = std::max(0.0f, topLeft - amount);
            topRight = std::max(0.0f, topRight - amount);
            bottomRight = std::max(0.0f, bottomRight - amount);
            bottomLeft = std::max(0.0f, bottomLeft - amount);
        }

        constexpr void spread(const float amount)
        {
            const auto adjusted = [amount](const float radius) {
                return radius > 0.0f ? std::max(0.0f, radius + amount) : 0.0f;
            };
            topLeft = adjusted(topLeft);
            topRight = adjusted(topRight);
            bottomRight = adjusted(bottomRight);
            bottomLeft = adjusted(bottomLeft);
        }

        [[nodiscard]] bool operator==(const CornerRadii&) const = default;
        [[nodiscard]] static constexpr CornerRadii Square() { return {}; }
        [[nodiscard]] static constexpr CornerRadii Uniform(float radius) { return { .topLeft = radius, .topRight = radius, .bottomRight = radius, .bottomLeft = radius }; }
        [[nodiscard]] static constexpr CornerRadii TopSideRound(float radius) { return { .topLeft = radius, .topRight = radius, .bottomRight = 0.0f, .bottomLeft = 0.0f }; }
        [[nodiscard]] static constexpr CornerRadii LeftSideRound(float radius) { return { .topLeft = radius, .topRight = 0.0f, .bottomRight = 0.0f, .bottomLeft = radius }; }
        [[nodiscard]] static constexpr CornerRadii RightSideRound(float radius) { return { .topLeft = 0.0f, .topRight = radius, .bottomRight = radius, .bottomLeft = 0.0f }; }
        [[nodiscard]] static constexpr CornerRadii BottomSideRound(float radius) { return { .topLeft = 0.0f, .topRight = 0.0f, .bottomRight = radius, .bottomLeft = radius }; }
        [[nodiscard]] static constexpr CornerRadii OneRound(Corner corner, float radius)
        {
            CornerRadii result{};
            result.set(corner, radius);
            return result;
        }
        [[nodiscard]] constexpr bool isSquare() const
        {
            return topLeft <= 0.0f && topRight <= 0.0f && bottomRight <= 0.0f && bottomLeft <= 0.0f;
        }
        [[nodiscard]] constexpr bool isUniform() const
        {
            return topLeft == topRight && topRight == bottomRight && bottomRight == bottomLeft;
        }
    };

    export template <IsArithmeticType T>
    struct Inset
    {
        T left{};
        T top{};
        T right{};
        T bottom{};
        [[nodiscard]] static constexpr Inset Uniform(T value) { return { value, value, value, value }; }
        [[nodiscard]] static constexpr Inset Bilateral(Point<T> value) { return { value.x, value.y, value.x, value.y }; }
    };
    export using FloatInset = Inset<float>;

    export template <IsArithmeticType T>
    struct Rect
    {
        T left;
        T top;
        T right;
        T bottom;

        Rect();
        Rect(T left, T top, T right, T bottom);
        Rect(const Rect&, T inflate);
        Rect(const Rect&, T inflateX, T inflateY);
        Rect(const Rect&, Point<T> inflate);
        Rect(const Rect&);

        T width() const { return right - left; }
        T height() const { return bottom - top; }
        [[nodiscard]] T shortSide() const { return std::min(width(), height()); }

        bool operator==(const Rect& other) const;
        bool operator!=(const Rect& other) const;

        Rect<double> toDouble() const;
        Rect<float> toFloat() const;
        void toFloat(Rect<float>&) const;
        Rect<int> toInt() const { return rounded(); }
        Rect<int> rounded() const;
        Rect<int> roundedOut() const;
        [[nodiscard]] Rect<int> roundedIn() const;
        bool empty() const { return (right <= left) || (bottom <= top); }
        void clear() { *this = Rect{}; }
        Rect<float> centerRect(int w, int h) const { return centerRect(static_cast<float>(w), static_cast<float>(h)); }
        Rect<float> centerRect(float sz) const { return centerRect(sz, sz); }
        Rect<float> centerRect(float w, float h) const;
        Rect<float> fitRect(float wRatio, float hRatio) const;
        Rect<float> relativeRect(FloatPoint topLeft, FloatPoint bottomRight) const;
        float centerX() const { return (left + right) / 2.0f; }
        float centerY() const { return (top + bottom) / 2.0f; }
        float relativeX(float x) const { return left + width() * x; }
        float relativeY(float y) const { return top + height() * y; }
        Point<float> relativePt(float x, float y) const { return { relativeX(x) , relativeY(y) }; }
        Point<float> relativePt(FloatPoint pt) const { return relativePt(pt.x, pt.y); }
        Point<float> center() const { return { centerX(), centerY() }; }
        Point<float> topCenter() const { return { centerX(), static_cast<float>(top) }; }
        Point<float> bottomCenter() const { return { centerX(), static_cast<float>(bottom) }; }
        // Corners come out by value. A reference into the four edges let a caller write one
        // corner and silently resize the rect, which reads like a move and is not one. To move a
        // rect use offset() or setTopLeft(); to build one from a corner and a size, FromDimensions().
        Point<T> topLeft() const { return { left, top }; }
        Point<T> bottomLeft() const { return { left, bottom }; }
        Point<T> topRight() const { return { right, top }; }
        Point<T> bottomRight() const { return { right, bottom }; }
        Rect<T> topLeftSquare(T sideSize) const;
        Rect<T> bottomLeftSquare(T sideSize) const;
        Rect<T> topRightSquare(T sideSize) const;
        Rect<T> bottomRightSquare(T sideSize) const;
        Point<T> dimensions() const {   return { width(), height() }; }
        void setDimensions(Point<T> value);
        void setDimensions(T w, T h);
        // Moves the rect so its top-left lands on value. The dimensions are carried along.
        void setTopLeft(Point<T> value);
        [[nodiscard]] static Rect<T> FromCenter(Point<T> center, Point<T> halfSize);
        static Rect<T> FromDimensions(Point<T> position, Point<T> dimensions);
        [[nodiscard]] static Rect FromSize(Point<T> size);
        [[nodiscard]] static Rect FromPoints(Point<T> first, Point<T> second);
        // Top, bottom, left and right strips around a gap already inside the rectangle.
        [[nodiscard]] std::array<Rect, 4> stripsAround(const Rect& gap) const;
        void inflateX(T value);
        void inflateY(T value);
        void inflate(T dx, T dy);
        void inflate(const T value) { inflate(value, value); }
        Rect<T> inflated(T dx, T dy) const;
        Rect<T> inflated(T value) const;
        template<IsArithmeticType T2>
        void inflate(const Point<T2> value) { inflate(value.x, value.y); }
        void offset(T x, T y);
        void offset(const Point<T>& value)  { offset(value.x, value.y); }
        void inset(const Inset<T>);
        void unionWith(const Rect&);
        bool intersectWith(const Rect&);
        static  Rect<T> intersection(Rect, const Rect&);
        bool intersects(const Rect&) const;
        [[nodiscard]] bool overlapsArea(const Rect&) const;
        [[nodiscard]] bool containsRect(const Rect& other) const;
        bool contains(T x, T y) const;
        bool contains(const Point<T> pt) const { return contains(pt.x, pt.y); }
        void clampTo(Rect<T> boundary);
        // Cuts the rect to the boundary; one wholly outside collapses onto its nearest edge
        void clipTo(const Rect<T>& boundary);
        Point<T> closestPoint(Point<T> value) const;
        Point<T> corner(Corner);
    };

    //static constexpr auto k_serializedFields = std::make_tuple
    //(
    //  SerializedField{ L"Left",   &Rect::left },
    //  SerializedField{ L"Top",    &Rect::top },
    //  SerializedField{ L"Right",  &Rect::right },
    //  SerializedField{ L"Bottom", &Rect::bottom }
    //);
    export template<IsArithmeticType T>
    constexpr auto serializedFields(Rect<T>) {
        return std::make_tuple
        (
            SerializedField{ L"Left",   &Rect<T>::left },
            SerializedField{ L"Top",    &Rect<T>::top },
            SerializedField{ L"Right",  &Rect<T>::right },
            SerializedField{ L"Bottom", &Rect<T>::bottom }
        );
    };


    //export using DoubleRect = Rect<double>;
    export using FloatRect  = Rect<float>;
    export using IntRect    = Rect<std::int32_t>; // WinApi compatible

    export class PointBounds
    {
    public:
        PointBounds() = default;
        explicit PointBounds(FloatPoint point) { include(point); }
        explicit PointBounds(const FloatRect& seed) : m_rect{ seed } {}

        void include(FloatPoint point);
        [[nodiscard]] const std::optional<FloatRect>& bounds() const { return m_rect; }
    private:
        std::optional<FloatRect> m_rect{};
    };

    export struct CornerNook
    {
        Corner corner;
        FloatPoint pivot; // The center point of the arc's circle
        FloatPoint sharpPt;
        float radius;
        FloatPoint startPt;
        FloatPoint endPt;
        // Constructor 1: Direct assignment
        CornerNook(Corner corner, FloatPoint pivot, float radius);
        // Constructor 2: Calculate pivot from a bounding box
        CornerNook(Corner corner, const FloatRect& rect, float radius);
    private:
        void computeOtherPoints();
    };

    export struct RoundedRectangleParts
    {
        FloatRect bounds;
        CornerRadii radii{ CornerRadii::Square() };
        RectSides sides{ RectSides::All() };
        bool operator==(const RoundedRectangleParts&) const = default;
    };


    //----------------------------------------------------------------------------


    void PointBounds::include(const FloatPoint point)
    {
        if (!m_rect)
        {
            m_rect.emplace(point.x, point.y, point.x, point.y);
            return;
        }
        m_rect->left = std::min(m_rect->left, point.x);
        m_rect->top = std::min(m_rect->top, point.y);
        m_rect->right = std::max(m_rect->right, point.x);
        m_rect->bottom = std::max(m_rect->bottom, point.y);
    }

    template<IsArithmeticType T>
    Rect<T>::Rect() :
        left{},
        top{},
        right{},
        bottom{}
    {
    }

    template<IsArithmeticType T>
    Rect<T>::Rect(const T left, const T top, const T right, const T bottom) :
        left{ left },
        top{ top },
        right{ right },
        bottom{ bottom }
    {
    }

    template<IsArithmeticType T>
    Rect<T>::Rect(const Rect& other, const T inflate) :
        left{ other.left - inflate },
        top{ other.top - inflate },
        right{ other.right + inflate },
        bottom{ other.bottom + inflate }
    {
    }

    template<IsArithmeticType T>
    Rect<T>::Rect(const Rect& other, const T inflateX, const T inflateY) :
        left{ other.left - inflateX },
        top{ other.top - inflateY },
        right{ other.right + inflateX },
        bottom{ other.bottom + inflateY }
    {
    }

    template<IsArithmeticType T>
    Rect<T>::Rect(const Rect& other, const Point<T> inflate) :
        left{ other.left - inflate.x },
        top{ other.top - inflate.y },
        right{ other.right + inflate.x },
        bottom{ other.bottom + inflate.y }
    {
    }

    template<IsArithmeticType T>
    Rect<T>::Rect(const Rect& other) :
        left{ other.left },
        top{ other.top },
        right{ other.right },
        bottom{ other.bottom }
    {
    }

    template<IsArithmeticType T>
    bool Rect<T>::operator==(const Rect& other) const
    {
        return left == other.left && top == other.top && right == other.right && bottom == other.bottom;
    }

    template<IsArithmeticType T>
    bool Rect<T>::operator!=(const Rect& other) const
    {
        return left != other.left || top != other.top || right != other.right || bottom != other.bottom;
    }

    template<IsArithmeticType T>
    Rect<double> Rect<T>::toDouble() const
    {
        return {
            static_cast<double>(left),
            static_cast<double>(top),
            static_cast<double>(right),
            static_cast<double>(bottom)
        };
    }

    template<IsArithmeticType T>
    Rect<float> Rect<T>::toFloat() const
    {
        return {
            static_cast<float>(left),
            static_cast<float>(top),
            static_cast<float>(right),
            static_cast<float>(bottom)
        };
    }

    template<IsArithmeticType T>
    void Rect<T>::toFloat(Rect<float>& outValue) const
    {
        outValue = {
            static_cast<float>(left),
            static_cast<float>(top),
            static_cast<float>(right),
            static_cast<float>(bottom)
        };
    }

    template<IsArithmeticType T>
    Rect<int> Rect<T>::rounded() const
    {
        if constexpr (std::floating_point<T>)
        {
            const IntPoint first = topLeft().rounded();
            const IntPoint last = bottomRight().rounded();
            return { first.x, first.y, last.x, last.y };
        }
        else
        {
            return { static_cast<int>(left), static_cast<int>(top), static_cast<int>(right), static_cast<int>(bottom) };
        }
    }

    template<IsArithmeticType T>
    Rect<int> Rect<T>::roundedOut() const
    {
        const IntPoint first = topLeft().flooredToInt();
        const IntPoint last = bottomRight().roundOut();
        return { first.x, first.y, last.x, last.y };
    }

    template<IsArithmeticType T>
    Rect<int> Rect<T>::roundedIn() const
    {
        const IntPoint first = topLeft().roundOut();
        const IntPoint last = bottomRight().flooredToInt();
        return { first.x, first.y, last.x, last.y };
    }

    template<IsArithmeticType T>
    Rect<float> Rect<T>::centerRect(float w, float h) const
    {
        Rect<float> result;
        result.left = left + (right - left - w) / 2.0f;
        result.top = top + (bottom - top - h) / 2.0f;
        result.right = result.left + w;
        result.bottom = result.top + h;
        return result;
    }

    template<IsArithmeticType T>
    Rect<float> Rect<T>::fitRect(float wRatio, float hRatio) const
    {
        float k = std::max(wRatio / width(), hRatio / height());
        if (k > 0.0)
        {
            wRatio = wRatio / k;
            hRatio = hRatio / k;
        };
        return centerRect(wRatio, hRatio);
    }

    template <IsArithmeticType T>
    Rect<float> Rect<T>::relativeRect(FloatPoint topLeft, FloatPoint bottomRight) const
    {
        const FloatPoint dims = dimensions();
        const FloatPoint origin = this->topLeft().toFloat();
        const FloatPoint lt = origin + topLeft * dims;
        const FloatPoint rb = origin + bottomRight * dims;
        return { lt.x, lt.y, rb.x, rb.y };
    }

    template<IsArithmeticType T>
    Rect<T> Rect<T>::topLeftSquare(T sideSize) const
    {
        return { left, top, left + sideSize, top + sideSize };
    }

    template<IsArithmeticType T>
    Rect<T> Rect<T>::bottomLeftSquare(T sideSize) const
    {
        return { left, bottom - sideSize, left + sideSize, bottom };
    }

    template<IsArithmeticType T>
    Rect<T> Rect<T>::topRightSquare(T sideSize) const
    {
        return { right - sideSize, top, right, top + sideSize };
    }

    template<IsArithmeticType T>
    Rect<T> Rect<T>::bottomRightSquare(T sideSize) const
    {
        return { right - sideSize, bottom - sideSize, right, bottom };
    }

    template<IsArithmeticType T>
    void Rect<T>::setDimensions(const Point<T> value)
    {
        right = left + value.x;
        bottom = top + value.y;
    }

    template<IsArithmeticType T>
    void Rect<T>::setDimensions(const T w, const T h)
    {
        right = left + w;
        bottom = top + h;
    }

    template<IsArithmeticType T>
    void Rect<T>::setTopLeft(const Point<T> value)
    {
        offset(value.x - left, value.y - top);
    }

    template<IsArithmeticType T>
    Rect<T> Rect<T>::FromCenter(const Point<T> center, const Point<T> halfSize)
    {
        return { center.x - halfSize.x, center.y - halfSize.y, center.x + halfSize.x, center.y + halfSize.y };
    }

    template<IsArithmeticType T>
    Rect<T> Rect<T>::FromDimensions(Point<T> position, Point<T> dimensions)
    {
        return { position.x, position.y, position.x + dimensions.x, position.y + dimensions.y };
    }

    template<IsArithmeticType T>
    Rect<T> Rect<T>::FromSize(const Point<T> size)
    {
        return FromDimensions({}, size);
    }

    template<IsArithmeticType T>
    Rect<T> Rect<T>::FromPoints(const Point<T> first, const Point<T> second)
    {
        return {
            std::min(first.x, second.x), std::min(first.y, second.y),
            std::max(first.x, second.x), std::max(first.y, second.y)
        };
    }

    template<IsArithmeticType T>
    std::array<Rect<T>, 4> Rect<T>::stripsAround(const Rect& gap) const
    {
        return { {
            { left, top, right, gap.top },
            { left, gap.bottom, right, bottom },
            { left, gap.top, gap.left, gap.bottom },
            { gap.right, gap.top, right, gap.bottom }
        } };
    }

    template<IsArithmeticType T>
    void Rect<T>::inflateX(T value)
    {
        left -= value;
        right += value;
    }

    template<IsArithmeticType T>
    void Rect<T>::inflateY(T value)
    {
        top -= value;
        bottom += value;
    }

    template<IsArithmeticType T>
    void Rect<T>::inflate(T dx, T dy)
    {
        left -= dx;
        top -= dy;
        right += dx;
        bottom += dy;
    }

    template <IsArithmeticType T>
    Rect<T> Rect<T>::inflated(T dx, T dy) const
    {
        return Rect<T>{ *this, dx, dy };
    }

    template <IsArithmeticType T>
    Rect<T> Rect<T>::inflated(T value) const
    {
        return Rect<T>{ *this, value };
    }

    template<IsArithmeticType T>
    void Rect<T>::offset(const T x, const T y)
    {
        left += x;
        top += y;
        right += x;
        bottom += y;
    }

    template <IsArithmeticType T>
    void Rect<T>::inset(const Inset<T> value)
    {
        left += value.left;
        top += value.top;
        right -= value.right;
        bottom -= value.bottom;
    }

    template<IsArithmeticType T>
    void Rect<T>::unionWith(const Rect& red)
    {
        if (red.empty())
            return;
        if (empty())
        {
            *this = red;
            return;
        }
        left = std::min(left, red.left);
        top = std::min(top, red.top);
        right = std::max(right, red.right);
        bottom = std::max(bottom, red.bottom);
    }

    template<IsArithmeticType T>
    bool Rect<T>::intersectWith(const Rect& red)
    {
        left = std::max(left, red.left);
        right = std::min(right, red.right);
        top = std::max(top, red.top);
        bottom = std::min(bottom, red.bottom);
        return !empty();
    }

    template<IsArithmeticType T>
    Rect<T> Rect<T>::intersection(Rect rect1, const Rect& rect2)
    {
        rect1.intersectWith(rect2);
        return rect1;
    }

    template<IsArithmeticType T>
    bool Rect<T>::overlapsArea(const Rect& other) const
    {
        return !intersection(*this, other).empty();
    }

    template<IsArithmeticType T>
    bool Rect<T>::intersects(const Rect& red) const
    {
        if (red.empty() || empty())
            return false;
        return !(red.left > right
            || red.right < left
            || red.top > bottom
            || red.bottom < top
            );
    }

    template<IsArithmeticType T>
    bool Rect<T>::containsRect(const Rect& other) const
    {
        return left <= other.left && top <= other.top && right >= other.right && bottom >= other.bottom;
    }

    template<IsArithmeticType T>
    bool Rect<T>::contains(const T x, const T y) const
    {
        return x >= left && x < right && y >= top && y < bottom;
    }

    template<IsArithmeticType T>
    void Rect<T>::clampTo(Rect<T> boundary)
    {
        static auto clampAxis = [](T& posMin, T& posMax, T bMin, T bMax) {
            // 1. If boundary is already fully covered/swallowed, do nothing.
            if (posMin <= bMin && posMax >= bMax) return;

            T size = posMax - posMin;
            T bSize = bMax - bMin;

            if (size <= bSize) {
                // 2. Fits inside: Move minimal distance to stay within edges.
                if (posMin < bMin) { posMin = bMin; posMax = bMin + size; return; }
                if (posMax > bMax) { posMax = bMax; posMin = bMax - size; return; }
            }
            else {
                // 3. Oversized: Move to cover the 'gap' left/top or right/bottom.
                if (posMin > bMin) { posMin = bMin; posMax = bMin + size; return; }
                if (posMax < bMax) { posMax = bMax; posMin = bMax - size; return; }
            }
            };

        clampAxis(left, right, boundary.left, boundary.right);
        clampAxis(top, bottom, boundary.top, boundary.bottom);
    }

    // Each edge on its own, which is the intersection while the two overlap and a rect of no
    // area on the boundary's edge once they do not - never the inverted rect intersectWith leaves.
    template<IsArithmeticType T>
    void Rect<T>::clipTo(const Rect<T>& boundary)
    {
        left = std::clamp(left, boundary.left, boundary.right);
        right = std::clamp(right, boundary.left, boundary.right);
        top = std::clamp(top, boundary.top, boundary.bottom);
        bottom = std::clamp(bottom, boundary.top, boundary.bottom);
    }

    template<IsArithmeticType T>
    Point<T> Rect<T>::closestPoint(Point<T> value) const
    {
        return {
            std::clamp(value.x, left, right),
            std::clamp(value.y, top, bottom)
        };
    }

    template<IsArithmeticType T>
    Point<T> Rect<T>::corner(Corner value)
    {
        switch (value)
        {
        case Corner::TopLeft: return topLeft();
        case Corner::TopRight: return topRight();
        case Corner::BottomRight: return bottomRight();
        case Corner::BottomLeft: return bottomLeft();
        }
        noReach();
    }

    CornerNook::CornerNook(Corner corner, FloatPoint pivot, float radius)
        :
        corner{ corner },
        pivot{ pivot },
        radius{ radius }
    {
        computeOtherPoints();
    }

    CornerNook::CornerNook(Corner corner, const FloatRect& rect, float radius)
        :
        corner{ corner },
        radius{ radius }
    {
        switch (corner) {
        case Corner::TopLeft:
            pivot = { rect.left + radius, rect.top + radius };
            break;
        case Corner::TopRight:
            pivot = { rect.right - radius, rect.top + radius };
            break;
        case Corner::BottomRight:
            pivot = { rect.right - radius, rect.bottom - radius };
            break;
        case Corner::BottomLeft:
            pivot = { rect.left + radius, rect.bottom - radius };
            break;
        }
        computeOtherPoints();
    }

    void CornerNook::computeOtherPoints()
    {
        switch (corner) {
        case Corner::TopLeft:
            startPt = { pivot.x - radius, pivot.y };
            endPt = { pivot.x, pivot.y - radius };
            sharpPt = { startPt.x, endPt.y };
            break;
        case Corner::TopRight:
            startPt = { pivot.x, pivot.y - radius };
            endPt = { pivot.x + radius, pivot.y };
            sharpPt = { endPt.x, startPt.y };
            break;
        case Corner::BottomRight:
            startPt = { pivot.x + radius, pivot.y };
            endPt = { pivot.x, pivot.y + radius };
            sharpPt = { startPt.x, endPt.y };
            break;
        case Corner::BottomLeft:
            startPt = { pivot.x, pivot.y + radius };
            endPt = { pivot.x - radius, pivot.y };
            sharpPt = { endPt.x, startPt.y };
            break;
        }
    }

}
