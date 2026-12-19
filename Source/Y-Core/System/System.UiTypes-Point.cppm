export module ClaFi.Core.System.UiTypes :Point;

import ClaFi.Core.System.Utils;
import ClaFi.StdLib;

namespace ClaFi
{
    export template <IsArithmeticType T>
    struct Point
    {
        T x;
        T y;
        constexpr Point<T>();
        constexpr Point<T>(const T oneValue);
        constexpr Point<T>(const T x, const T y);
        constexpr bool operator == (const Point other) const { return other.x == x && other.y == y; }
        [[nodiscard]] constexpr Point componentMin(Point other) const;
        [[nodiscard]] constexpr Point componentMax(Point other) const;

        Point<T> operator-() const { return Point<T>{ static_cast<T>(-x) , static_cast<T>(-y) }; }

        template <typename T2>
        Point<T> operator+(const Point<T2>& other) const { return { x + other.x, y + other.y }; }
        template <typename T2>
        Point<T> operator-(const Point<T2>& other) const { return { x - other.x, y - other.y }; }
        template <typename T2>
        Point<T> operator*(const Point<T2>& other) const { return { x * other.x, y * other.y }; }
        template <typename T2>
        Point<T> operator*(const T2 multiplier) const { return { x * multiplier, y * multiplier }; }
        [[nodiscard]] constexpr Point<T> operator/(T divisor) const { return { x / divisor, y / divisor }; }
        [[nodiscard]] constexpr Point<T> operator/(Point<T> factors) const { return { x / factors.x, y / factors.y }; }
        [[nodiscard]] constexpr T dot(const Point& other) const requires std::floating_point<T>
        {
            return x * other.x + y * other.y;
        }

        [[nodiscard]] constexpr T cross(const Point& other) const requires std::floating_point<T>
        {
            return x * other.y - y * other.x;
        }

        [[nodiscard]] constexpr T lengthSquared() const requires std::floating_point<T>
        {
            return dot(*this);
        }

        [[nodiscard]] T length() const requires std::floating_point<T> { return std::hypot(x, y); }
        template <typename T2>
        Point<T> operator*=(const T2 multiplier) { return { x *= multiplier, y *= multiplier }; }

        template <typename T2>
        Point<T> operator+=(const T2 other) {
            return { x += static_cast<T>(other), y += static_cast<T>(other) };
        }
        template <typename T2>
        Point<T> operator+=(const Point<T2> other) { return { x += other.x, y += other.y }; }
        template <typename T2>
        Point<T> operator-=(const T2 other) { return { x -= other, y -= other }; }
        template <typename T2>
        Point<T> operator-=(const Point<T2> other) { return { x -= other.x, y -= other.y }; }

        void offset(const Point<T> pt) { x += pt.x; y += pt.y; }
        void offset(const T ax, const T ay) { x += ax; y += ay; }
        const Point<double> toDouble() const { return { static_cast<double>(x), static_cast<double>(y) }; }
        const Point<float> toFloat() const { return { static_cast<float>(x), static_cast<float>(y) }; }
        const Point<int> toInt() const
        {
            // Though it may seem reasonable to the result here be rounded and not truncated as it is, there's some caveat.
            // There is no way to properly do it, because the round direction depends on the *canvas* axis.
            //
            // For example a point at x == 0.51, if you round it, becomes a 1
            // and that 1 falls outside of a range from 0 to 0.9, and even of a range from 0.0 to 1.0.
            // That's so because the end of the range typically belongs to the next range (from 1.0 to 2.0 in this case),
            // so by just rounding the original coord was moved out of its own range, which is obviously wrong.
            //
            // Note: Concept of such axis kind of introduced in the ShapePainter class.
            //
            // At the current moment toInt() is already used in fillRectF() to get the pixel's coords
            // from a float point, and if you change it here it will break things there
            //
            return { static_cast<int>(x), static_cast<int>(y) };
        }
        [[nodiscard]] Point<T> floored() const requires std::floating_point<T>
        {
            return { std::floor(x), std::floor(y) };
        }
        [[nodiscard]] Point<T> ceiled() const requires std::floating_point<T>
        {
            return { std::ceil(x), std::ceil(y) };
        }
        [[nodiscard]] Point<int> flooredToInt() const
        {
            return { static_cast<int>(std::floor(x)), static_cast<int>(std::floor(y)) };
        }
        [[nodiscard]] Point<int> rounded() const requires std::floating_point<T>
        {
            return { static_cast<int>(std::round(x)), static_cast<int>(std::round(y)) };
        }
        const Point<int> roundOut() const
        {
            return {
                static_cast<int>(std::ceil(x)),
                static_cast<int>(std::ceil(y))
            };
        }
        [[nodiscard]] static Point<float> between(Point from, Point to, float share);
    };

    template<IsArithmeticType T>
    constexpr Point<T> Point<T>::componentMin(const Point other) const
    {
        return { std::min(x, other.x), std::min(y, other.y) };
    }

    template<IsArithmeticType T>
    constexpr Point<T> Point<T>::componentMax(const Point other) const
    {
        return { std::max(x, other.x), std::max(y, other.y) };
    }

    template <IsArithmeticType T>
    Point<float> Point<T>::between(Point from, Point to, float share)
    {
        return { std::lerp(from.x, to.x, share), std::lerp(from.y, to.y, share) };
    }

    template<IsArithmeticType T>
    constexpr Point<T>::Point()
        :
        x{},
        y{}
    {
    }

    template<IsArithmeticType T>
    constexpr Point<T>::Point(const T oneValue)
        :
        x{ oneValue },
        y{ oneValue }
    {
    }

    template<IsArithmeticType T>
    constexpr Point<T>::Point(const T x, const T y)
        :
        x{ x },
        y{ y }
    {
    }

    export using FloatPoint = Point<float>;
    export using IntPoint = Point<int>;

    export float distanceBetweenPoints(IntPoint pt1, IntPoint pt2)
    {
        const FloatPoint delta = (pt1 - pt2).toFloat();
        return std::sqrt(delta.lengthSquared());
    }

    export float distanceBetweenPoints(FloatPoint pt1, FloatPoint pt2)
    {
        return std::sqrt((pt1 - pt2).lengthSquared());
    }

    struct FormSpaceTag {};
    struct ControlSpaceTag {};
    template<typename Space>
    struct PointInSpace : public FloatPoint {
        using FloatPoint::FloatPoint;
        // temporary implicit convertor - remove it when the old code that uses IntPoints is cleared.
        PointInSpace(FloatPoint value) : PointInSpace{ value.x, value.y } {}
    };
    export using PointInForm = PointInSpace<FormSpaceTag>;
    export using PointInControl = PointInSpace<ControlSpaceTag>;

    export using IntSize = IntPoint;
    export using FloatSize = FloatPoint;

    export [[nodiscard]] constexpr bool hasArea(const IntSize size)
    {
        return size.x > 0 && size.y > 0;
    }

    export using ScaledPosition = FloatPoint;
    export using ScaledSize = FloatPoint;
    export using ScaledMaxSize = FloatPoint;
    export using ScaledPadding = FloatPoint;
    export using ScaledSpacing = FloatPoint;



}
