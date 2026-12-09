#include "uv_mapping.h"

#include <algorithm>
#include <cmath>

namespace geometry {
namespace {

// Простые векторные операции, чтобы не тянуть лишние зависимости.
Point subtract(const Point& a, const Point& b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

double dot(const Point& a, const Point& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

Point cross(const Point& a, const Point& b) {
    return {
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    };
}

double length(const Point& a) {
    return std::sqrt(dot(a, a));
}

// Единичный вектор; для нулевого возвращает нулевой (вырожденный случай).
Point normalize(const Point& a) {
    const double len = length(a);
    if (len < 1e-12) return {};
    return {a.x / len, a.y / len, a.z / len};
}

// Все ли углы грани уже имеют UV из OBJ.
bool hasCompleteUv(const Polygon& face) {
    if (face.corners.empty() || face.corners.size() != face.vertexIndices.size()) {
        return false;
    }
    for (const Corner& corner : face.corners) {
        if (!corner.hasUv) return false;
    }
    return true;
}

// Раскладка одной грани: своя ортонормированная пара осей в плоскости грани.
bool unwrapFace(const Polyhedron& model, Polygon& face) {
    if (face.vertexIndices.size() < 3) return false;

    // Нормали и UV хранятся в углах: дополняем список, не теряя нормали.
    face.corners.resize(face.vertexIndices.size());

    const Point& origin = model.vertices()[face.vertexIndices[0]];
    const Point& next = model.vertices()[face.vertexIndices[1]];
    const Point normal = faceNormal(model, face);

    // U — вдоль первого ребра, V — перпендикулярно ему в плоскости грани.
    const Point uAxis = normalize(subtract(next, origin));
    const Point vAxis = normalize(cross(normal, uAxis));
    if (length(uAxis) < 0.5 || length(vAxis) < 0.5) {
        return false; // вырожденная грань: UV не задаём
    }

    std::vector<double> uValues, vValues;
    uValues.reserve(face.vertexIndices.size());
    vValues.reserve(face.vertexIndices.size());
    for (std::size_t index : face.vertexIndices) {
        const Point offset = subtract(model.vertices()[index], origin);
        uValues.push_back(dot(offset, uAxis));
        vValues.push_back(dot(offset, vAxis));
    }

    // Нормируем на габариты грани: крайние точки получают 0 и 1,
    // поэтому каждая грань независимо натягивает всю текстуру.
    const double uMin = *std::min_element(uValues.begin(), uValues.end());
    const double uMax = *std::max_element(uValues.begin(), uValues.end());
    const double vMin = *std::min_element(vValues.begin(), vValues.end());
    const double vMax = *std::max_element(vValues.begin(), vValues.end());
    const double uRange = uMax - uMin;
    const double vRange = vMax - vMin;
    if (uRange < 1e-9 || vRange < 1e-9) return false;

    for (std::size_t j = 0; j < face.corners.size(); ++j) {
        Corner& corner = face.corners[j];
        corner.uv = {(uValues[j] - uMin) / uRange,
                     (vValues[j] - vMin) / vRange,
                     0.0};
        corner.hasUv = true;
        // corner.normal не трогаем: его могли задать в OBJ.
    }
    return true;
}

// Плоская развёртка одной грани по её доминирующей оси нормали.
bool projectFace(const Polyhedron& model, Polygon& face,
                 double minX, double maxX, double minY, double maxY, double minZ, double maxZ) {
    if (face.vertexIndices.size() < 3) return false;
    face.corners.resize(face.vertexIndices.size());

    const Point normal = faceNormal(model, face);
    const double ax = std::abs(normal.x);
    const double ay = std::abs(normal.y);
    const double az = std::abs(normal.z);

    // Ось, вдоль которой нормаль смотрит сильнее всего, «смотрит» на нас.
    int axis = 0;
    if (ay > ax && ay >= az) axis = 1;
    else if (az > ax && az > ay) axis = 2;

    for (std::size_t j = 0; j < face.corners.size(); ++j) {
        const Point& p = model.vertices()[face.vertexIndices[j]];

        double u = 0.0;
        double v = 0.0;
        if (axis == 0) {       // смотрим вдоль X: текстурная плоскость YZ
            u = (p.y - minY) / std::max(maxY - minY, 1e-9);
            v = (p.z - minZ) / std::max(maxZ - minZ, 1e-9);
        } else if (axis == 1) { // вдоль Y: плоскость XZ
            u = (p.x - minX) / std::max(maxX - minX, 1e-9);
            v = (p.z - minZ) / std::max(maxZ - minZ, 1e-9);
        } else {                // вдоль Z: плоскость XY
            u = (p.x - minX) / std::max(maxX - minX, 1e-9);
            v = (p.y - minY) / std::max(maxY - minY, 1e-9);
        }

        face.corners[j].uv = {u, v, 0.0};
        face.corners[j].hasUv = true;
    }
    return true;
}

// Габариты всей модели — общие для плоской развёртки.
struct Bounds {
    double minX = 0, maxX = 0, minY = 0, maxY = 0, minZ = 0, maxZ = 0;
};

Bounds modelBounds(const Polyhedron& model) {
    Bounds bounds;
    const std::vector<Point>& vertices = model.vertices();
    if (vertices.empty()) return bounds;
    bounds.minX = bounds.maxX = vertices[0].x;
    bounds.minY = bounds.maxY = vertices[0].y;
    bounds.minZ = bounds.maxZ = vertices[0].z;
    for (const Point& p : vertices) {
        bounds.minX = std::min(bounds.minX, p.x);
        bounds.maxX = std::max(bounds.maxX, p.x);
        bounds.minY = std::min(bounds.minY, p.y);
        bounds.maxY = std::max(bounds.maxY, p.y);
        bounds.minZ = std::min(bounds.minZ, p.z);
        bounds.maxZ = std::max(bounds.maxZ, p.z);
    }
    return bounds;
}

} // namespace

Polyhedron withFaceUv(const Polyhedron& model) {
    std::vector<Polygon> faces = model.faces();
    for (Polygon& face : faces) unwrapFace(model, face);
    // Конструктор полиэдра принимает вершины и грани по значению — так мы
    // получаем новую модель с UV, не меняя исходную.
    return Polyhedron(model.vertices(), std::move(faces));
}

Polyhedron withFaceUvIfMissing(const Polyhedron& model) {
    std::vector<Polygon> faces = model.faces();
    for (Polygon& face : faces) {
        if (!hasCompleteUv(face)) unwrapFace(model, face);
    }
    return Polyhedron(model.vertices(), std::move(faces));
}

Polyhedron withPlanarUv(const Polyhedron& model) {
    const Bounds bounds = modelBounds(model);
    std::vector<Polygon> faces = model.faces();
    for (Polygon& face : faces) {
        projectFace(model, face, bounds.minX, bounds.maxX,
                    bounds.minY, bounds.maxY, bounds.minZ, bounds.maxZ);
    }
    return Polyhedron(model.vertices(), std::move(faces));
}

} // namespace geometry