export module ClaFi.Core.Foundation.Fit;

import ClaFi.StdLib;

namespace ClaFi
{
    // Current and minimum widths used when fitting items into the available space.
    export struct WidthMetrics
    {
        float width;
        float minWidth{ 0.0f };
    };

    export class IFittable
    {
    public:
        virtual ~IFittable() {}
        virtual WidthMetrics widthMetrics() const = 0;
        // Reduces the item's width by the given amount and updates any affected containers.
        virtual void reduceWidthBy(float value) = 0;
    };

    export class IFittableListBase
    {
    public:
        virtual ~IFittableListBase() {}
        virtual WidthMetrics widthMetrics() const = 0;
    };

    export class IFittableList : public IFittableListBase
    {
    public:
        using FittableFunc = std::function<void(IFittable&)>;
    public:
        virtual ~IFittableList() {}
    public:
        virtual void traverseFittables(const FittableFunc) = 0;
        void shrinkBy(float width);   // the widest come down to one common width
    };
}
