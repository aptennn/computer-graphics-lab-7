#pragma once

#include "geometry.h"
#include "projection.h"
#include "lighting.h"

#include <QImage>
#include <QPointF>

#include <vector>

namespace geometry {

// Егор, лабораторная №8: объект сцены для общей растеризации и Z-буфера.
struct RasterObject {
    const Polyhedron* model;
    QRgb color;
};

// Лилия: режим закраски.
enum class ShadingMode { Flat, Gouraud, Phong, Toon };

struct RenderOptions {
    ShadingMode mode = ShadingMode::Flat;
    Light light{};                 
    int toonLevels = 4;            
    bool useVertexNormals = false; 
};

class ZBufferRenderer {
public:
    // Все объекты рисуются в одном буфере глубины; порядок объектов не важен.
    static QImage render(const std::vector<RasterObject>& objects, ProjectionType type,
                         double cameraDistance, QSize size, QPointF origin, double scale);

    static QImage render(const std::vector<RasterObject>& objects,
                         const ProjectionView& frame,
                         QSize size, QPointF origin, double scale, bool cullBackfaces = false);

     // Лилия: расширенная перегрузка с опциями закраски.
    static QImage render(const std::vector<RasterObject>& objects,
                         const ProjectionView& frame,
                         QSize size, QPointF origin, double scale,
                         bool cullBackfaces,
                         const RenderOptions& options);
};

} // namespace geometry
