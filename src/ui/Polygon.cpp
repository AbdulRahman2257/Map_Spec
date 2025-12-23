#include "Map_Spec/ui/Polygon.h"
#include <QPainter>
#include <QDebug>

namespace Map_Spec {
namespace ui {

Polygon::Polygon(QCustomPlot* parentPlot)
    : QCPAbstractItem(parentPlot)
    , m_pen(Qt::blue, 2)
    , m_brush(Qt::NoBrush)
    , m_closed(false)
{
    setSelectable(true);
}

Polygon::~Polygon()
{
}

void Polygon::addVertex(const QPointF& point)
{
    m_vertices.append(point);
}

void Polygon::setVertices(const QVector<QPointF>& vertices)
{
    m_vertices = vertices;
}

void Polygon::clearVertices()
{
    m_vertices.clear();
}

void Polygon::setPen(const QPen& pen)
{
    m_pen = pen;
}

void Polygon::setBrush(const QBrush& brush)
{
    m_brush = brush;
}

void Polygon::setClosed(bool closed)
{
    m_closed = closed;
}

double Polygon::selectTest(const QPointF& pos, bool onlySelectable, QVariant* details) const
{
    Q_UNUSED(details);

    if (onlySelectable && !mSelectable)
        return -1;

    if (m_vertices.size() < 2)
        return -1;

    QCPAxis* keyAxis = mParentPlot->xAxis;
    QCPAxis* valueAxis = mParentPlot->yAxis;

    if (!keyAxis || !valueAxis)
        return -1;

    QPointF pixelPos(keyAxis->coordToPixel(pos.x()),
                     valueAxis->coordToPixel(pos.y()));

    double minDist = std::numeric_limits<double>::max();

    for (int i = 0; i < m_vertices.size() - 1; ++i) {
        QPointF p1(keyAxis->coordToPixel(m_vertices[i].x()),
                   valueAxis->coordToPixel(m_vertices[i].y()));
        QPointF p2(keyAxis->coordToPixel(m_vertices[i + 1].x()),
                   valueAxis->coordToPixel(m_vertices[i + 1].y()));

        double dist = distanceToLine(pixelPos, p1, p2);
        minDist = qMin(minDist, dist);
    }

    if (m_closed && m_vertices.size() >= 3) {
        QPointF p1(keyAxis->coordToPixel(m_vertices.last().x()),
                   valueAxis->coordToPixel(m_vertices.last().y()));
        QPointF p2(keyAxis->coordToPixel(m_vertices.first().x()),
                   valueAxis->coordToPixel(m_vertices.first().y()));
        double dist = distanceToLine(pixelPos, p1, p2);
        minDist = qMin(minDist, dist);
    }

    return minDist;
}

void Polygon::draw(QCPPainter* painter)
{
    if (m_vertices.size() < 2)
        return;

    painter->setPen(m_pen);
    painter->setBrush(m_brush);

    QCPAxis* keyAxis = mParentPlot->xAxis;
    QCPAxis* valueAxis = mParentPlot->yAxis;

    if (!keyAxis || !valueAxis)
        return;

    // Convert vertices to pixel coordinates
    QVector<QPointF> pixelPoints;
    for (const QPointF& vertex : m_vertices) {
        double pixelX = keyAxis->coordToPixel(vertex.x());
        double pixelY = valueAxis->coordToPixel(vertex.y());
        pixelPoints.append(QPointF(pixelX, pixelY));
    }

    if (m_closed && m_vertices.size() >= 3) {
        painter->drawPolygon(pixelPoints.data(), pixelPoints.size());
    } else {
        painter->drawPolyline(pixelPoints.data(), pixelPoints.size());

        for (const QPointF& pixel : pixelPoints) {
            painter->setBrush(m_pen.color());
            painter->drawEllipse(pixel, 4, 4);
        }
    }
}

QPointF Polygon::anchorPixelPosition(int anchorId) const
{
    if (anchorId >= 0 && anchorId < m_vertices.size()) {
        QCPAxis* keyAxis = mParentPlot->xAxis;
        QCPAxis* valueAxis = mParentPlot->yAxis;

        if (keyAxis && valueAxis) {
            double pixelX = keyAxis->coordToPixel(m_vertices[anchorId].x());
            double pixelY = valueAxis->coordToPixel(m_vertices[anchorId].y());
            return QPointF(pixelX, pixelY);
        }
    }
    return QPointF(0, 0);
}

double Polygon::distanceToLine(const QPointF& point, const QPointF& lineStart, const QPointF& lineEnd) const
{
    QPointF line = lineEnd - lineStart;
    double lineLengthSquared = line.x() * line.x() + line.y() * line.y();

    if (lineLengthSquared < 1e-6)
        return QLineF(point, lineStart).length();

    double t = qMax(0.0, qMin(1.0, QPointF::dotProduct(point - lineStart, line) / lineLengthSquared));
    QPointF projection = lineStart + t * line;

    return QLineF(point, projection).length();
}

} // namespace ui
} // namespace Map_Spec
