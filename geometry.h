#pragma once

#include "mat4.h"
#include <cstddef>
#include <vector>

namespace geometry {

// Егор: точка в трехмерном пространстве — основа модели многогранника.
struct Point {
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
};

// Лаба 9 — Егор — нормаль и UV отдельного угла грани.
struct Corner {
    Point normal; // Нулевая нормаль означает, что её нужно вычислить.
    Point uv;
    bool hasUv = false; // Координаты (0, 0) тоже могут быть заданы в OBJ.
};

// Егор: грань хранит индексы общих вершин, а не их копии.
// При взгляде с лицевой стороны вершины перечислены против часовой стрелки.
struct Polygon {
    std::vector<std::size_t> vertexIndices;
    // Лаба 9 — Егор — атрибуты в том же порядке, что и индексы вершин.
    std::vector<Corner> corners{};
};

// Лаба 9 — Егор — плоские или сглаженные нормали.
enum class NormalMode { Flat, Smooth };

// Егор: многогранник объединяет вершины и грани и предоставляет его центр.
class Polyhedron {
public:
    Polyhedron(std::vector<Point> vertices, std::vector<Polygon> faces);

    const std::vector<Point>& vertices() const noexcept { return vertices_; }
    std::vector<Point>& vertices() noexcept { return vertices_; }
    const std::vector<Polygon>& faces() const noexcept { return faces_; }

    // Центр вычисляется как среднее координат вершин; правильные тела ниже
    // изначально расположены вокруг точки (0, 0, 0).
    Point center() const noexcept;

    // Лилия: аффинные преобразования через матрицы Mat4.
    void applyMatrix(const Mat4& matrix);
    void translate(double dx, double dy, double dz);
    void rotate(double angleRad, char axis);            // 'x' | 'y' | 'z'
    void rotateAroundCenter(double angleRad, char axis);
    void rotateAroundLine(const Point& a, const Point& b, double angleRad);
    void scale(double sx, double sy, double sz);
    void scaleAroundCenter(double sx, double sy, double sz);
    void reflect(const Mat4& reflectionMatrix);

private:
    friend void computeVertexNormals(Polyhedron& model, NormalMode mode, bool preserveExisting);

    std::vector<Point> vertices_;
    std::vector<Polygon> faces_;
};

// Лилия: единичная нормаль по обходу грани, нулевая для вырожденной грани.
Point faceNormal(const Polyhedron& polyhedron, const Polygon& face);

// Лаба 9 — Егор — вычисление нормалей с возможностью сохранить заданные в OBJ.
void computeVertexNormals(Polyhedron& model, NormalMode mode, bool preserveExisting = false);

// Егор: обязательные и бонусные правильные многогранники из лабораторной №6.
enum class RegularSolid {
    Tetrahedron,
    Hexahedron,
    Octahedron,
    Icosahedron,
    Dodecahedron
};

// Егор: создание выбранного многогранника с заданной длиной ребра.
// Длина ребра должна быть конечной и положительной.
// Нормали заданы отдельно для каждой грани, сохраняя острые рёбра при освещении.
Polyhedron makeRegularSolid(RegularSolid solid, double edgeLength = 2.0);

// Лилия: Фигура вращения: образующая (набор точек), ось 'x'|'y'|'z', число разбиений.
Polyhedron makeSolidOfRevolution(const std::vector<Point>& generatrix,
                                  char axis,
                                  int segments);

} // namespace geometry
