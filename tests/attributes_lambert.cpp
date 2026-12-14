#include "geometry.h"
#include "lighting.h"
#include "obj_io.h"

#include <cmath>
#include <iostream>
#include <sstream>
#include <stdexcept>

namespace {

using namespace geometry;

void require(bool condition, const char* message) {
    if (!condition) throw std::runtime_error(message);
}

bool near(double actual, double expected) {
    return std::abs(actual - expected) < 1e-10;
}

bool samePoint(const Point& a, const Point& b) {
    return near(a.x, b.x) && near(a.y, b.y) && near(a.z, b.z);
}

// Лаба 9 — Егор — проверка плоских и сглаженных нормалей.
void testRegularSolidSharpNormals() {
    for (auto solid : {RegularSolid::Tetrahedron, RegularSolid::Hexahedron,
                       RegularSolid::Octahedron, RegularSolid::Icosahedron,
                       RegularSolid::Dodecahedron}) {
        auto model = makeRegularSolid(solid);
        const auto checkNormals = [&] {
            for (const auto& face : model.faces()) {
                require(face.corners.size() == face.vertexIndices.size(),
                        "Regular solid has no explicit corner normals");
                const Point expected = faceNormal(model, face);
                for (const auto& corner : face.corners) {
                    require(samePoint(corner.normal, expected),
                            "Regular solid smoothed an edge between its faces");
                }
            }
        };
        checkNormals();
        model.scale(2, 1, 3);
        model.rotate(0.7, 'y');
        model.reflect(Mat4::reflectionYZ());
        checkNormals();
    }
}

void testGeneratedNormals() {
    auto cube = makeRegularSolid(RegularSolid::Hexahedron);
    computeVertexNormals(cube, NormalMode::Flat);
    for (const auto& face : cube.faces()) {
        const Point expected = faceNormal(cube, face);
        for (const auto& corner : face.corners) {
            require(samePoint(corner.normal, expected), "Flat normal differs from face normal");
        }
    }

    computeVertexNormals(cube, NormalMode::Smooth);
    const double component = 1.0 / std::sqrt(3.0);
    for (const auto& face : cube.faces()) {
        for (std::size_t i = 0; i < face.vertexIndices.size(); ++i) {
            const auto& p = cube.vertices()[face.vertexIndices[i]];
            const auto& n = face.corners[i].normal;
            require(samePoint(n, {p.x * component, p.y * component, p.z * component}),
                    "Smooth cube normal does not average the adjacent faces");
        }
    }
}

// Лаба 9 — Егор — проверка преобразования нормалей и порядка UV.
void testTransformedNormals() {
    Polyhedron model({{0, 0, 0}, {1, 0, 1}, {0, 1, 0}},
                     {{{0, 1, 2}, {{{}, {0, 0, 0}, true},
                                    {{}, {1, 0, 0}, true},
                                    {{}, {0, 1, 0}, true}}}});
    computeVertexNormals(model, NormalMode::Flat);
    const Point initial = model.faces()[0].corners[0].normal;
    model.translate(7, -4, 2);
    require(samePoint(model.faces()[0].corners[0].normal, initial), "Translation changed normal");

    model.scale(2, 1, 3);
    const auto& face = model.faces()[0];
    require(samePoint(face.corners[0].normal, faceNormal(model, face)),
            "Normal is wrong after non-uniform scaling");

    model.reflect(Mat4::reflectionYZ());
    require(face.vertexIndices.front() == 2 && samePoint(face.corners.front().uv, {0, 1, 0}),
            "Reflection detached UVs from their vertices");
    require(samePoint(face.corners.front().normal, faceNormal(model, face)),
            "Reflection changed normal orientation relative to face");

    model.scale(0, 1, 1);
    require(samePoint(face.corners.front().normal, {}), "Singular transform needs a normal fallback");
}

// Лаба 9 — Егор — проверка OBJ с разными индексами и швом UV.
void testObjAttributes() {
    std::istringstream input(
        "v 0 0 0\nv 1 0 0\nv 0 1 0\nv 0 0 1\n"
        "vt 0 0\nvt 0.75 0.25 0.5\nvn 0 0 -2\nvn 0 1 0\n"
        "f 1/1/1 2/-1/-2 3//1\nf -4/-1 -1//-1 -3\nf 1 2 3\n");
    const auto model = readObj(input);
    const Corner& first = model.faces()[0].corners[0];
    const Corner& seam = model.faces()[1].corners[0];
    require(first.hasUv && samePoint(first.uv, {}) && samePoint(first.normal, {0, 0, -2}),
            "OBJ lost an explicit zero UV or changed an imported normal");
    require(seam.hasUv && samePoint(seam.uv, {0.75, 0.25, 0.5}),
            "A shared vertex lost its separate UV at a seam");
    require(!model.faces()[0].corners[2].hasUv && model.faces()[2].corners.empty(),
            "Missing attributes were not distinguished from zero UV");

    std::ostringstream saved;
    writeObj(saved, model);
    std::istringstream copy(saved.str());
    auto restored = readObj(copy);
    for (std::size_t i = 0; i < model.faces().size(); ++i) {
        const auto& before = model.faces()[i];
        const auto& after = restored.faces()[i];
        require(before.vertexIndices == after.vertexIndices && before.corners.size() == after.corners.size(),
                "OBJ round trip changed face structure");
        for (std::size_t j = 0; j < before.corners.size(); ++j) {
            const Corner& a = before.corners[j];
            const Corner& b = after.corners[j];
            require(a.hasUv == b.hasUv && samePoint(a.uv, b.uv) && samePoint(a.normal, b.normal),
                    "OBJ round trip changed corner attributes");
        }
    }

    computeVertexNormals(restored, NormalMode::Smooth, true);
    require(samePoint(restored.faces()[0].corners[0].normal, {0, 0, -2}),
            "Filling missing normals overwrote an OBJ normal");
    require(samePoint(restored.faces()[1].corners[0].uv, seam.uv) &&
            !samePoint(restored.faces()[1].corners[0].normal, {}),
            "Filling missing normals lost UV or failed to assign a normal");
}

// Лаба 9 — Егор — проверка ошибок ссылок на OBJ-атрибуты.
void testInvalidObjReferences() {
    for (const char* face : {"f 1/2 2 3\n", "f 1//-2 2 3\n", "f 1/1/1/1 2 3\n"}) {
        std::istringstream input(std::string("v 0 0 0\nv 1 0 0\nv 0 1 0\nvt 0 0\nvn 0 0 1\n") + face);
        try {
            (void)readObj(input);
        } catch (const std::runtime_error&) {
            continue;
        }
        throw std::runtime_error("Invalid OBJ attribute reference was accepted");
    }
}

// Лаба 9 — Егор — проверка углов падения света и цвета вершины.
void testLambert() {
    using lighting::lambertFactor;
    const Point p{3, 5, 1};
    const Point n{0, 0, 2};
    const Light light{{3, 5, 11}, 0.2, 0.8};
    require(near(lambertFactor(n, p, light), 1.0), "Lambert at 0 degrees is wrong");
    require(near(lambertFactor({std::sqrt(3.0), 0, 1}, p, light), 0.6),
            "Lambert at 60 degrees is wrong");
    require(near(lambertFactor({1, 0, 0}, p, light), 0.2), "Lambert at 90 degrees is wrong");
    const Light behind{{3, 5, -4}, 0.2, 0.8};
    require(near(lambertFactor(n, p, behind), 0.2), "Back light contributes diffuse intensity");
    require(near(lambertFactor({}, p, light), 0.2), "Zero normal must use ambient light");
    require(near(lambertFactor(n, light.position, light), 0.2),
            "A coincident light source must use ambient light");
    require(lighting::lambertColor(n, p, behind, qRgba(200, 125, 50, 180)) == qRgba(40, 25, 10, 180),
            "Lambert RGB scaling or alpha is wrong");
}

void testLectureToon() {
    const Point p{};
    const Light light{{0, 0, 10}};
    const QRgb base = qRgba(200, 100, 50, 180);
    const QRgb dark = qRgba(60, 30, 15, 180);
    const QRgb bright = qRgba(255, 130, 65, 180);
    require(lighting::toonColor({0, 0, -2}, p, light, base) == dark,
            "Toon back light must select the lecture's dark tone");
    require(lighting::toonColor({}, p, light, base) == dark &&
            lighting::toonColor({0, 0, 1}, light.position, light, base) == dark,
            "Degenerate toon directions must use the ambient tone");
    require(lighting::toonColor({std::sqrt(0.91), 0, 0.3}, p, light, base) == base,
            "Toon middle band must preserve the material color");
    require(lighting::toonColor({0, 0, 5}, p, light, base) == bright,
            "Toon bright band must multiply by 1.3, clamp RGB and preserve alpha");

    // Проверяем строгие сравнения на порогах без погрешности нормализации N·L.
    for (double threshold : {0.4, 0.7}) {
        Light boundary = light;
        boundary.diffuse = 0.0;
        boundary.ambient = std::nextafter(threshold, 0.0);
        require(lighting::toonColor({0, 0, 1}, p, boundary, base) ==
                    (threshold == 0.4 ? dark : base), "Wrong tone just below a threshold");
        boundary.ambient = threshold;
        require(lighting::toonColor({0, 0, 1}, p, boundary, base) ==
                    (threshold == 0.4 ? base : bright), "Wrong tone exactly at a threshold");
    }
}

} // namespace

int main() {
    try {
        testGeneratedNormals();
        testRegularSolidSharpNormals();
        testTransformedNormals();
        testObjAttributes();
        testInvalidObjReferences();
        testLambert();
        testLectureToon();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
