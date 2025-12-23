#ifndef Map_Spec_UI_POLYGON_H
#define Map_Spec_UI_POLYGON_H

#include "qcustomplot.h"
#include <QVector>
#include <QPointF>

namespace Map_Spec {
namespace ui {

class Polygon : public QCPAbstractItem
{
    Q_OBJECT

public:
    explicit Polygon(QCustomPlot* parentPlot);
    virtual ~Polygon();

    // Vertex management
    void addVertex(const QPointF& point);
    void setVertices(const QVector<QPointF>& vertices);
    QVector<QPointF> vertices() const { return m_vertices; }
    void clearVertices();
    int vertexCount() const { return m_vertices.size(); }

    // Appearance
    void setPen(const QPen& pen);
    void setBrush(const QBrush& brush);
    QPen pen() const { return m_pen; }
    QBrush brush() const { return m_brush; }

    // Closed state
    void setClosed(bool closed);
    bool isClosed() const { return m_closed; }

    // QCPAbstractItem interface
    virtual double selectTest(const QPointF& pos, bool onlySelectable, QVariant* details = nullptr) const override;

protected:
    virtual void draw(QCPPainter* painter) override;
    virtual QPointF anchorPixelPosition(int anchorId) const override;

private:
    QVector<QPointF> m_vertices;
    QPen m_pen;
    QBrush m_brush;
    bool m_closed;

    // Helper method
    double distanceToLine(const QPointF& point, const QPointF& lineStart, const QPointF& lineEnd) const;
};

} // namespace ui
} // namespace Map_Spec

#endif // Map_Spec_UI_POLYGON_H
