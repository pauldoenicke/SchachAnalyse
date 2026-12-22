// SPDX-License-Identifier: GPL-3.0-or-later
#include "pieces/drawing_effort.h"

#include <QPaintDevice>
#include <QPaintEngine>
#include <QPainter>
#include <QPainterPath>
#include <QSvgRenderer>

namespace {

constexpr int kSize = 400;
// Measured with crossing lines, round corners and a wide pen
constexpr double kOutlineFactor = 3.5;

// Adds up lengths instead of drawing.
class MeasuringEngine : public QPaintEngine
{
public:
    MeasuringEngine() : QPaintEngine(QPaintEngine::AllFeatures) {}

    double effort() const { return effort_; }

    bool begin(QPaintDevice *) override { return true; }
    bool end() override { return true; }
    Type type() const override { return QPaintEngine::User; }
    void drawPixmap(const QRectF &, const QPixmap &, const QRectF &) override {}

    void updateState(const QPaintEngineState &state) override
    {
        if (state.state() & QPaintEngine::DirtyPen)
            outline_ = state.pen().style() != Qt::NoPen;
        if (state.state() & QPaintEngine::DirtyBrush)
            area_ = state.brush().style() != Qt::NoBrush;
        if (state.state() & QPaintEngine::DirtyTransform)
            transform_ = state.transform();
    }

    void drawPath(const QPainterPath &path) override
    {
        effort_ += transform_.map(path).length() * ((area_ ? 1 : 0) + (outline_ ? kOutlineFactor : 0));
    }

    void drawPolygon(const QPointF *points, int count, PolygonDrawMode) override
    {
        QPainterPath path;
        path.addPolygon(QPolygonF(QList<QPointF>(points, points + count)));
        drawPath(path);
    }

private:
    double effort_ = 0;
    bool outline_ = true;
    bool area_ = false;
    QTransform transform_;
};

class MeasuringDevice : public QPaintDevice
{
public:
    QPaintEngine *paintEngine() const override { return &engine_; }
    double effort() const { return engine_.effort(); }

protected:
    int metric(PaintDeviceMetric metric) const override
    {
        switch (metric) {
        case PdmWidth:
        case PdmHeight: return kSize;
        case PdmDepth: return 32;
        case PdmDpiX:
        case PdmDpiY:
        case PdmPhysicalDpiX:
        case PdmPhysicalDpiY: return 96;
        case PdmDevicePixelRatio: return 1;
        default: return QPaintDevice::metric(metric);
        }
    }

private:
    mutable MeasuringEngine engine_;
};

} // namespace

double drawingEffort(QSvgRenderer &svg)
{
    MeasuringDevice device;
    QPainter painter(&device);
    svg.render(&painter, QRectF(0, 0, kSize, kSize));
    painter.end();
    return device.effort();
}
