#include "zbuffer_renderer.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace geometry {
namespace {

// 1.2: вершина с атрибутами, интерполируемыми перспективно-корректно.
struct RasterVertex {
    double x = 0, y = 0;      // экран
    double cx = 0, cy = 0, cz = 0; // точка в системе камеры
    double invW = 1.0;
    double u = 0, v = 0;
    double nx = 0, ny = 0, nz = 1;
    double r = 0, g = 0, b = 0;
    bool hasUv = false;
};

double cross2(const RasterVertex& a, const RasterVertex& b, const RasterVertex& c) {
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

inline double perspInterp(double u, double v, double w,
                          double a, double b, double c,
                          double invWsum) {
    return (u * a + v * b + w * c) / invWsum;
}

// Near-clipping с интерполяцией всех атрибутов.
std::vector<RasterVertex> clipNearPlane(const std::vector<RasterVertex>& polygon, double nearZ) {
    std::vector<RasterVertex> result;
    if (polygon.empty()) return result;
    RasterVertex previous = polygon.back();
    bool previousInside = previous.cz <= nearZ;
    for (const RasterVertex& current : polygon) {
        const bool inside = current.cz <= nearZ;
        if (inside != previousInside) {
            const double t = (nearZ - previous.cz) / (current.cz - previous.cz);
            RasterVertex hit;
            hit.cx = previous.cx + t * (current.cx - previous.cx);
            hit.cy = previous.cy + t * (current.cy - previous.cy);
            hit.cz = nearZ;
            hit.invW = previous.invW + t * (current.invW - previous.invW);
            hit.u = previous.u + t * (current.u - previous.u);
            hit.v = previous.v + t * (current.v - previous.v);
            hit.nx = previous.nx + t * (current.nx - previous.nx);
            hit.ny = previous.ny + t * (current.ny - previous.ny);
            hit.nz = previous.nz + t * (current.nz - previous.nz);
            hit.r = previous.r + t * (current.r - previous.r);
            hit.g = previous.g + t * (current.g - previous.g);
            hit.b = previous.b + t * (current.b - previous.b);
            hit.hasUv = previous.hasUv && current.hasUv;
            result.push_back(hit);
        }
        if (inside) result.push_back(current);
        previous = current;
        previousInside = inside;
    }
    return result;
}

// Выбор цвета фрагмента по режиму
QRgb shadeFragment(const RasterVertex& frag, const RasterObject& object,
                   const RenderOptions& opt) {
    switch (opt.mode) {
    case ShadingMode::Flat:
        return object.color;
    case ShadingMode::Gouraud: {
        const int r = static_cast<int>(std::lround(std::clamp(frag.r, 0.0, 255.0)));
        const int g = static_cast<int>(std::lround(std::clamp(frag.g, 0.0, 255.0)));
        const int b = static_cast<int>(std::lround(std::clamp(frag.b, 0.0, 255.0)));
        return qRgba(r, g, b, qAlpha(object.color));
    }
    case ShadingMode::Phong:
    case ShadingMode::Toon: {
        const geometry::Point n{frag.nx, frag.ny, frag.nz};
        const geometry::Point p{frag.cx, frag.cy, frag.cz};
        if (opt.mode == ShadingMode::Phong)
            return lighting::lambertColor(n, p, opt.light, object.color);
        return lighting::toonColor(n, p, opt.light, object.color, opt.toonLevels);
    }
    case ShadingMode::Texture: {
        // Лаба 9 — Михаил — выборка текстуры по интерполированным UV.
        // Нет текстуры или UV — плоский цвет вместо ошибки.
        if (object.texture == nullptr || !frag.hasUv) return object.color;
        const QColor color = object.texture->sample(frag.u, frag.v);
        return qRgba(color.red(), color.green(), color.blue(), qAlpha(object.color));
    }
    }
    return object.color;
}

void drawTriangle(const RasterVertex& a, const RasterVertex& b, const RasterVertex& c,
                  const RasterObject& object, const RenderOptions& opt,
                  QImage& image, std::vector<double>& zbuffer, bool perspective) {
    const double area = cross2(a, b, c);
    if (!std::isfinite(area) || std::abs(area) < 1e-12) return;
    const double left = std::min({a.x, b.x, c.x}) - 0.5;
    const double right = std::max({a.x, b.x, c.x}) - 0.5;
    const double top = std::min({a.y, b.y, c.y}) - 0.5;
    const double bottom = std::max({a.y, b.y, c.y}) - 0.5;
    if (!std::isfinite(left) || !std::isfinite(right) || !std::isfinite(top) ||
        !std::isfinite(bottom) || right < 0 || bottom < 0 ||
        left >= image.width() || top >= image.height()) return;
    const int minX = static_cast<int>(std::ceil(std::max(0.0, left)));
    const int maxX = static_cast<int>(std::floor(std::min(double(image.width() - 1), right)));
    const int minY = static_cast<int>(std::ceil(std::max(0.0, top)));
    const int maxY = static_cast<int>(std::floor(std::min(double(image.height() - 1), bottom)));
    if (minX > maxX || minY > maxY) return;

    for (int y = minY; y <= maxY; ++y) {
        auto* pixels = reinterpret_cast<QRgb*>(image.scanLine(y));
        for (int x = minX; x <= maxX; ++x) {
            RasterVertex pixel;
            pixel.x = double(x) + 0.5;
            pixel.y = double(y) + 0.5;
            const double u = cross2(b, c, pixel) / area;
            const double v = cross2(c, a, pixel) / area;
            const double w = 1.0 - u - v;
            if (u < -1e-10 || v < -1e-10 || w < -1e-10) continue;

            const double invWsum = u * a.invW + v * b.invW + w * c.invW;
            if (invWsum <= 0.0) continue;

            const double z = perspective
                ? (u * a.cz * a.invW + v * b.cz * b.invW + w * c.cz * c.invW) / invWsum
                : u * a.cz + v * b.cz + w * c.cz;
            const double depth = -z;
            const std::size_t index = static_cast<std::size_t>(y) * image.width() + x;
            if (depth < zbuffer[index]) {
                zbuffer[index] = depth;

                RasterVertex frag;
                frag.cz = z;
                frag.invW = invWsum;
                auto interp = [&](double av, double bv, double cv) {
                    return perspective
                        ? perspInterp(u, v, w, av * a.invW, bv * b.invW, cv * c.invW, invWsum)
                        : (u * av + v * bv + w * cv);
                };
                frag.cx = interp(a.cx, b.cx, c.cx);
                frag.cy = interp(a.cy, b.cy, c.cy);
                frag.u = interp(a.u, b.u, c.u);
                frag.v = interp(a.v, b.v, c.v);
                frag.nx = interp(a.nx, b.nx, c.nx);
                frag.ny = interp(a.ny, b.ny, c.ny);
                frag.nz = interp(a.nz, b.nz, c.nz);
                const double nlen = std::sqrt(frag.nx*frag.nx + frag.ny*frag.ny + frag.nz*frag.nz);
                if (nlen > 1e-12) { frag.nx /= nlen; frag.ny /= nlen; frag.nz /= nlen; }
                frag.r = interp(a.r, b.r, c.r);
                frag.g = interp(a.g, b.g, c.g);
                frag.b = interp(a.b, b.b, c.b);
                frag.hasUv = a.hasUv && b.hasUv && c.hasUv;

                pixels[x] = shadeFragment(frag, object, opt);
            }
        }
    }
}

// Ear clipping с переносом атрибутов (RasterVertex).
void drawPolygon(const std::vector<RasterVertex>& vertices, const RasterObject& object,
                 const RenderOptions& opt, QImage& image,
                 std::vector<double>& zbuffer, bool perspective) {
    if (vertices.size() < 3) return;
    double signedArea = 0;
    for (std::size_t i = 0; i < vertices.size(); ++i) {
        const auto& a = vertices[i];
        const auto& b = vertices[(i + 1) % vertices.size()];
        signedArea += a.x * b.y - b.x * a.y;
    }
    if (std::abs(signedArea) < 1e-12) return;
    const double direction = signedArea > 0 ? 1.0 : -1.0;
    std::vector<std::size_t> remaining(vertices.size());
    for (std::size_t i = 0; i < remaining.size(); ++i) remaining[i] = i;
    while (remaining.size() > 3) {
        bool found = false;
        for (std::size_t i = 0; i < remaining.size(); ++i) {
            const std::size_t p = remaining[(i + remaining.size() - 1) % remaining.size()];
            const std::size_t q = remaining[i];
            const std::size_t r = remaining[(i + 1) % remaining.size()];
            if (direction * cross2(vertices[p], vertices[q], vertices[r]) <= 1e-12) continue;
            bool containsVertex = false;
            for (std::size_t candidate : remaining) {
                if (candidate == p || candidate == q || candidate == r) continue;
                const auto& point = vertices[candidate];
                if (direction * cross2(vertices[p], vertices[q], point) >= -1e-12 &&
                    direction * cross2(vertices[q], vertices[r], point) >= -1e-12 &&
                    direction * cross2(vertices[r], vertices[p], point) >= -1e-12) {
                    containsVertex = true;
                    break;
                }
            }
            if (containsVertex) continue;
            drawTriangle(vertices[p], vertices[q], vertices[r], object, opt,
                         image, zbuffer, perspective);
            remaining.erase(remaining.begin() + static_cast<std::ptrdiff_t>(i));
            found = true;
            break;
        }
        if (!found) return;
    }
    drawTriangle(vertices[remaining[0]], vertices[remaining[1]], vertices[remaining[2]],
                 object, opt, image, zbuffer, perspective);
}

} // namespace

QImage ZBufferRenderer::render(const std::vector<RasterObject>& objects,
                               ProjectionType type, double cameraDistance,
                               QSize size, QPointF origin, double scale) {
    RenderOptions opt; // Flat — lab8-поведение
    return render(objects, Projection::fixedView(type, cameraDistance),
                  size, origin, scale, false, opt);
}

QImage ZBufferRenderer::render(const std::vector<RasterObject>& objects,
                               const ProjectionView& frame,
                               QSize size, QPointF origin, double scale,
                               bool cullBackfaces) {
    RenderOptions opt;
    return render(objects, frame, size, origin, scale, cullBackfaces, opt);
}

QImage ZBufferRenderer::render(const std::vector<RasterObject>& objects,
                               const ProjectionView& frame,
                               QSize size, QPointF origin, double scale,
                               bool cullBackfaces,
                               const RenderOptions& options) {
    if (size.width() <= 0 || size.height() <= 0) return {};

    QImage image(size, QImage::Format_RGB32);
    image.fill(Qt::white);
    std::vector<double> zbuffer(
        static_cast<std::size_t>(size.width()) * size.height(),
        std::numeric_limits<double>::infinity());

    const Mat4& view = frame.view;
    const Mat4& projection = frame.projection;
    const bool perspective = frame.type == ProjectionType::Perspective;
    const double cameraDistance = frame.cameraDistance;

    const Mat4 normalMat = view.normalMatrix();

    RenderOptions cameraOptions = options;
    cameraOptions.light.position = view.transformPoint(options.light.position);

    for (const RasterObject& object : objects) {
        if (!object.model) continue;
        const Polyhedron& model = *object.model;

        // Нормали вершин 
        Polyhedron normalSource = model;
        if (options.useVertexNormals) {
            computeVertexNormals(normalSource, NormalMode::Smooth, true);
        }

        std::vector<Point> cameraVertices;
        cameraVertices.reserve(model.vertices().size());
        for (const Point& vertex : model.vertices())
            cameraVertices.push_back(view.transformPoint(vertex));

        const bool gouraud = options.mode == ShadingMode::Gouraud;

        for (std::size_t fi = 0; fi < model.faces().size(); ++fi) {
            const Polygon& face = model.faces()[fi];
            if (cullBackfaces && !Projection::isFrontFacing(
                    view.transformVector(faceNormal(model, face)),
                    cameraVertices[face.vertexIndices.front()], frame)) {
                continue;
            }

            std::vector<RasterVertex> polygon;
            polygon.reserve(face.vertexIndices.size());
            for (std::size_t j = 0; j < face.vertexIndices.size(); ++j) {
                const std::size_t index = face.vertexIndices[j];
                const Point& cp = cameraVertices[index];
                const Point wp = model.vertices()[index];

                // Нормаль
                Point worldNormal = faceNormal(model, face);
                if (options.useVertexNormals) {
                    if (j < face.corners.size()) {
                        const Point& cn = face.corners[j].normal;
                        if (cn.x != 0.0 || cn.y != 0.0 || cn.z != 0.0) worldNormal = cn;
                    } else if (fi < normalSource.faces().size() &&
                               j < normalSource.faces()[fi].corners.size()) {
                        const Point& cn = normalSource.faces()[fi].corners[j].normal;
                        if (cn.x != 0.0 || cn.y != 0.0 || cn.z != 0.0) worldNormal = cn;
                    }
                }
                Point cn3 = normalMat.transformVector(worldNormal);
                const double nl = std::hypot(cn3.x, cn3.y, cn3.z);
                if (nl > 1e-12) { cn3.x /= nl; cn3.y /= nl; cn3.z /= nl; }

                const bool hasUv = j < face.corners.size() && face.corners[j].hasUv;
                const double uu = hasUv ? face.corners[j].uv.x : 0.0;
                const double vv = hasUv ? face.corners[j].uv.y : 0.0;

                double vr = qRed(object.color), vg = qGreen(object.color), vb = qBlue(object.color);
                if (gouraud) {
                    // Гуро: цвет в вершине (ламберт в мире).
                    const QRgb c = lighting::lambertColor(worldNormal, wp,
                                                          options.light, object.color);
                    vr = qRed(c); vg = qGreen(c); vb = qBlue(c);
                }

                RasterVertex rv;
                rv.cx = cp.x; rv.cy = cp.y; rv.cz = cp.z;
                rv.invW = perspective ? 1.0 / (1.0 - cp.z / cameraDistance) : 1.0;
                rv.u = uu; rv.v = vv; rv.hasUv = hasUv;
                rv.nx = cn3.x; rv.ny = cn3.y; rv.nz = cn3.z;
                rv.r = vr; rv.g = vg; rv.b = vb;
                polygon.push_back(rv);
            }

            if (perspective) polygon = clipNearPlane(polygon, 0.99 * cameraDistance);
            if (polygon.size() < 3) continue;

            // Проекция камерных точек в экран.
            for (RasterVertex& rv : polygon) {
                const Point s = projection.transformPoint({rv.cx, rv.cy, rv.cz});
                rv.x = origin.x() + s.x * scale;
                rv.y = origin.y() - s.y * scale;
            }
            if (std::any_of(polygon.begin(), polygon.end(), [](const RasterVertex& v) {
                    return !std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.invW);
                })) continue;

            drawPolygon(polygon, object, cameraOptions, image, zbuffer, perspective);
        }
    }
    return image;
}

} // namespace geometry